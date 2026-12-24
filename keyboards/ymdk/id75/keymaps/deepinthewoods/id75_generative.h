// Full-75-Key Physics, Cellular Automata & Audience Participation Suite for YMDK ID75
// ALL 75 keys (15x5) are interactive canvas/play keys; all engine settings are controlled
// via MIDI Ch 16 CCs (controller app / Ableton / M4L) so audience members never accidentally
// break settings while touching keys!
//
// 6 Engines:
//   MODE_BOUNCING_BALLS (13) — 2D Physics Particles (bouncing & colliding)
//   MODE_GAME_OF_LIFE   (14) — Conway's Cellular Automata (B3/S23, HighLife, Seeds, Brian's Brain)
//   MODE_RIPPLE_POND    (15) — 2D Wave Interference (colliding ripples spark harmonic chimes)
//   MODE_GRAVITY_ORBITS (16) — Gravity Wells & Orbiting Comets
//   MODE_RAIN_PINBALL   (17) — Falling Melodic Drops & Playable Pegs (Pachinko)
//   MODE_SANDPILE       (18) — Abelian Sandpile Chain-Reaction Avalanches
#pragma once

// Shared Generative / Audience Engine Settings (set via Ch 16 CC 50..59)
static uint16_t gen_tick_ms      = 140;   // Step/physics interval (50..400 ms)
static uint8_t  gen_density_cap  = 3;     // Max simultaneous new notes per tick (1..6)
static uint8_t  gen_midi_ch      = 0;     // Output MIDI channel 0..15 (default Ch 1)
static int8_t   gen_base_oct     = 4;     // Base octave (2..6)
static uint8_t  gen_rule_variant = 0;     // Sub-rule / physics variant (0..3)
static bool     gen_paused       = false;
static uint8_t  gen_gravity      = 0;     // 0=off, 1=soft, 2=strong (for Bouncing Balls)
static uint8_t  gen_note_dur_pct = 80;    // Gate % of tick (25..150)

// Active note auto-off pool (prevents any stuck notes across all 6 generative engines!)
#define GEN_MAX_VOICES 12
typedef struct {
    uint8_t  note;     // 0xFF = free
    uint8_t  ch;
    uint32_t off_at;
} gen_voice_t;

static gen_voice_t gen_voices[GEN_MAX_VOICES];
static bool        gen_voices_init = false;
static uint8_t     gen_notes_this_tick = 0;

static void gen_voices_setup(void) {
    if (gen_voices_init) return;
    gen_voices_init = true;
    for (uint8_t i = 0; i < GEN_MAX_VOICES; i++) gen_voices[i].note = 0xFF;
}

static void gen_stop_all_notes(void) {
    gen_voices_setup();
    for (uint8_t i = 0; i < GEN_MAX_VOICES; i++) {
        if (gen_voices[i].note != 0xFF) {
            midi_send_noteoff(&midi_device, gen_voices[i].ch, gen_voices[i].note, 0);
            gen_voices[i].note = 0xFF;
        }
    }
}

static void gen_service_note_offs(uint32_t now) {
    gen_voices_setup();
    for (uint8_t i = 0; i < GEN_MAX_VOICES; i++) {
        if (gen_voices[i].note != 0xFF && (int32_t)(now - gen_voices[i].off_at) >= 0) {
            midi_send_noteoff(&midi_device, gen_voices[i].ch, gen_voices[i].note, 0);
            gen_voices[i].note = 0xFF;
        }
    }
}

// Emit a scale-locked note from grid position (col 0..14, row 0..4), respecting density cap.
static void gen_emit_grid_note(uint8_t col, uint8_t row, uint8_t vel) {
    gen_voices_setup();
    if (gen_notes_this_tick >= gen_density_cap) return;
    gen_notes_this_tick++;

    // Map X (0..14) + inverted Y (0..4) smoothly across 2+ octaves of the active Ableton scale
    int16_t deg  = (int16_t)col + (int16_t)((4 - row) * 2);
    uint8_t note = scale_degree_to_midi(deg, gen_base_oct);
    uint32_t now = timer_read32();
    uint32_t dur = ((uint32_t)gen_tick_ms * (uint32_t)gen_note_dur_pct) / 100UL;
    if (dur < 40) dur = 40;

    // Retrigger existing slot if same note, else find free or oldest slot
    int8_t slot = -1;
    uint32_t oldest = 0xFFFFFFFFUL;
    uint8_t oldest_i = 0;
    for (uint8_t i = 0; i < GEN_MAX_VOICES; i++) {
        if (gen_voices[i].note == note && gen_voices[i].ch == gen_midi_ch) {
            midi_send_noteoff(&midi_device, gen_midi_ch, note, 0);
            slot = (int8_t)i;
            break;
        }
        if (slot < 0 && gen_voices[i].note == 0xFF) {
            slot = (int8_t)i;
        }
        if (gen_voices[i].off_at < oldest) {
            oldest = gen_voices[i].off_at;
            oldest_i = i;
        }
    }
    if (slot < 0) {
        midi_send_noteoff(&midi_device, gen_voices[oldest_i].ch, gen_voices[oldest_i].note, 0);
        slot = (int8_t)oldest_i;
    }
    midi_send_noteon(&midi_device, gen_midi_ch, note, vel);
    gen_voices[slot].note   = note;
    gen_voices[slot].ch     = gen_midi_ch;
    gen_voices[slot].off_at = now + dur;
}

// ============================================================================
// ENGINE 1 (MODE 13): BOUNCING BALLS (2D Physics Particles + Collisions)
// ============================================================================
#define MAX_BALLS 8
typedef struct {
    bool    active;
    int8_t  x, y;     // 0..14, 0..4
    int8_t  vx, vy;   // -1, 0, +1
    uint8_t hue;
    uint8_t ttl;      // bounces remaining (0 = immortal)
} phys_ball_t;

static phys_ball_t balls[MAX_BALLS];
static uint8_t     ball_trail[5][15];
static uint32_t    ball_last_tick = 0;
static int8_t      ball_aim_x = -1, ball_aim_y = -1;
static uint32_t    ball_aim_at = 0;

static void balls_clear(void) {
    for (uint8_t i = 0; i < MAX_BALLS; i++) balls[i].active = false;
    for (uint8_t r = 0; r < 5; r++) for (uint8_t c = 0; c < 15; c++) ball_trail[r][c] = 0;
}

static void balls_spawn(uint8_t c, uint8_t r, int8_t vx, int8_t vy) {
    int8_t dst = -1;
    for (uint8_t i = 0; i < MAX_BALLS; i++) {
        if (!balls[i].active) { dst = (int8_t)i; break; }
    }
    if (dst < 0) dst = (int8_t)(rand() % MAX_BALLS);
    if (vx == 0 && vy == 0) {
        vx = (rand() & 1) ? 1 : -1;
        vy = (rand() & 1) ? 1 : -1;
    }
    balls[dst].active = true;
    balls[dst].x      = (int8_t)c;
    balls[dst].y      = (int8_t)r;
    balls[dst].vx     = vx;
    balls[dst].vy     = vy;
    balls[dst].hue    = (uint8_t)((dst * 32 + (rand() & 15)) & 0xFF);
    balls[dst].ttl    = (gen_rule_variant == 1) ? 16 : 0;  // Variant 1 = auto-fade after 16 bounces
    gen_notes_this_tick = 0;
    gen_emit_grid_note(c, r, 105);
}

static void balls_tick(uint32_t now) {
    if (gen_paused || (now - ball_last_tick) < gen_tick_ms) return;
    ball_last_tick = now;
    gen_notes_this_tick = 0;

    // Fade trails
    for (uint8_t r = 0; r < 5; r++)
        for (uint8_t c = 0; c < 15; c++)
            if (ball_trail[r][c] > 0) ball_trail[r][c] = (ball_trail[r][c] > 45) ? (ball_trail[r][c] - 45) : 0;

    for (uint8_t i = 0; i < MAX_BALLS; i++) {
        if (!balls[i].active) continue;
        ball_trail[balls[i].y][balls[i].x] = 120;

        if (gen_gravity > 0 && balls[i].vy < 1 && ((rand() % (gen_gravity == 2 ? 2 : 4)) == 0)) {
            balls[i].vy++;
        }

        int8_t nx = balls[i].x + balls[i].vx;
        int8_t ny = balls[i].y + balls[i].vy;
        bool bounced = false;

        if (nx < 0) { nx = 0; balls[i].vx = 1; bounced = true; }
        else if (nx > 14) { nx = 14; balls[i].vx = -1; bounced = true; }
        if (ny < 0) { ny = 0; balls[i].vy = 1; bounced = true; }
        else if (ny > 4) { ny = 4; balls[i].vy = -1; bounced = true; }

        balls[i].x = nx;
        balls[i].y = ny;

        if (bounced) {
            gen_emit_grid_note((uint8_t)nx, (uint8_t)ny, 100);
            if (balls[i].ttl > 0) {
                balls[i].ttl--;
                if (balls[i].ttl == 0) balls[i].active = false;
            }
        }
    }

    // Ball-to-ball collisions spark bright notes and exchange velocities!
    for (uint8_t i = 0; i < MAX_BALLS; i++) {
        if (!balls[i].active) continue;
        for (uint8_t j = i + 1; j < MAX_BALLS; j++) {
            if (!balls[j].active) continue;
            if (balls[i].x == balls[j].x && balls[i].y == balls[j].y) {
                int8_t tvx = balls[i].vx; int8_t tvy = balls[i].vy;
                balls[i].vx = -balls[j].vx; balls[i].vy = -balls[j].vy;
                balls[j].vx = -tvx;         balls[j].vy = -tvy;
                ball_trail[balls[i].y][balls[i].x] = 255;
                gen_emit_grid_note((uint8_t)balls[i].x, (uint8_t)balls[i].y, 125);
            }
        }
    }
}

static void balls_render(void) {
    rgb_matrix_set_color_all(0, 0, 0);
    for (uint8_t r = 0; r < 5; r++) {
        for (uint8_t c = 0; c < 15; c++) {
            uint8_t tr = ball_trail[r][c];
            if (tr > 0) set_vis_led_rgb(c, r, tr / 3, tr / 2, tr);
        }
    }
    for (uint8_t i = 0; i < MAX_BALLS; i++) {
        if (!balls[i].active) continue;
        HSV hsv = {balls[i].hue, 255, 255};
        RGB rgb = hsv_to_rgb(hsv);
        set_vis_led_rgb((uint8_t)balls[i].x, (uint8_t)balls[i].y, rgb.r, rgb.g, rgb.b);
    }
}

static void balls_key(uint8_t r, uint8_t c, bool pressed) {
    if (!pressed) return;
    uint32_t now = timer_read32();
    // Tap existing ball to remove it, or tap 2 keys within 400ms to aim direction!
    for (uint8_t i = 0; i < MAX_BALLS; i++) {
        if (balls[i].active && balls[i].x == (int8_t)c && balls[i].y == (int8_t)r) {
            balls[i].active = false;
            return;
        }
    }
    int8_t vx = 0, vy = 0;
    if (ball_aim_x >= 0 && (now - ball_aim_at) < 400) {
        int8_t dx = (int8_t)c - ball_aim_x;
        int8_t dy = (int8_t)r - ball_aim_y;
        vx = (dx > 0) ? 1 : (dx < 0) ? -1 : 0;
        vy = (dy > 0) ? 1 : (dy < 0) ? -1 : 0;
        ball_aim_x = -1;
    } else {
        ball_aim_x = (int8_t)c;
        ball_aim_y = (int8_t)r;
        ball_aim_at = now;
    }
    balls_spawn(c, r, vx, vy);
}

// ============================================================================
// ENGINE 2 (MODE 14): GAME OF LIFE / CELLULAR AUTOMATA (Toroidal 15x5)
// ============================================================================
// gen_rule_variant: 0=Conway B3/S23, 1=HighLife B36/S23, 2=Seeds B2/S (sparkly), 3=Brian's Brain (3-state!)
static uint8_t  gol_grid[5][15];    // 0=dead, 1=dying (Brian's Brain), 2=alive
static uint8_t  gol_born[5][15];    // Flash brightness on fresh birth
static uint32_t gol_last_tick = 0;

static void gol_clear(void) {
    for (uint8_t r = 0; r < 5; r++)
        for (uint8_t c = 0; c < 15; c++) { gol_grid[r][c] = 0; gol_born[r][c] = 0; }
}

static void gol_tick(uint32_t now) {
    if (gen_paused || (now - gol_last_tick) < (gen_tick_ms + 80U)) return;
    gol_last_tick = now;
    gen_notes_this_tick = 0;

    uint8_t next[5][15];
    for (uint8_t r = 0; r < 5; r++) {
        for (uint8_t c = 0; c < 15; c++) {
            uint8_t n = 0;
            for (int8_t dr = -1; dr <= 1; dr++) {
                for (int8_t dc = -1; dc <= 1; dc++) {
                    if (dr == 0 && dc == 0) continue;
                    uint8_t nr = (uint8_t)((r + 5 + dr) % 5);
                    uint8_t nc = (uint8_t)((c + 15 + dc) % 15);
                    if (gol_grid[nr][nc] == 2) n++;
                }
            }
            uint8_t cur = gol_grid[r][c];
            uint8_t nv  = 0;
            if (gen_rule_variant == 3) {
                // Brian's Brain: alive(2) -> dying(1) -> dead(0); dead with 2 alive neighbors -> alive(2)
                if (cur == 2) nv = 1;
                else if (cur == 1) nv = 0;
                else if (n == 2) nv = 2;
            } else if (gen_rule_variant == 2) {
                // Seeds: B2/S (explosive shimmering)
                nv = (cur == 0 && n == 2) ? 2 : 0;
            } else if (gen_rule_variant == 1) {
                // HighLife: B36/S23
                if (cur == 2) nv = (n == 2 || n == 3) ? 2 : 0;
                else          nv = (n == 3 || n == 6) ? 2 : 0;
            } else {
                // Classic Conway: B3/S23
                if (cur == 2) nv = (n == 2 || n == 3) ? 2 : 0;
                else          nv = (n == 3) ? 2 : 0;
            }
            next[r][c] = nv;
            if (nv == 2 && cur != 2) {
                gol_born[r][c] = 255;
                if ((rand() % 100) < 65) gen_emit_grid_note(c, r, 98);
            } else if (gol_born[r][c] > 60) {
                gol_born[r][c] -= 60;
            } else {
                gol_born[r][c] = 0;
            }
        }
    }
    for (uint8_t r = 0; r < 5; r++)
        for (uint8_t c = 0; c < 15; c++)
            gol_grid[r][c] = next[r][c];
}

static void gol_render(void) {
    rgb_matrix_set_color_all(0, 0, 0);
    for (uint8_t r = 0; r < 5; r++) {
        for (uint8_t c = 0; c < 15; c++) {
            if (gol_grid[r][c] == 2) {
                if (gol_born[r][c] > 140) set_vis_led_rgb(c, r, 180, 255, 240);
                else                      set_vis_led_rgb(c, r, 0, 200, 175);
            } else if (gol_grid[r][c] == 1) {
                set_vis_led_rgb(c, r, 40, 20, 140);  // Dying tail (Brian's Brain)
            }
        }
    }
}

static void gol_key(uint8_t r, uint8_t c, bool pressed) {
    if (!pressed) return;
    // Touching a key seeds a small living cluster (plus center) so even a single tap evolves!
    gol_grid[r][c] = (gol_grid[r][c] == 2) ? 0 : 2;
    if (gol_grid[r][c] == 2) {
        gol_born[r][c] = 255;
        gol_grid[r][(c + 1) % 15] = 2;
        gol_grid[(r + 1) % 5][c]  = 2;
        gen_notes_this_tick = 0;
        gen_emit_grid_note(c, r, 110);
    }
}

// ============================================================================
// ENGINE 3 (MODE 15): RIPPLE POND (2D Wave Interference — Colliding Ripples!)
// ============================================================================
#define MAX_RIPPLES 6
typedef struct {
    bool    active;
    int8_t  cx, cy;
    uint8_t radius;   // 0..16
    uint8_t hue;
} ripple_t;

static ripple_t ripples[MAX_RIPPLES];
static uint32_t ripple_last_tick = 0;
static uint8_t  ripple_spark[5][15];

static void ripples_clear(void) {
    for (uint8_t i = 0; i < MAX_RIPPLES; i++) ripples[i].active = false;
    for (uint8_t r = 0; r < 5; r++) for (uint8_t c = 0; c < 15; c++) ripple_spark[r][c] = 0;
}

static void ripples_tick(uint32_t now) {
    if (gen_paused || (now - ripple_last_tick) < gen_tick_ms) return;
    ripple_last_tick = now;
    gen_notes_this_tick = 0;

    for (uint8_t r = 0; r < 5; r++)
        for (uint8_t c = 0; c < 15; c++)
            ripple_spark[r][c] = 0;

    for (uint8_t i = 0; i < MAX_RIPPLES; i++) {
        if (!ripples[i].active) continue;
        ripples[i].radius++;
        if (ripples[i].radius > 16) {
            ripples[i].active = false;
        }
    }

    // Detect constructive wave interference (2+ ripple rings crossing the same cell!)
    for (uint8_t r = 0; r < 5; r++) {
        for (uint8_t c = 0; c < 15; c++) {
            uint8_t hits = 0;
            for (uint8_t i = 0; i < MAX_RIPPLES; i++) {
                if (!ripples[i].active) continue;
                int8_t dx = (int8_t)c - ripples[i].cx;
                int8_t dy = (int8_t)r - ripples[i].cy;
                if (dx < 0) dx = -dx;
                if (dy < 0) dy = -dy;
                uint8_t dist = (uint8_t)(dx + dy);  // Manhattan ring
                if (dist == ripples[i].radius) hits++;
            }
            if (hits >= 2) {
                ripple_spark[r][c] = 255;
                gen_emit_grid_note(c, r, 118);
            }
        }
    }
}

static void ripples_render(void) {
    rgb_matrix_set_color_all(0, 0, 0);
    for (uint8_t r = 0; r < 5; r++) {
        for (uint8_t c = 0; c < 15; c++) {
            if (ripple_spark[r][c] > 0) {
                set_vis_led_rgb(c, r, 255, 240, 140);  // Constructive collision spark!
                continue;
            }
            uint16_t rr = 0, gg = 0, bb = 0;
            for (uint8_t i = 0; i < MAX_RIPPLES; i++) {
                if (!ripples[i].active) continue;
                int8_t dx = (int8_t)c - ripples[i].cx;
                int8_t dy = (int8_t)r - ripples[i].cy;
                if (dx < 0) dx = -dx;
                if (dy < 0) dy = -dy;
                uint8_t dist = (uint8_t)(dx + dy);
                if (dist == ripples[i].radius) {
                    uint8_t br = (ripples[i].radius < 14) ? (uint8_t)(240 - ripples[i].radius * 14) : 40;
                    HSV hsv = {ripples[i].hue, 220, br};
                    RGB rgb = hsv_to_rgb(hsv);
                    rr += rgb.r; gg += rgb.g; bb += rgb.b;
                }
            }
            if (rr || gg || bb) {
                set_vis_led_rgb(c, r, (rr > 255) ? 255 : (uint8_t)rr,
                                      (gg > 255) ? 255 : (uint8_t)gg,
                                      (bb > 255) ? 255 : (uint8_t)bb);
            }
        }
    }
}

static void ripples_key(uint8_t r, uint8_t c, bool pressed) {
    if (!pressed) return;
    int8_t dst = -1;
    for (uint8_t i = 0; i < MAX_RIPPLES; i++) {
        if (!ripples[i].active) { dst = (int8_t)i; break; }
    }
    if (dst < 0) dst = (int8_t)(rand() % MAX_RIPPLES);
    ripples[dst].active = true;
    ripples[dst].cx     = (int8_t)c;
    ripples[dst].cy     = (int8_t)r;
    ripples[dst].radius = 0;
    ripples[dst].hue    = (uint8_t)(120 + (c * 9));
    gen_notes_this_tick = 0;
    gen_emit_grid_note(c, r, 100);
}

// ============================================================================
// ENGINE 4 (MODE 16): GRAVITY ORBITS (Audience Places Wells; Comets Orbit!)
// ============================================================================
#define MAX_WELLS  5
#define MAX_COMETS 4
typedef struct { bool active; int8_t x, y; } grav_well_t;
typedef struct {
    bool   active;
    int16_t x, y;   // Fixed-point 8.8 (x: 0..14*256, y: 0..4*256)
    int16_t vx, vy;
    uint8_t hue;
} grav_comet_t;

static grav_well_t  g_wells[MAX_WELLS];
static grav_comet_t g_comets[MAX_COMETS];
static bool         g_orbits_init = false;
static uint32_t     g_last_tick   = 0;

static void orbits_clear(void) {
    g_orbits_init = true;
    for (uint8_t i = 0; i < MAX_WELLS; i++) g_wells[i].active = false;
    // Start with 1 center well and 3 glowing comets
    g_wells[0].active = true; g_wells[0].x = 7; g_wells[0].y = 2;
    for (uint8_t i = 0; i < MAX_COMETS; i++) {
        g_comets[i].active = (i < 3);
        g_comets[i].x  = (int16_t)((2 + i * 5) * 256);
        g_comets[i].y  = (int16_t)((i % 5) * 256);
        g_comets[i].vx = (i & 1) ? 140 : -140;
        g_comets[i].vy = (i & 1) ? -90 : 90;
        g_comets[i].hue = (uint8_t)(i * 64 + 16);
    }
}

static void orbits_tick(uint32_t now) {
    if (!g_orbits_init) orbits_clear();
    if (gen_paused || (now - g_last_tick) < (gen_tick_ms / 2U + 20U)) return;
    g_last_tick = now;
    gen_notes_this_tick = 0;

    for (uint8_t i = 0; i < MAX_COMETS; i++) {
        if (!g_comets[i].active) continue;
        int16_t ax = 0, ay = 0;
        bool near_well = false;
        for (uint8_t w = 0; w < MAX_WELLS; w++) {
            if (!g_wells[w].active) continue;
            int16_t dx = (int16_t)(g_wells[w].x * 256) - g_comets[i].x;
            int16_t dy = (int16_t)(g_wells[w].y * 256) - g_comets[i].y;
            ax += dx / 18;
            ay += dy / 14;
            if ((dx > -220 && dx < 220) && (dy > -220 && dy < 220)) near_well = true;
        }
        g_comets[i].vx = (int16_t)((g_comets[i].vx * 15) / 16 + ax);
        g_comets[i].vy = (int16_t)((g_comets[i].vy * 15) / 16 + ay);
        if (g_comets[i].vx > 260) g_comets[i].vx = 260;
        if (g_comets[i].vx < -260) g_comets[i].vx = -260;
        if (g_comets[i].vy > 220) g_comets[i].vy = 220;
        if (g_comets[i].vy < -220) g_comets[i].vy = -220;

        int16_t old_gx = g_comets[i].x >> 8;
        int16_t old_gy = g_comets[i].y >> 8;
        g_comets[i].x += g_comets[i].vx;
        g_comets[i].y += g_comets[i].vy;

        if (g_comets[i].x < 0) { g_comets[i].x = 0; g_comets[i].vx = -g_comets[i].vx; }
        if (g_comets[i].x > 14 * 256) { g_comets[i].x = 14 * 256; g_comets[i].vx = -g_comets[i].vx; }
        if (g_comets[i].y < 0) { g_comets[i].y = 0; g_comets[i].vy = -g_comets[i].vy; }
        if (g_comets[i].y > 4 * 256) { g_comets[i].y = 4 * 256; g_comets[i].vy = -g_comets[i].vy; }

        uint8_t gx = (uint8_t)(g_comets[i].x >> 8);
        uint8_t gy = (uint8_t)(g_comets[i].y >> 8);
        if (near_well && (gx != (uint8_t)old_gx || gy != (uint8_t)old_gy)) {
            gen_emit_grid_note(gx, gy, 108);
        }
    }
}

static void orbits_render(void) {
    if (!g_orbits_init) orbits_clear();
    rgb_matrix_set_color_all(0, 0, 0);
    for (uint8_t w = 0; w < MAX_WELLS; w++) {
        if (g_wells[w].active) set_vis_led_rgb((uint8_t)g_wells[w].x, (uint8_t)g_wells[w].y, 255, 220, 180);
    }
    for (uint8_t i = 0; i < MAX_COMETS; i++) {
        if (!g_comets[i].active) continue;
        HSV hsv = {g_comets[i].hue, 255, 255};
        RGB rgb = hsv_to_rgb(hsv);
        set_vis_led_rgb((uint8_t)(g_comets[i].x >> 8), (uint8_t)(g_comets[i].y >> 8), rgb.r, rgb.g, rgb.b);
    }
}

static void orbits_key(uint8_t r, uint8_t c, bool pressed) {
    if (!g_orbits_init) orbits_clear();
    if (!pressed) return;
    // Toggle gravity well at (c, r)
    for (uint8_t w = 0; w < MAX_WELLS; w++) {
        if (g_wells[w].active && g_wells[w].x == (int8_t)c && g_wells[w].y == (int8_t)r) {
            g_wells[w].active = false;
            return;
        }
    }
    int8_t dst = -1;
    for (uint8_t w = 0; w < MAX_WELLS; w++) {
        if (!g_wells[w].active) { dst = (int8_t)w; break; }
    }
    if (dst < 0) dst = (int8_t)(rand() % MAX_WELLS);
    g_wells[dst].active = true;
    g_wells[dst].x = (int8_t)c;
    g_wells[dst].y = (int8_t)r;
    gen_notes_this_tick = 0;
    gen_emit_grid_note(c, r, 104);
}

// ============================================================================
// ENGINE 5 (MODE 17): RAIN & PINBALL (Falling Drops + Audience Bumpers!)
// ============================================================================
#define MAX_DROPS 6
typedef struct { bool active; int8_t x, y; } rain_drop_t;

static bool        pinball_pegs[5][15];
static uint8_t     pinball_flash[5][15];
static rain_drop_t rain_drops[MAX_DROPS];
static uint32_t    rain_last_tick = 0;
static uint8_t     rain_spawn_ctr = 0;

static void pinball_clear(void) {
    for (uint8_t r = 0; r < 5; r++)
        for (uint8_t c = 0; c < 15; c++) { pinball_pegs[r][c] = false; pinball_flash[r][c] = 0; }
    for (uint8_t i = 0; i < MAX_DROPS; i++) rain_drops[i].active = false;
}

static void pinball_tick(uint32_t now) {
    if (gen_paused || (now - rain_last_tick) < gen_tick_ms) return;
    rain_last_tick = now;
    gen_notes_this_tick = 0;

    for (uint8_t r = 0; r < 5; r++)
        for (uint8_t c = 0; c < 15; c++)
            if (pinball_flash[r][c] > 0) pinball_flash[r][c] = (pinball_flash[r][c] > 80) ? (pinball_flash[r][c] - 80) : 0;

    // Move existing drops down
    for (uint8_t i = 0; i < MAX_DROPS; i++) {
        if (!rain_drops[i].active) continue;
        rain_drops[i].y++;
        if (rain_drops[i].y >= 5) {
            rain_drops[i].active = false;
            continue;
        }
        uint8_t x = (uint8_t)rain_drops[i].x;
        uint8_t y = (uint8_t)rain_drops[i].y;
        if (pinball_pegs[y][x]) {
            pinball_flash[y][x] = 255;
            gen_emit_grid_note(x, y, 112);
            // Bounce left or right around the peg!
            int8_t dir = (rand() & 1) ? 1 : -1;
            int8_t nx  = (int8_t)x + dir;
            if (nx < 0) nx = 1;
            if (nx > 14) nx = 13;
            rain_drops[i].x = nx;
        }
    }

    // Spawn a fresh raindrop at top row every 2 ticks
    rain_spawn_ctr++;
    if (rain_spawn_ctr >= 2) {
        rain_spawn_ctr = 0;
        for (uint8_t i = 0; i < MAX_DROPS; i++) {
            if (!rain_drops[i].active) {
                rain_drops[i].active = true;
                rain_drops[i].x = (int8_t)(rand() % 15);
                rain_drops[i].y = 0;
                if (pinball_pegs[0][rain_drops[i].x]) {
                    pinball_flash[0][rain_drops[i].x] = 255;
                    gen_emit_grid_note((uint8_t)rain_drops[i].x, 0, 108);
                }
                break;
            }
        }
    }
}

static void pinball_render(void) {
    rgb_matrix_set_color_all(0, 0, 0);
    for (uint8_t r = 0; r < 5; r++) {
        for (uint8_t c = 0; c < 15; c++) {
            if (pinball_flash[r][c] > 0)      set_vis_led_rgb(c, r, 255, 255, 160);
            else if (pinball_pegs[r][c])      set_vis_led_rgb(c, r, 255, 130, 0);
        }
    }
    for (uint8_t i = 0; i < MAX_DROPS; i++) {
        if (rain_drops[i].active && rain_drops[i].y >= 0 && rain_drops[i].y < 5) {
            set_vis_led_rgb((uint8_t)rain_drops[i].x, (uint8_t)rain_drops[i].y, 60, 200, 255);
        }
    }
}

static void pinball_key(uint8_t r, uint8_t c, bool pressed) {
    if (!pressed) return;
    pinball_pegs[r][c] = !pinball_pegs[r][c];
    if (pinball_pegs[r][c]) {
        pinball_flash[r][c] = 200;
        gen_notes_this_tick = 0;
        gen_emit_grid_note(c, r, 96);
    }
}

// ============================================================================
// ENGINE 6 (MODE 18): SANDPILE AVALANCHE (Abelian Sandpile Chain Reactions!)
// ============================================================================
static uint8_t  sand_grid[5][15];
static uint32_t sand_last_tick = 0;

static void sand_clear(void) {
    for (uint8_t r = 0; r < 5; r++)
        for (uint8_t c = 0; c < 15; c++) sand_grid[r][c] = 0;
}

static void sand_tick(uint32_t now) {
    if (gen_paused || (now - sand_last_tick) < (gen_tick_ms / 2U + 25U)) return;
    sand_last_tick = now;
    gen_notes_this_tick = 0;

    uint8_t next[5][15];
    for (uint8_t r = 0; r < 5; r++)
        for (uint8_t c = 0; c < 15; c++) next[r][c] = sand_grid[r][c];

    for (uint8_t r = 0; r < 5; r++) {
        for (uint8_t c = 0; c < 15; c++) {
            if (sand_grid[r][c] >= 4) {
                next[r][c] -= 4;
                if (r > 0)  next[r - 1][c]++;
                if (r < 4)  next[r + 1][c]++;
                if (c > 0)  next[r][c - 1]++;
                if (c < 14) next[r][c + 1]++;
                gen_emit_grid_note(c, r, 114);
            }
        }
    }
    for (uint8_t r = 0; r < 5; r++)
        for (uint8_t c = 0; c < 15; c++) sand_grid[r][c] = next[r][c];
}

static void sand_render(void) {
    rgb_matrix_set_color_all(0, 0, 0);
    for (uint8_t r = 0; r < 5; r++) {
        for (uint8_t c = 0; c < 15; c++) {
            uint8_t g = sand_grid[r][c];
            if (g == 1)      set_vis_led_rgb(c, r, 45, 25, 0);
            else if (g == 2) set_vis_led_rgb(c, r, 150, 75, 0);
            else if (g == 3) set_vis_led_rgb(c, r, 255, 165, 20);
            else if (g >= 4) set_vis_led_rgb(c, r, 255, 255, 220);  // About to topple!
        }
    }
}

static void sand_key(uint8_t r, uint8_t c, bool pressed) {
    if (!pressed) return;
    // Drop 2 grains (or 4 on variant 1 for instant cascade!)
    sand_grid[r][c] += (gen_rule_variant == 1) ? 4 : 2;
    gen_notes_this_tick = 0;
    gen_emit_grid_note(c, r, 95);
}

static void gen_clear_current(device_mode_t m) {
    gen_stop_all_notes();
    if (m == MODE_BOUNCING_BALLS)      balls_clear();
    else if (m == MODE_GAME_OF_LIFE)   gol_clear();
    else if (m == MODE_RIPPLE_POND)    ripples_clear();
    else if (m == MODE_GRAVITY_ORBITS) orbits_clear();
    else if (m == MODE_RAIN_PINBALL)   pinball_clear();
    else if (m == MODE_SANDPILE)       sand_clear();
}

static void gen_tick_active(device_mode_t m) {
    uint32_t now = timer_read32();
    gen_service_note_offs(now);
    if (m == MODE_BOUNCING_BALLS)      balls_tick(now);
    else if (m == MODE_GAME_OF_LIFE)   gol_tick(now);
    else if (m == MODE_RIPPLE_POND)    ripples_tick(now);
    else if (m == MODE_GRAVITY_ORBITS) orbits_tick(now);
    else if (m == MODE_RAIN_PINBALL)   pinball_tick(now);
    else if (m == MODE_SANDPILE)       sand_tick(now);
}

static void gen_render_active(device_mode_t m) {
    if (m == MODE_BOUNCING_BALLS)      balls_render();
    else if (m == MODE_GAME_OF_LIFE)   gol_render();
    else if (m == MODE_RIPPLE_POND)    ripples_render();
    else if (m == MODE_GRAVITY_ORBITS) orbits_render();
    else if (m == MODE_RAIN_PINBALL)   pinball_render();
    else if (m == MODE_SANDPILE)       sand_render();
}

static void gen_key_active(device_mode_t m, uint8_t r, uint8_t c, bool pressed) {
    if (m == MODE_BOUNCING_BALLS)      balls_key(r, c, pressed);
    else if (m == MODE_GAME_OF_LIFE)   gol_key(r, c, pressed);
    else if (m == MODE_RIPPLE_POND)    ripples_key(r, c, pressed);
    else if (m == MODE_GRAVITY_ORBITS) orbits_key(r, c, pressed);
    else if (m == MODE_RAIN_PINBALL)   pinball_key(r, c, pressed);
    else if (m == MODE_SANDPILE)       sand_key(r, c, pressed);
}
