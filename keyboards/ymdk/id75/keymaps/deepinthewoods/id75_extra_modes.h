// Modular Part 1 & Part 2 (#1-#4) Musical Modes for YMDK ID75
// Included by keymap.c after core MIDI, scale, LED, and feedback declarations.
#pragma once

// ============================================================================
// Shared Scale & Helper Utilities
// ============================================================================

// Build an ordered list of pitch-class intervals (0..11) from current_scale_mask.
static uint8_t get_scale_intervals(uint8_t out_intervals[12]) {
    uint8_t count = 0;
    uint16_t mask = current_scale_mask & 0x0FFFU;
    for (uint8_t i = 0; i < 12; i++) {
        if (mask & (1U << i)) {
            out_intervals[count++] = i;
        }
    }
    if (count == 0) {
        out_intervals[0] = 0;
        return 1;
    }
    return count;
}

// Map a signed scale degree index (0 = tonic at base_oct, +/- steps in active scale) to MIDI note 0..127.
static uint8_t scale_degree_to_midi(int16_t degree, int8_t base_oct) {
    uint8_t intervals[12];
    uint8_t n = get_scale_intervals(intervals);
    int16_t oct_shift = 0;
    int16_t idx = degree;
    while (idx < 0) {
        idx += n;
        oct_shift--;
    }
    while (idx >= n) {
        idx -= n;
        oct_shift++;
    }
    int16_t midi = (int16_t)((base_oct + oct_shift) * 12) + (int16_t)key_signature + (int16_t)intervals[idx];
    if (midi < 0) midi = 0;
    if (midi > 127) midi = 127;
    return (uint8_t)midi;
}

// ============================================================================
// MODE 4: 12-Channel Visual Mixer + Live VU Meters
// ============================================================================
// Cols 0..11 (12 tracks) x Rows 0..4 (5 vertical fader steps, Row 4 = bottom/min, Row 0 = top/max)
// Cols 12..14 (3x5 controls):
//   Row 0: VOL(12)  | PAN(13)  | SND A(14)
//   Row 1: SND B(12)| MUTE(13) | SOLO(14)
//   Row 2: LEFT(12) | RIGHT(13)| PLAY(14)
//   Row 3: MONO(12) | ARM(13)  | RESET(14)
//   Row 4: METER(12)| STOP(13) | STOP ALL(14)
static uint8_t mixer_param_page          = 0;  // 0=Vol, 1=Pan, 2=Send A, 3=Send B
static bool    mixer_show_vu             = true;
static int8_t  mixer_held_mod            = -1; // -1=fader, 1=MUTE, 2=SOLO, 3=ARM, 4=RESET
static uint8_t mixer_values[4][12]       = {
    {100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100}, // Vol (0..127)
    { 64,  64,  64,  64,  64,  64,  64,  64,  64,  64,  64,  64}, // Pan (64=center)
    {  0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0}, // Send A
    {  0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0}, // Send B
};
static uint8_t mixer_vu[12]              = {0}; // 0..5 live VU levels from Ableton
static uint8_t mixer_rx_track            = 0;

static void update_mixer_leds(void) {
    rgb_matrix_set_color_all(0, 0, 0);

    for (uint8_t c = 0; c < 12; c++) {
        uint8_t val = mixer_values[mixer_param_page][c];  // 0..127
        uint8_t vu  = mixer_vu[c];                        // 0..5
        uint16_t bit = (uint16_t)(1U << c);
        bool is_muted = (clip_muted_mask & bit) != 0;

        if (mixer_param_page == 1) {
            // Bipolar Pan display (row 2 = center, 0/1 = right/left)
            uint8_t pan_row = (val < 18) ? 4 : (val < 52) ? 3 : (val <= 76) ? 2 : (val < 110) ? 1 : 0;
            for (uint8_t r = 0; r < 5; r++) {
                if (r == pan_row) {
                    set_vis_led_rgb(c, r, (r == 2) ? 220 : 0, (r == 2) ? 255 : 190, 255);
                } else if (r == 2) {
                    set_vis_led_rgb(c, r, 24, 32, 32);
                }
            }
        } else {
            // Unipolar 5-row vertical fader (row 4=bottom .. row 0=top)
            uint8_t lit_rows = (val == 0) ? 0 : (uint8_t)(1U + ((uint16_t)val * 4U) / 127U);
            if (lit_rows > 5) lit_rows = 5;

            RGB trgb = fb_track_rgb(c);
            for (uint8_t r = 0; r < 5; r++) {
                uint8_t lvl = 5 - r;  // 1 (bottom) .. 5 (top)
                if (mixer_show_vu && vu >= lvl && mixer_param_page == 0 && !is_muted) {
                    // Live VU meter green -> yellow -> red
                    if (lvl <= 3)      set_vis_led_rgb(c, r, 0, 220, 40);
                    else if (lvl == 4) set_vis_led_rgb(c, r, 240, 200, 0);
                    else               set_vis_led_rgb(c, r, 255, 25, 0);
                } else if (lvl <= lit_rows) {
                    uint8_t div = is_muted ? 6 : ((lvl == lit_rows) ? 1 : 3);
                    if (mixer_param_page == 0) {
                        set_vis_led_rgb(c, r, trgb.r / div, trgb.g / div, trgb.b / div);
                    } else if (mixer_param_page == 2) {
                        set_vis_led_rgb(c, r, 255 / div, 140 / div, 0);      // Send A: amber
                    } else {
                        set_vis_led_rgb(c, r, 180 / div, 60 / div, 255 / div); // Send B: purple
                    }
                } else if (r == 4 && is_muted) {
                    set_vis_led_rgb(c, r, 100, 0, 0);
                }
            }
        }

        // Modifier highlight on bottom row when holding MUTE/SOLO/ARM
        if (mixer_held_mod == 1) {
            set_vis_led_rgb(c, 4, (clip_muted_mask & bit) ? 255 : 0, (clip_muted_mask & bit) ? 25 : 45, 0);
        } else if (mixer_held_mod == 2) {
            set_vis_led_rgb(c, 4, 0, (clip_solo_mask & bit) ? 180 : 20, (clip_solo_mask & bit) ? 255 : 45);
        } else if (mixer_held_mod == 3) {
            set_vis_led_rgb(c, 4, (clip_arm_mask & bit) ? 255 : 35, 0, 0);
        }
    }

    // Right 3x5 controls — unified with Clip Launcher (7 identical positions: </>, PLAY, MUTE, SOLO, ARM, STOP ALL!)
    //   Row 0: VOL(12)    | PAN(13)    | SND A(14)
    //   Row 1: LEFT(12)   | RIGHT(13)  | SND B(14)
    //   Row 2: PLAY(12)   | VU(13)     | ---(14)
    //   Row 3: MUTE(12)   | SOLO(13)   | ---(14)
    //   Row 4: ARM(12)    | RST(13)    | STOP ALL(14)
    set_vis_led_rgb(12, 0, 0, (mixer_param_page == 0) ? 240 : 45, (mixer_param_page == 0) ? 80 : 20);
    set_vis_led_rgb(13, 0, 0, (mixer_param_page == 1) ? 200 : 40, (mixer_param_page == 1) ? 255 : 55);
    set_vis_led_rgb(14, 0, (mixer_param_page == 2) ? 255 : 55, (mixer_param_page == 2) ? 140 : 30, 0);

    set_vis_led_rgb(12, 1, 65, 65, 75);  // Track Left
    set_vis_led_rgb(13, 1, 65, 65, 75);  // Track Right
    set_vis_led_rgb(14, 1, (mixer_param_page == 3) ? 190 : 40, (mixer_param_page == 3) ? 60 : 12, (mixer_param_page == 3) ? 255 : 55);

    set_vis_led_rgb(12, 2, 0, (clip_transport_flags & 1) ? 255 : 55, 20);  // Play
    set_vis_led_rgb(13, 2, 0, mixer_show_vu ? 200 : 30, mixer_show_vu ? 120 : 20);  // VU toggle

    set_vis_led_rgb(12, 3, (mixer_held_mod == 1) ? 255 : 65, (mixer_held_mod == 1) ? 255 : 35, (mixer_held_mod == 1) ? 255 : 0); // MUTE
    set_vis_led_rgb(13, 3, (mixer_held_mod == 2) ? 255 : 0, (mixer_held_mod == 2) ? 255 : 45, (mixer_held_mod == 2) ? 255 : 85); // SOLO

    set_vis_led_rgb(12, 4, (mixer_held_mod == 3) ? 255 : 65, (mixer_held_mod == 3) ? 255 : 10, (mixer_held_mod == 3) ? 255 : 10); // ARM
    set_vis_led_rgb(13, 4, (mixer_held_mod == 4) ? 255 : 65, (mixer_held_mod == 4) ? 255 : 65, (mixer_held_mod == 4) ? 255 : 0);  // RST
    set_vis_led_rgb(14, 4, 180, 25, 0);  // Stop All
}

static void process_mixer_key(uint8_t vis_row, uint8_t vis_col, bool pressed) {
    if (vis_col < 12) {
        if (!pressed) return;
        if (mixer_held_mod == 1) {
            midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_CLIP_TRK_ACT, (uint8_t)(12 + vis_col));
        } else if (mixer_held_mod == 2) {
            midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_CLIP_TRK_ACT, (uint8_t)(24 + vis_col));
        } else if (mixer_held_mod == 3) {
            midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_CLIP_TRK_ACT, (uint8_t)(36 + vis_col));
        } else if (mixer_held_mod == 4) {
            // Reset channel parameter to default (Vol=100, Pan=64, Sends=0)
            uint8_t def = (mixer_param_page == 0) ? 100 : (mixer_param_page == 1) ? 64 : 0;
            mixer_values[mixer_param_page][vis_col] = def;
            midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_MIXER_SEL, (uint8_t)((mixer_param_page << 4) | vis_col));
            midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_MIXER_VAL, def);
        } else {
            static const uint8_t VOL_STEPS[5]  = {127, 108, 86, 56, 0};     // Row 0 (top) .. Row 4 (bottom/mute)
            static const uint8_t PAN_STEPS[5]  = {127,  96, 64, 32, 0};
            static const uint8_t SEND_STEPS[5] = {127,  96, 64, 32, 0};
            uint8_t val = (mixer_param_page == 0) ? VOL_STEPS[vis_row]
                        : (mixer_param_page == 1) ? PAN_STEPS[vis_row]
                                                  : SEND_STEPS[vis_row];
            mixer_values[mixer_param_page][vis_col] = val;
            midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_MIXER_SEL, (uint8_t)((mixer_param_page << 4) | vis_col));
            midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_MIXER_VAL, val);
        }
        return;
    }

    // Unified Right 3x5 controls
    if (vis_row == 0 && pressed) {
        mixer_param_page = vis_col - 12;  // 0=Vol, 1=Pan, 2=Send A
    } else if (vis_row == 1 && pressed) {
        if (vis_col == 12) midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_CLIP_NAV, 2); // Track Left
        if (vis_col == 13) midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_CLIP_NAV, 3); // Track Right
        if (vis_col == 14) mixer_param_page = 3; // Send B
    } else if (vis_row == 2 && pressed) {
        if (vis_col == 12) midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_CLIP_NAV, 4); // Play/Stop
        if (vis_col == 13) mixer_show_vu = !mixer_show_vu;
    } else if (vis_row == 3 && vis_col == 12) {
        mixer_held_mod = pressed ? 1 : ((mixer_held_mod == 1) ? -1 : mixer_held_mod); // MUTE
    } else if (vis_row == 3 && vis_col == 13) {
        mixer_held_mod = pressed ? 2 : ((mixer_held_mod == 2) ? -1 : mixer_held_mod); // SOLO
    } else if (vis_row == 4 && vis_col == 12) {
        mixer_held_mod = pressed ? 3 : ((mixer_held_mod == 3) ? -1 : mixer_held_mod); // ARM
    } else if (vis_row == 4 && vis_col == 13) {
        mixer_held_mod = pressed ? 4 : ((mixer_held_mod == 4) ? -1 : mixer_held_mod); // RST
    } else if (vis_row == 4 && vis_col == 14 && pressed) {
        midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_CLIP_NAV, 6); // Stop All
    }
}

// ============================================================================
// MODE 5: Device / 8-Macro Rack Controller + A/B Snapshot Morph
// ============================================================================
// Cols 0..7  = 8 vertical 5-step Macro faders (Ableton Selected Device / Rack Macros 1..8)
// Cols 8..11 = 4 vertical 5-step extra Device Params 9..12 (or A/B Morph slider on col 11!)
// Cols 12..14 (3x5 controls):
//   Row 0: PREV DEV(12) | NEXT DEV(13) | DEV ON/OFF(14)
//   Row 1: STORE A(12)  | RECALL A(13) | MORPH 25%(14)
//   Row 2: STORE B(12)  | RECALL B(13) | MORPH 50%(14)
//   Row 3: RAND ALL(12) | RESET(13)    | MORPH 75%(14)
//   Row 4: FINE -(12)   | FINE +(13)   | LOCK DEV(14)
static uint8_t macro_vals[12]   = {64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64};
static uint8_t macro_snap_a[12] = {64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64};
static uint8_t macro_snap_b[12] = {64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64};
static uint8_t macro_selected   = 0;
static bool    macro_dev_on     = true;

static void macro_send_one(uint8_t idx, uint8_t val) {
    if (idx >= 12) return;
    macro_vals[idx] = val;
    midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_MACRO_BASE + idx, val);
}

static void update_macro_leds(void) {
    rgb_matrix_set_color_all(0, 0, 0);
    static const uint8_t MC_HUES[12] = {0, 22, 42, 85, 128, 165, 195, 225, 14, 105, 148, 240};

    for (uint8_t c = 0; c < 12; c++) {
        uint8_t val = macro_vals[c];
        uint8_t lit = (val == 0) ? 0 : (uint8_t)(1U + ((uint16_t)val * 4U) / 127U);
        if (lit > 5) lit = 5;
        HSV hsv = {MC_HUES[c], 255, 255};
        RGB rgb = hsv_to_rgb(hsv);
        for (uint8_t r = 0; r < 5; r++) {
            uint8_t lvl = 5 - r;
            if (lvl <= lit) {
                uint8_t div = (lvl == lit) ? 1 : 3;
                set_vis_led_rgb(c, r, rgb.r / div, rgb.g / div, rgb.b / div);
            } else if (r == 4 && c == macro_selected) {
                set_vis_led_rgb(c, r, 40, 40, 40);
            }
        }
    }

    // Right 3x5 controls — unified DEV </>(row 1, cols 12-13) & RST(row 4, col 13) with Clip/Mixer!
    set_vis_led_rgb(12, 0, 200, 110, 0); // Save A
    set_vis_led_rgb(13, 0, 255, 180, 0); // Load A
    set_vis_led_rgb(14, 0, macro_dev_on ? 0 : 120, macro_dev_on ? 220 : 20, macro_dev_on ? 80 : 0);

    set_vis_led_rgb(12, 1, 70, 70, 80);   // Prev Dev (<)
    set_vis_led_rgb(13, 1, 70, 70, 80);   // Next Dev (>)
    set_vis_led_rgb(14, 1, 180, 140, 60); // Morph 25%

    set_vis_led_rgb(12, 2, 0, 120, 200);  // Save B
    set_vis_led_rgb(13, 2, 0, 200, 255);  // Load B
    set_vis_led_rgb(14, 2, 120, 180, 140);// Morph 50%

    set_vis_led_rgb(12, 3, 220, 40, 255); // Rand
    set_vis_led_rgb(13, 3, 80, 80, 100);  // Fine -
    set_vis_led_rgb(14, 3, 60, 180, 220); // Morph 75%

    set_vis_led_rgb(12, 4, 100, 100, 120);// Fine +
    set_vis_led_rgb(13, 4, 180, 40, 40);  // Reset (same as Mixer RST!)
    set_vis_led_rgb(14, 4, 120, 120, 40); // Lock Device
}

static void process_macro_key(uint8_t vis_row, uint8_t vis_col, bool pressed) {
    if (!pressed) return;
    if (vis_col < 12) {
        static const uint8_t M_STEPS[5] = {127, 96, 64, 32, 0};
        macro_selected = vis_col;
        macro_send_one(vis_col, M_STEPS[vis_row]);
        return;
    }
    if (vis_row == 0) {
        if (vis_col == 12) { for (uint8_t i = 0; i < 12; i++) macro_snap_a[i] = macro_vals[i]; }
        if (vis_col == 13) { for (uint8_t i = 0; i < 12; i++) macro_send_one(i, macro_snap_a[i]); }
        if (vis_col == 14) {
            macro_dev_on = !macro_dev_on;
            midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_MACRO_ACT, 2); // Toggle Dev On/Off
        }
    } else if (vis_row == 1) {
        if (vis_col == 12) midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_MACRO_ACT, 0); // Prev Dev
        if (vis_col == 13) midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_MACRO_ACT, 1); // Next Dev
        if (vis_col == 14) { for (uint8_t i = 0; i < 12; i++) macro_send_one(i, (uint8_t)((macro_snap_a[i] * 3 + macro_snap_b[i]) / 4)); }
    } else if (vis_row == 2) {
        if (vis_col == 12) { for (uint8_t i = 0; i < 12; i++) macro_snap_b[i] = macro_vals[i]; }
        if (vis_col == 13) { for (uint8_t i = 0; i < 12; i++) macro_send_one(i, macro_snap_b[i]); }
        if (vis_col == 14) { for (uint8_t i = 0; i < 12; i++) macro_send_one(i, (uint8_t)((macro_snap_a[i] + macro_snap_b[i]) / 2)); }
    } else if (vis_row == 3) {
        if (vis_col == 12) { for (uint8_t i = 0; i < 12; i++) macro_send_one(i, (uint8_t)(rand() & 0x7F)); }
        if (vis_col == 13) {
            uint8_t v = (macro_vals[macro_selected] >= 4) ? (macro_vals[macro_selected] - 4) : 0;
            macro_send_one(macro_selected, v);
        }
        if (vis_col == 14) { for (uint8_t i = 0; i < 12; i++) macro_send_one(i, (uint8_t)((macro_snap_a[i] + macro_snap_b[i] * 3) / 4)); }
    } else if (vis_row == 4) {
        if (vis_col == 12) {
            uint8_t v = (macro_vals[macro_selected] <= 123) ? (macro_vals[macro_selected] + 4) : 127;
            macro_send_one(macro_selected, v);
        } else if (vis_col == 13) {
            for (uint8_t i = 0; i < 12; i++) macro_send_one(i, 64);
        } else if (vis_col == 14) {
            midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_MACRO_ACT, 3); // Lock/Unlock Device
        }
    }
}

// ============================================================================
// MODE 6: 32-Step Melodic / Arp Sequencer (Standalone + Ableton Clockable!)
// ============================================================================
// Left 8x4 (cols 0..7, rows 0..3) = 32 steps
// Bottom left (cols 0..7, row 4): Play/Stop(0), Clear(1), Rand(2), Oct-(3), Oct+(4), Len 8/16/32(5), BPM-(6), BPM+(7)
// Right 7x5 (cols 8..14): Hold any step (or tap idle for brush default):
//   Row 0: Scale Degree 1..7 (0..6)
//   Row 1: Octave Offset (-3 .. 0 .. +3)
//   Row 2: Gate Length / Tie (25%, 50%, 75%, 100%, TIE/LEGATO, 2x, 3x)
//   Row 3: Velocity (25..127)
//   Row 4: Probability (15%..100%)
typedef struct {
    bool    active;
    uint8_t deg;     // 0..6 scale degree
    int8_t  oct;     // -2..+2
    uint8_t gate;    // 0..6 (4 = tie/legato)
    uint8_t vel;     // 0..6
    uint8_t prob;    // 0..6
} mseq_step_t;

static mseq_step_t mseq_steps[32];
static bool        mseq_initted      = false;
static bool        mseq_playing      = false;
static uint8_t     mseq_pos          = 0;
static uint8_t     mseq_length       = 16;   // 8, 16, or 32
static uint16_t    mseq_step_ms      = 125;  // 120 BPM 16ths
static uint32_t    mseq_last_tick    = 0;
static uint32_t    mseq_note_off_at  = 0;
static int16_t     mseq_sounding_note = -1;
static int8_t      mseq_held_step    = -1;
static bool        mseq_held_was_on  = false;
static bool        mseq_held_edited  = false;
static uint16_t    mseq_held_timer   = 0;
static uint8_t     mseq_def_deg      = 0;
static int8_t      mseq_def_oct      = 0;
static uint8_t     mseq_def_gate     = 2;
static uint8_t     mseq_def_vel      = 4;
static uint8_t     mseq_def_prob     = 6;

static void mseq_init(void) {
    if (mseq_initted) return;
    mseq_initted = true;
    for (uint8_t i = 0; i < 32; i++) {
        mseq_steps[i].active = false;
        mseq_steps[i].deg    = 0;
        mseq_steps[i].oct    = 0;
        mseq_steps[i].gate   = 2;
        mseq_steps[i].vel    = 4;
        mseq_steps[i].prob   = 6;
    }
}

static void mseq_stop_sounding(void) {
    if (mseq_sounding_note >= 0) {
        midi_send_noteoff(&midi_device, 0, (uint8_t)mseq_sounding_note, 0);
        mseq_sounding_note = -1;
    }
}

static void mseq_tick(void) {
    uint32_t now = timer_read32();
    if (mseq_sounding_note >= 0 && mseq_note_off_at != 0 && (int32_t)(now - mseq_note_off_at) >= 0) {
        mseq_stop_sounding();
        mseq_note_off_at = 0;
    }
    if (!mseq_playing) return;
    if ((now - mseq_last_tick) < mseq_step_ms) return;
    mseq_last_tick = now;

    mseq_step_t *st = &mseq_steps[mseq_pos];
    static const uint8_t PROB_PCT[7] = {15, 30, 50, 65, 80, 90, 100};
    static const uint8_t VEL_VALS[7] = {25, 45, 70, 95, 110, 120, 127};
    static const uint8_t GATE_PCT[7] = {25, 50, 75, 95, 100, 50, 35};

    if (st->active && ((uint8_t)(rand() % 100) < PROB_PCT[st->prob % 7])) {
        uint8_t note = scale_degree_to_midi((int16_t)st->deg, (int8_t)(octave + 1 + st->oct));
        uint8_t vel  = VEL_VALS[st->vel % 7];
        if (st->gate != 4 || mseq_sounding_note != (int16_t)note) {
            mseq_stop_sounding();
            midi_send_noteon(&midi_device, 0, note, vel);
            mseq_sounding_note = note;
        }
        if (st->gate == 4) {
            mseq_note_off_at = 0;  // Tied/legato into next step
        } else {
            uint32_t dur = ((uint32_t)mseq_step_ms * GATE_PCT[st->gate % 7]) / 100UL;
            if (dur < 15) dur = 15;
            mseq_note_off_at = now + dur;
        }
    } else if (mseq_note_off_at == 0 && mseq_sounding_note >= 0) {
        mseq_stop_sounding();
    }

    mseq_pos = (uint8_t)((mseq_pos + 1) % mseq_length);
}

static void update_mseq_leds(void) {
    mseq_init();
    rgb_matrix_set_color_all(0, 0, 0);

    static const uint8_t DEG_HUES[7] = {0, 28, 52, 95, 138, 178, 218};
    for (uint8_t r = 0; r < 4; r++) {
        for (uint8_t c = 0; c < 8; c++) {
            uint8_t s = (r * 8) + c;
            if (s >= mseq_length) continue;
            bool is_ph = mseq_playing && (mseq_pos == ((s + 1) % mseq_length));
            if (mseq_held_step == (int8_t)s) {
                set_vis_led_rgb(c, r, 255, 255, 180);
            } else if (is_ph && mseq_steps[s].active) {
                set_vis_led_rgb(c, r, 255, 255, 255);
            } else if (is_ph) {
                set_vis_led_rgb(c, r, 0, 220, 60);
            } else if (mseq_steps[s].active) {
                HSV hsv = {DEG_HUES[mseq_steps[s].deg % 7], 255, 210};
                RGB rgb = hsv_to_rgb(hsv);
                set_vis_led_rgb(c, r, rgb.r, rgb.g, rgb.b);
            } else if ((s % 4) == 0) {
                set_vis_led_rgb(c, r, 14, 18, 28);
            }
        }
    }

    // Bottom left 8 transport/utility keys
    set_vis_led_rgb(0, 4, 0, mseq_playing ? 255 : 55, 20);  // Play/Stop
    set_vis_led_rgb(1, 4, 140, 20, 0);                      // Clear
    set_vis_led_rgb(2, 4, 190, 40, 255);                    // Randomize
    set_vis_led_rgb(3, 4, 40, 120, 200);                    // Oct -
    set_vis_led_rgb(4, 4, 40, 180, 255);                    // Oct +
    set_vis_led_rgb(5, 4, (mseq_length == 8) ? 255 : 0, (mseq_length == 16) ? 220 : 120, (mseq_length == 32) ? 255 : 40);
    set_vis_led_rgb(6, 4, 120, 90, 20);                     // Tempo -
    set_vis_led_rgb(7, 4, 220, 160, 20);                    // Tempo +

    // Right 7x5 P-lock / brush sliders
    uint8_t deg  = (mseq_held_step >= 0) ? mseq_steps[mseq_held_step].deg  : mseq_def_deg;
    int8_t  oct  = (mseq_held_step >= 0) ? mseq_steps[mseq_held_step].oct  : mseq_def_oct;
    uint8_t gate = (mseq_held_step >= 0) ? mseq_steps[mseq_held_step].gate : mseq_def_gate;
    uint8_t vel  = (mseq_held_step >= 0) ? mseq_steps[mseq_held_step].vel  : mseq_def_vel;
    uint8_t prob = (mseq_held_step >= 0) ? mseq_steps[mseq_held_step].prob : mseq_def_prob;
    uint8_t div  = (mseq_held_step >= 0) ? 1 : 3;

    for (uint8_t i = 0; i < 7; i++) {
        uint8_t col = 8 + i;
        HSV dh = {DEG_HUES[i], 255, (i == deg) ? (uint8_t)(255 / div) : (uint8_t)(40 / div)};
        RGB dr = hsv_to_rgb(dh);
        set_vis_led_rgb(col, 0, dr.r, dr.g, dr.b);

        uint8_t oct_idx = (uint8_t)(oct + 3);
        if (i == oct_idx) set_vis_led_rgb(col, 1, 220 / div, 240 / div, 255 / div);
        else if (i == 3)  set_vis_led_rgb(col, 1, 24, 30, 36);

        if (i <= gate) set_vis_led_rgb(col, 2, (i == 4) ? (255 / div) : 0, 210 / div, (i == 4) ? (180 / div) : (240 / div));
        if (i <= vel)  set_vis_led_rgb(col, 3, (i * 40) / div, (240 - i * 25) / div, (200 - i * 30) / div);
        if (i <= prob) set_vis_led_rgb(col, 4, (160 + i * 15) / div, (20 + i * 10) / div, 255 / div);
    }
}

static void process_mseq_key(uint8_t vis_row, uint8_t vis_col, bool pressed) {
    mseq_init();
    if (vis_row < 4 && vis_col < 8) {
        uint8_t s = (vis_row * 8) + vis_col;
        if (s >= mseq_length) return;
        if (pressed) {
            mseq_held_step   = (int8_t)s;
            mseq_held_was_on = mseq_steps[s].active;
            mseq_held_edited = false;
            mseq_held_timer  = timer_read();
            if (!mseq_steps[s].active) {
                mseq_steps[s].active = true;
                mseq_steps[s].deg    = mseq_def_deg;
                mseq_steps[s].oct    = mseq_def_oct;
                mseq_steps[s].gate   = mseq_def_gate;
                mseq_steps[s].vel    = mseq_def_vel;
                mseq_steps[s].prob   = mseq_def_prob;
            }
        } else if (mseq_held_step == (int8_t)s) {
            if (mseq_held_was_on && !mseq_held_edited && timer_elapsed(mseq_held_timer) < 300) {
                mseq_steps[s].active = false;
            }
            mseq_held_step = -1;
        }
        return;
    }

    if (!pressed) return;
    if (vis_row == 4 && vis_col < 8) {
        if (vis_col == 0) {
            mseq_playing = !mseq_playing;
            if (!mseq_playing) { mseq_stop_sounding(); mseq_pos = 0; }
            else { mseq_last_tick = timer_read32() - mseq_step_ms; }
        } else if (vis_col == 1) {
            for (uint8_t i = 0; i < 32; i++) mseq_steps[i].active = false;
            mseq_stop_sounding();
        } else if (vis_col == 2) {
            for (uint8_t i = 0; i < mseq_length; i++) {
                mseq_steps[i].active = ((rand() % 100) < 55);
                mseq_steps[i].deg    = (uint8_t)(rand() % 7);
                mseq_steps[i].oct    = (int8_t)((rand() % 3) - 1);
                mseq_steps[i].gate   = (uint8_t)(1 + (rand() % 4));
                mseq_steps[i].vel    = (uint8_t)(2 + (rand() % 5));
                mseq_steps[i].prob   = 6;
            }
        } else if (vis_col == 3) {
            octave = (octave > 0) ? (octave - 1) : 0;
        } else if (vis_col == 4) {
            octave = (octave < 7) ? (octave + 1) : 7;
        } else if (vis_col == 5) {
            mseq_length = (mseq_length == 8) ? 16 : (mseq_length == 16) ? 32 : 8;
            if (mseq_pos >= mseq_length) mseq_pos = 0;
        } else if (vis_col == 6) {
            mseq_step_ms = (mseq_step_ms < 400) ? (mseq_step_ms + 10) : 400;
        } else if (vis_col == 7) {
            mseq_step_ms = (mseq_step_ms > 55) ? (mseq_step_ms - 10) : 55;
        }
        return;
    }

    if (vis_col >= 8 && vis_col < 15) {
        uint8_t idx = vis_col - 8;
        if (mseq_held_step >= 0) {
            mseq_step_t *st = &mseq_steps[mseq_held_step];
            mseq_held_edited = true;
            if (vis_row == 0) st->deg  = idx;
            if (vis_row == 1) st->oct  = (int8_t)idx - 3;
            if (vis_row == 2) st->gate = idx;
            if (vis_row == 3) st->vel  = idx;
            if (vis_row == 4) st->prob = idx;
        } else {
            if (vis_row == 0) mseq_def_deg  = idx;
            if (vis_row == 1) mseq_def_oct  = (int8_t)idx - 3;
            if (vis_row == 2) mseq_def_gate = idx;
            if (vis_row == 3) mseq_def_vel  = idx;
            if (vis_row == 4) mseq_def_prob = idx;
        }
    }
}

// ============================================================================
// MODE 7: Live Punch-In Performance FX Mode (15x5 Momentary / Latch FX Pads)
// ============================================================================
// Sends Ch 16 CC 60..74 (15 FX columns x 5 intensity rows -> val 25..127 while held, 0 on release;
// or toggle latch when bottom-right key (row 4, col 14) is toggled ON!).
// Suggested Ableton Master/Bus FX Rack mapping (cols 0..14):
//   0: Beat Repeat 1/4   1: Beat Repeat 1/8   2: Beat Repeat 1/16  3: Beat Repeat 1/32
//   4: Tape Stop         5: Half-Time         6: LP Filter Sweep   7: HP Filter Sweep
//   8: Reverb Throw      9: Delay Freeze     10: Stutter Gate     11: Bitcrush/Redux
//  12: Reverse/Glitch   13: Vinyl/Noise      14: Latch Toggle (row 4) + Drop/Bypass (rows 0..3)
static uint8_t fx_col_val[15]   = {0};
static bool    fx_latch_mode    = false;

static void fx_clear_all(void) {
    for (uint8_t c = 0; c < 15; c++) {
        if (fx_col_val[c] != 0) {
            fx_col_val[c] = 0;
            midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_FX_BASE + c, 0);
        }
    }
}

static void update_punch_fx_leds(void) {
    rgb_matrix_set_color_all(0, 0, 0);
    static const uint8_t FX_HUES[15] = {0, 8, 16, 24, 38, 52, 90, 128, 155, 175, 195, 215, 232, 246, 200};
    for (uint8_t c = 0; c < 15; c++) {
        HSV hsv = {FX_HUES[c], 255, 255};
        RGB rgb = hsv_to_rgb(hsv);
        uint8_t active_rows = (fx_col_val[c] == 0) ? 0 : (uint8_t)(1U + ((uint16_t)fx_col_val[c] * 4U) / 127U);
        if (active_rows > 5) active_rows = 5;
        for (uint8_t r = 0; r < 5; r++) {
            if (c == 14 && r == 4) {
                set_vis_led_rgb(c, r, fx_latch_mode ? 255 : 50, fx_latch_mode ? 255 : 50, fx_latch_mode ? 255 : 60);
                continue;
            }
            uint8_t lvl = 5 - r;
            if (lvl <= active_rows) {
                set_vis_led_rgb(c, r, rgb.r, rgb.g, rgb.b);
            } else if (r == 4) {
                set_vis_led_rgb(c, r, rgb.r / 7, rgb.g / 7, rgb.b / 7);
            }
        }
    }
}

static void process_punch_fx_key(uint8_t vis_row, uint8_t vis_col, bool pressed) {
    if (vis_col == 14 && vis_row == 4) {
        if (pressed) {
            fx_latch_mode = !fx_latch_mode;
            if (!fx_latch_mode) fx_clear_all();
        }
        return;
    }
    static const uint8_t FX_INTENSITY[5] = {127, 102, 76, 51, 26};  // Top=max, Bottom=subtle
    uint8_t target = FX_INTENSITY[vis_row];
    if (fx_latch_mode) {
        if (pressed) {
            uint8_t next = (fx_col_val[vis_col] == target) ? 0 : target;
            fx_col_val[vis_col] = next;
            midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_FX_BASE + vis_col, next);
        }
    } else {
        uint8_t next = pressed ? target : 0;
        fx_col_val[vis_col] = next;
        midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_FX_BASE + vis_col, next);
    }
}

// ============================================================================
// MODE 8: Alternate Playing Layouts (In-Key / Dual-Zone Split / Harmonic Table)
// ============================================================================
// Top-right col 14, row 0 cycles sub-layout:
//   0 = In-Key (No Wrong Notes, 4th-row-step diatonic fretboard, all 14 cols)
//   1 = Dual-Zone Split (Left 7 cols = Ch 1 Bass/Low, Right 7 cols = Ch 2 Lead +2 oct)
//   2 = Harmonic Table / Tonnetz (up = +7 fifth, right = +4 M3, diagonal = +3 m3!)
// Col 14, rows 1..4: Oct+, Oct-, Key+, Key-
static uint8_t alt_layout_sub = 0;  // 0=In-Key, 1=Split, 2=Harmonic Table
static uint8_t alt_held_note[MATRIX_ROWS][MATRIX_COLS];
static uint8_t alt_held_chan[MATRIX_ROWS][MATRIX_COLS];
static bool    alt_initted = false;

static void alt_init(void) {
    if (alt_initted) return;
    alt_initted = true;
    for (uint8_t r = 0; r < MATRIX_ROWS; r++)
        for (uint8_t c = 0; c < MATRIX_COLS; c++)
            alt_held_note[r][c] = 0xFF;
}

static void alt_stop_all(void) {
    alt_init();
    for (uint8_t r = 0; r < MATRIX_ROWS; r++) {
        for (uint8_t c = 0; c < MATRIX_COLS; c++) {
            if (alt_held_note[r][c] != 0xFF) {
                midi_send_noteoff(&midi_device, alt_held_chan[r][c], alt_held_note[r][c], 0);
                alt_held_note[r][c] = 0xFF;
            }
        }
    }
}

static uint8_t alt_note_for_pos(uint8_t vis_row, uint8_t vis_col, uint8_t *out_chan) {
    uint8_t row_from_bot = 4 - vis_row;  // 0=bottom .. 4=top
    if (alt_layout_sub == 0) {
        // In-Key: +1 scale degree right, +3 scale degrees up (4th in 7-note scale)
        *out_chan = 0;
        return scale_degree_to_midi((int16_t)(row_from_bot * 3 + vis_col), (int8_t)(octave));
    } else if (alt_layout_sub == 1) {
        // Dual-Zone Split: cols 0..6 Ch 1 lower octave, cols 7..13 Ch 2 +2 octaves
        if (vis_col < 7) {
            *out_chan = 0;
            return scale_degree_to_midi((int16_t)(row_from_bot * 3 + vis_col), (int8_t)(octave - 1));
        } else {
            *out_chan = 1;
            return scale_degree_to_midi((int16_t)(row_from_bot * 3 + (vis_col - 7)), (int8_t)(octave + 1));
        }
    } else {
        // Harmonic Table / Tonnetz: up = +7 (P5), right = +4 (M3)
        *out_chan = 0;
        int16_t m = (int16_t)((octave) * 12) + (int16_t)key_signature + (int16_t)(row_from_bot * 7) + (int16_t)(vis_col * 4) - 12;
        while (m < 24) m += 12;
        while (m > 108) m -= 12;
        return (uint8_t)m;
    }
}

static void update_alt_play_leds(void) {
    alt_init();
    rgb_matrix_set_color_all(0, 0, 0);

    for (uint8_t r = 0; r < 5; r++) {
        for (uint8_t c = 0; c < 14; c++) {
            uint8_t ch = 0;
            uint8_t note = alt_note_for_pos(r, c, &ch);
            uint8_t rel  = (uint8_t)((note + 12 - key_signature) % 12);
            if (alt_held_note[r][c] != 0xFF) {
                set_vis_led_rgb(c, r, 255, 255, 255);
            } else if (rel == 0) {
                if (alt_layout_sub == 1 && c >= 7) set_vis_led_rgb(c, r, 255, 190, 80);
                else                               set_vis_led_rgb(c, r, 230, 240, 255);
            } else if (is_in_scale(rel)) {
                if (alt_layout_sub == 1 && c >= 7) set_vis_led_rgb(c, r, 35, 16, 48);
                else if (alt_layout_sub == 2)      set_vis_led_rgb(c, r, 16, 45, 70);
                else                               set_vis_led_rgb(c, r, 18, 32, 55);
            }
        }
    }

    // Col 14 utility strip — unified OCT+(0) & OCT-(1) with Normal mode!
    set_vis_led_rgb(14, 0, 40, 120, 40);   // OCT +
    set_vis_led_rgb(14, 1, 120, 40, 40);   // OCT -
    set_vis_led_rgb(14, 2, 60, 60, 140);   // KEY +
    set_vis_led_rgb(14, 3, 40, 40, 100);   // KEY -
    if (alt_layout_sub == 0)      set_vis_led_rgb(14, 4, 0, 220, 255);   // In-Key: Cyan
    else if (alt_layout_sub == 1) set_vis_led_rgb(14, 4, 255, 160, 0);   // Split: Amber
    else                          set_vis_led_rgb(14, 4, 200, 60, 255);  // Harmonic Table: Purple
}

static void process_alt_play_key(uint8_t vis_row, uint8_t vis_col, bool pressed) {
    alt_init();
    if (vis_col == 14) {
        if (!pressed) return;
        if (vis_row == 0) { alt_stop_all(); if (octave < 7) octave++; }
        if (vis_row == 1) { alt_stop_all(); if (octave > 1) octave--; }
        if (vis_row == 2) setKeyLEDs((int8_t)(key_signature + 1));
        if (vis_row == 3) setKeyLEDs((int8_t)(key_signature - 1));
        if (vis_row == 4) { alt_stop_all(); alt_layout_sub = (alt_layout_sub + 1) % 3; }
        return;
    }
    if (pressed) {
        uint8_t ch = 0;
        uint8_t note = alt_note_for_pos(vis_row, vis_col, &ch);
        alt_held_note[vis_row][vis_col] = note;
        alt_held_chan[vis_row][vis_col] = ch;
        midi_send_noteon(&midi_device, ch, note, 115);
    } else if (alt_held_note[vis_row][vis_col] != 0xFF) {
        midi_send_noteoff(&midi_device, alt_held_chan[vis_row][vis_col], alt_held_note[vis_row][vis_col], 0);
        alt_held_note[vis_row][vis_col] = 0xFF;
    }
}

// ============================================================================
// MODE 9: Dynamic Guide-Tone / Tension-Resolution Fretboard (Part 2 #1)
// ============================================================================
// Uses the live 5-string bass fretboard (exact same playing keys as Normal mode!)
// but dynamically colors every fret by its HARMONIC ROLE against the live
// sounding chord coming from Ableton playback feedback (Ch 2..13):
//   - Root & 5th of active chord  = Crisp White
//   - 3rds & 7ths (Guide Tones!)  = Bright Gold (the magic voice-leading targets!)
//   - 9th / 11th / 13th tensions  = Soft Aqua-Cyan
//   - Other in-scale notes        = Dim Cool Slate
//   - Out-of-scale / avoid notes  = Off
static void update_guide_tone_leds(void) {
    rgb_matrix_set_color_all(0, 0, 0);

    // Determine active chord root (lowest active feedback note across Ch 2..13; fallback to key_signature)
    uint8_t lowest_midi = 127;
    bool    has_fb      = false;
    uint16_t fb_pc_mask = 0;

    for (uint8_t t = 0; t < FB_NUM_TRACKS; t++) {
        for (uint8_t i = 0; i < FB_MAX_NOTES_PER_TRACK; i++) {
            uint8_t n = fb_notes[t][i].note;
            if (n == 0xFF) continue;
            has_fb = true;
            fb_pc_mask |= (uint16_t)(1U << (n % 12));
            if (n < lowest_midi) lowest_midi = n;
        }
    }
    uint8_t chord_root_pc = has_fb ? (uint8_t)(lowest_midi % 12) : key_signature;

    // Infer diatonic 3rd (3 or 4) and 7th (10 or 11) relative to chord_root_pc
    uint8_t third_iv = 4;
    if ((fb_pc_mask & (1U << ((chord_root_pc + 3) % 12))) ||
        (!is_in_scale((chord_root_pc + 4 + 12 - key_signature) % 12) &&
          is_in_scale((chord_root_pc + 3 + 12 - key_signature) % 12))) {
        third_iv = 3;
    }
    uint8_t seventh_iv = 10;
    if ((fb_pc_mask & (1U << ((chord_root_pc + 11) % 12))) ||
        (!is_in_scale((chord_root_pc + 10 + 12 - key_signature) % 12) &&
          is_in_scale((chord_root_pc + 11 + 12 - key_signature) % 12))) {
        seventh_iv = 11;
    }

    for (int y = 0; y < MATRIX_ROWS; y++) {
        for (int x = 2; x < MATRIX_COLS; x++) {
            uint16_t keycode = pgm_read_word(&keymaps[0][y][x]);
            int16_t  km      = (int16_t)(keycode - MI_Cs3 + 60) + (octave - 3) * 12;
            uint8_t  pc      = (uint8_t)((km + 120) % 12);
            uint8_t  iv      = (uint8_t)((pc + 12 - chord_root_pc) % 12);
            uint8_t  led     = g_led_config.matrix_co[y][x];
            if (led == NO_LED) continue;

            if (iv == 0) {
                rgb_matrix_set_color(led, 255, 255, 255);      // Active Chord Root: Pure White
            } else if (iv == third_iv || iv == seventh_iv) {
                rgb_matrix_set_color(led, 255, 195, 0);        // Guide Tones (3rd & 7th): Bright Gold!
            } else if (iv == 7 || (iv == 6 && !is_in_scale((chord_root_pc + 7 + 12 - key_signature) % 12))) {
                rgb_matrix_set_color(led, 130, 150, 175);      // 5th: Soft Cool White
            } else if (is_in_scale(relativeNotes[y][x])) {
                if (iv == 2 || iv == 5 || iv == 6 || iv == 9 || iv == 8) {
                    rgb_matrix_set_color(led, 20, 130, 165);   // Color Extensions (9/11/13): Soft Cyan
                } else {
                    rgb_matrix_set_color(led, 18, 22, 34);     // Other scale tones: Dim Slate
                }
            }
        }
    }

    // Show subtle amber indicator on top-right RISKY LED to signal Guide-Tone mode
    rgb_matrix_set_color(g_led_config.matrix_co[0][0], 255, 180, 0);
}

// ============================================================================
// MODE 10: Modal Interchange "Brightness Matrix" (Part 2 #2)
// ============================================================================
// 5 Rows = 5 Parallel Modes of current key_signature ordered BRIGHTEST -> DARKEST:
//   Row 0: Lydian     {0, 2, 4, 6, 7, 9, 11}  (Bright Gold-White)
//   Row 1: Major      {0, 2, 4, 5, 7, 9, 11}  (Crisp Ice-Blue)
//   Row 2: Mixolydian {0, 2, 4, 5, 7, 9, 10}  (Warm Teal)
//   Row 3: Dorian     {0, 2, 3, 5, 7, 9, 10}  (Cool Purple)
//   Row 4: Minor      {0, 2, 3, 5, 7, 8, 10}  (Deep Magenta/Red)
// Cols 0..6  = Diatonic Triads I..VII of that mode
// Cols 7..13 = Diatonic 7th Chords I7..VII7 of that mode
// Col 14     = Key+, Key-, Oct+, Oct-, Add9 toggle
static const uint8_t MODAL_SCALES[5][7] = {
    {0, 2, 4, 6, 7, 9, 11},  // 0: Lydian
    {0, 2, 4, 5, 7, 9, 11},  // 1: Major (Ionian)
    {0, 2, 4, 5, 7, 9, 10},  // 2: Mixolydian
    {0, 2, 3, 5, 7, 9, 10},  // 3: Dorian
    {0, 2, 3, 5, 7, 8, 10},  // 4: Natural Minor (Aeolian)
};

static bool    modal_add9 = false;
static uint8_t modal_held_notes[6] = {0};
static uint8_t modal_held_count    = 0;
static int8_t  modal_held_r        = -1;
static int8_t  modal_held_c        = -1;

static void modal_stop_chord(void) {
    for (uint8_t i = 0; i < modal_held_count; i++) {
        midi_send_noteoff(&midi_device, 0, modal_held_notes[i], 0);
    }
    modal_held_count = 0;
    modal_held_r = -1;
    modal_held_c = -1;
}

static void update_modal_matrix_leds(void) {
    rgb_matrix_set_color_all(0, 0, 0);
    static const uint8_t ROW_RGB[5][3] = {
        {255, 220,  90},  // Row 0 Lydian: Bright Gold
        { 80, 190, 255},  // Row 1 Major: Ice Blue
        { 40, 210, 150},  // Row 2 Mixolydian: Teal
        {130,  70, 255},  // Row 3 Dorian: Purple
        {220,  40, 110},  // Row 4 Minor: Deep Magenta
    };
    for (uint8_t r = 0; r < 5; r++) {
        for (uint8_t c = 0; c < 14; c++) {
            uint8_t deg = c % 7;
            bool is_held = (modal_held_r == (int8_t)r && modal_held_c == (int8_t)c);
            if (is_held) {
                set_vis_led_rgb(c, r, 255, 255, 255);
            } else {
                uint8_t div = (deg == 0) ? 1 : (c >= 7 ? 3 : 4);
                set_vis_led_rgb(c, r, ROW_RGB[r][0] / div, ROW_RGB[r][1] / div, ROW_RGB[r][2] / div);
            }
        }
    }
    set_vis_led_rgb(14, 0, 40, 130, 40);  // Oct + (unified with Normal & Alt Play!)
    set_vis_led_rgb(14, 1, 130, 40, 40);  // Oct -
    set_vis_led_rgb(14, 2, 70, 70, 150);  // Key +
    set_vis_led_rgb(14, 3, 40, 40, 100);  // Key -
    set_vis_led_rgb(14, 4, modal_add9 ? 0 : 25, modal_add9 ? 220 : 25, modal_add9 ? 255 : 35); // Add9
}

static void process_modal_matrix_key(uint8_t vis_row, uint8_t vis_col, bool pressed) {
    if (vis_col == 14) {
        if (!pressed) return;
        if (vis_row == 0 && octave < 6) octave++;
        if (vis_row == 1 && octave > 1) octave--;
        if (vis_row == 2) setKeyLEDs((int8_t)(key_signature + 1));
        if (vis_row == 3) setKeyLEDs((int8_t)(key_signature - 1));
        if (vis_row == 4) modal_add9 = !modal_add9;
        return;
    }

    if (pressed) {
        modal_stop_chord();
        uint8_t deg     = vis_col % 7;
        bool    is_7th  = (vis_col >= 7);
        int16_t base    = (int16_t)((octave + 1) * 12) + (int16_t)key_signature;
        const uint8_t *sc = MODAL_SCALES[vis_row];

        uint8_t offsets[5] = {0, 2, 4, 6, 1};
        uint8_t count = is_7th ? 4 : 3;
        for (uint8_t k = 0; k < count; k++) {
            uint8_t d   = (uint8_t)((deg + offsets[k]) % 7);
            int16_t oct = ((deg + offsets[k]) >= 7) ? 12 : 0;
            int16_t n   = base + sc[d] + oct;
            if (n >= 0 && n <= 127 && modal_held_count < 6) {
                modal_held_notes[modal_held_count++] = (uint8_t)n;
                midi_send_noteon(&midi_device, 0, (uint8_t)n, 112);
            }
        }
        if (modal_add9) {
            uint8_t d9 = (uint8_t)((deg + 1) % 7);
            int16_t n9 = base + sc[d9] + 12 + (((deg + 1) >= 7) ? 12 : 0);
            if (n9 >= 0 && n9 <= 127 && modal_held_count < 6) {
                modal_held_notes[modal_held_count++] = (uint8_t)n9;
                midi_send_noteon(&midi_device, 0, (uint8_t)n9, 100);
            }
        }
        modal_held_r = (int8_t)vis_row;
        modal_held_c = (int8_t)vis_col;
    } else if (modal_held_r == (int8_t)vis_row && modal_held_c == (int8_t)vis_col) {
        modal_stop_chord();
    }
}

// ============================================================================
// MODE 11: Omnichord / Autoharp "Strum Strip" (Part 2 #3)
// ============================================================================
// Swipe your fingers across all 15 columns to strum the active chord across 4 octaves!
// Harmony source: automatically tracks Ableton's playing chord (Ch 2..13 feedback),
// OR tap bottom row cols 0..6 (degrees I..VII) to latch a chord manually!
// Rows 0..3 = 4 strum voicing flavors across cols 0..14:
//   Row 0: 9th/13th Sparkle Harp (high airy extensions)
//   Row 1: Open Spread Triad/7th
//   Row 2: Close Voicing Strum
//   Row 3: Power / Fifths + Octaves
// Row 4: Cols 0..6 = Latch chord root I..VII | Col 7 = Auto-Follow Ableton | Cols 8..14 = Sustain/Release/Oct
static uint8_t strum_chord_deg    = 0;
static bool    strum_auto_ableton = true;
static uint8_t strum_held_note[4][15];
static bool    strum_initted      = false;
static uint16_t strum_flash_at[4][15];

static void strum_init(void) {
    if (strum_initted) return;
    strum_initted = true;
    for (uint8_t r = 0; r < 4; r++) {
        for (uint8_t c = 0; c < 15; c++) {
            strum_held_note[r][c] = 0xFF;
            strum_flash_at[r][c]  = 0;
        }
    }
}

static void strum_stop_all(void) {
    strum_init();
    for (uint8_t r = 0; r < 4; r++) {
        for (uint8_t c = 0; c < 15; c++) {
            if (strum_held_note[r][c] != 0xFF) {
                midi_send_noteoff(&midi_device, 0, strum_held_note[r][c], 0);
                strum_held_note[r][c] = 0xFF;
            }
        }
    }
}

static uint8_t strum_note_for(uint8_t vis_row, uint8_t vis_col) {
    // Collect active chord pitch classes from Ableton feedback if enabled and present
    uint8_t chord_pcs[6];
    uint8_t cnt = 0;
    if (strum_auto_ableton) {
        uint16_t mask = 0;
        for (uint8_t t = 0; t < FB_NUM_TRACKS; t++) {
            for (uint8_t i = 0; i < FB_MAX_NOTES_PER_TRACK; i++) {
                if (fb_notes[t][i].note != 0xFF) mask |= (uint16_t)(1U << (fb_notes[t][i].note % 12));
            }
        }
        for (uint8_t p = 0; p < 12 && cnt < 6; p++) {
            if (mask & (1U << p)) chord_pcs[cnt++] = p;
        }
    }
    if (cnt < 2) {
        // Build diatonic chord from latched strum_chord_deg in active scale
        uint8_t sc[12];
        uint8_t sn = get_scale_intervals(sc);
        uint8_t degs[5] = {0, 2, 4, 6, 1};
        uint8_t want = (vis_row == 0) ? 5 : (vis_row == 3) ? 2 : 4;
        cnt = 0;
        for (uint8_t k = 0; k < want; k++) {
            uint8_t d = (vis_row == 3) ? ((k == 0) ? 0 : 4) : degs[k];
            chord_pcs[cnt++] = (uint8_t)((key_signature + sc[(strum_chord_deg + d) % sn]) % 12);
        }
    }
    uint8_t idx = vis_col % cnt;
    uint8_t oct_add = vis_col / cnt;
    int16_t base_oct = (vis_row == 0) ? (octave + 1) : (vis_row == 3) ? (octave - 1) : octave;
    int16_t note = (base_oct + (int16_t)oct_add) * 12 + (int16_t)chord_pcs[idx];
    if (vis_row == 1 && (vis_col & 1)) note += 12;  // Open spread voicing
    while (note < 24) note += 12;
    while (note > 114) note -= 12;
    return (uint8_t)note;
}

static void update_strum_leds(void) {
    strum_init();
    rgb_matrix_set_color_all(0, 0, 0);
    static const uint8_t STRUM_ROW_RGB[4][3] = {
        {255, 130, 220}, // Row 0: Sparkle Pink
        { 90, 210, 255}, // Row 1: Open Cyan
        {130, 255, 150}, // Row 2: Close Mint
        {255, 150,  40}, // Row 3: Power Amber
    };
    for (uint8_t r = 0; r < 4; r++) {
        for (uint8_t c = 0; c < 15; c++) {
            if (strum_held_note[r][c] != 0xFF || (strum_flash_at[r][c] != 0 && timer_elapsed(strum_flash_at[r][c]) < 220)) {
                set_vis_led_rgb(c, r, 255, 255, 255);
            } else {
                uint8_t div = ((c % 3) == 0) ? 2 : 5;
                set_vis_led_rgb(c, r, STRUM_ROW_RGB[r][0] / div, STRUM_ROW_RGB[r][1] / div, STRUM_ROW_RGB[r][2] / div);
            }
        }
    }
    // Row 4: chord degrees I..VII (cols 0..6) + Auto-Follow (col 7) + Oct-/+ (cols 13..14)
    for (uint8_t c = 0; c < 7; c++) {
        if (!strum_auto_ableton && c == strum_chord_deg) set_vis_led_rgb(c, 4, 255, 200, 40);
        else                                             set_vis_led_rgb(c, 4, 45, 35, 15);
    }
    set_vis_led_rgb(7, 4, strum_auto_ableton ? 0 : 25, strum_auto_ableton ? 240 : 40, strum_auto_ableton ? 255 : 40);
    set_vis_led_rgb(13, 4, 120, 40, 40);
    set_vis_led_rgb(14, 4, 40, 120, 40);
}

static void process_strum_key(uint8_t vis_row, uint8_t vis_col, bool pressed) {
    strum_init();
    if (vis_row == 4) {
        if (!pressed) return;
        if (vis_col < 7) { strum_chord_deg = vis_col; strum_auto_ableton = false; }
        else if (vis_col == 7) { strum_auto_ableton = !strum_auto_ableton; }
        else if (vis_col == 13 && octave > 1) { strum_stop_all(); octave--; }
        else if (vis_col == 14 && octave < 6) { strum_stop_all(); octave++; }
        return;
    }
    if (pressed) {
        uint8_t note = strum_note_for(vis_row, vis_col);
        strum_held_note[vis_row][vis_col] = note;
        strum_flash_at[vis_row][vis_col]  = timer_read();
        midi_send_noteon(&midi_device, 0, note, (uint8_t)(95 + (vis_col * 2)));
    } else if (strum_held_note[vis_row][vis_col] != 0xFF) {
        midi_send_noteoff(&midi_device, 0, strum_held_note[vis_row][vis_col], 0);
        strum_held_note[vis_row][vis_col] = 0xFF;
    }
}

// ============================================================================
// MODE 12: 5-Lane Polymetric Phase Sequencer (Lengths 1..15!) (Part 2 #4)
// ============================================================================
// 5 independent rows with prime/odd default lengths: 5, 7, 11, 13, 15 steps!
// Tap any active-range cell to toggle a scale-locked note on that lane.
// Double-tap a cell beyond (or at) a lane's boundary — OR set via Ch 16 CC — to change lane length!
// Tapping a cell outside a lane's current length immediately resizes that lane to that length!
static uint16_t poly_steps[5]     = {0x0015, 0x0029, 0x0149, 0x0491, 0x1111};
static uint8_t  poly_len[5]       = {5, 7, 11, 13, 15};
static uint8_t  poly_pos[5]       = {0, 0, 0, 0, 0};
static uint8_t  poly_deg[5]       = {0, 2, 4, 6, 8};  // Scale degree per lane (row 4 low -> row 0 high)
static int16_t  poly_sounding[5]  = {-1, -1, -1, -1, -1};
static uint32_t poly_off_at[5]    = {0, 0, 0, 0, 0};
static bool     poly_playing      = true;
static uint16_t poly_step_ms      = 150;
static uint32_t poly_last_tick    = 0;

static void poly_stop_all(void) {
    for (uint8_t r = 0; r < 5; r++) {
        if (poly_sounding[r] >= 0) {
            midi_send_noteoff(&midi_device, 0, (uint8_t)poly_sounding[r], 0);
            poly_sounding[r] = -1;
        }
    }
}

static void poly_tick(void) {
    uint32_t now = timer_read32();
    for (uint8_t r = 0; r < 5; r++) {
        if (poly_sounding[r] >= 0 && (int32_t)(now - poly_off_at[r]) >= 0) {
            midi_send_noteoff(&midi_device, 0, (uint8_t)poly_sounding[r], 0);
            poly_sounding[r] = -1;
        }
    }
    if (!poly_playing || (now - poly_last_tick) < poly_step_ms) return;
    poly_last_tick = now;

    for (uint8_t r = 0; r < 5; r++) {
        uint8_t p = poly_pos[r];
        if (poly_steps[r] & (1U << p)) {
            if (poly_sounding[r] >= 0) {
                midi_send_noteoff(&midi_device, 0, (uint8_t)poly_sounding[r], 0);
            }
            uint8_t note = scale_degree_to_midi((int16_t)poly_deg[4 - r], (int8_t)(octave + 1));
            midi_send_noteon(&midi_device, 0, note, 105);
            poly_sounding[r] = note;
            poly_off_at[r]   = now + (poly_step_ms * 3UL) / 4UL;
        }
        poly_pos[r] = (uint8_t)((p + 1) % poly_len[r]);
    }
}

static void update_poly_leds(void) {
    rgb_matrix_set_color_all(0, 0, 0);
    static const uint8_t LANE_RGB[5][3] = {
        {255,  80, 220},
        { 80, 190, 255},
        { 60, 240, 140},
        {255, 200,  40},
        {255,  90,  40},
    };
    for (uint8_t r = 0; r < 5; r++) {
        uint8_t cur = (poly_pos[r] + poly_len[r] - 1) % poly_len[r];
        for (uint8_t c = 0; c < 15; c++) {
            if (c >= poly_len[r]) {
                if (c == poly_len[r]) set_vis_led_rgb(c, r, 16, 16, 22); // Subtle boundary marker
                continue;
            }
            bool hit = (poly_steps[r] & (1U << c)) != 0;
            bool ph  = poly_playing && (c == cur);
            if (ph && hit) set_vis_led_rgb(c, r, 255, 255, 255);
            else if (ph)   set_vis_led_rgb(c, r, LANE_RGB[r][0] / 3, LANE_RGB[r][1] / 3, LANE_RGB[r][2] / 3);
            else if (hit)  set_vis_led_rgb(c, r, LANE_RGB[r][0], LANE_RGB[r][1], LANE_RGB[r][2]);
            else           set_vis_led_rgb(c, r, 10, 12, 16);
        }
    }
}

static void process_poly_key(uint8_t vis_row, uint8_t vis_col, bool pressed) {
    if (!pressed) return;
    if (vis_col >= poly_len[vis_row]) {
        // Tap beyond lane end: extend lane length to include this column!
        poly_len[vis_row] = vis_col + 1;
        poly_steps[vis_row] |= (1U << vis_col);
    } else if (vis_col == (poly_len[vis_row] - 1) && (poly_steps[vis_row] & (1U << vis_col)) && poly_len[vis_row] > 2) {
        // Tapping an already-lit end cap shrinks or toggles cleanly
        poly_steps[vis_row] ^= (1U << vis_col);
    } else {
        poly_steps[vis_row] ^= (1U << vis_col);
    }
}

// ============================================================================
// MODE 19: Classic Suzuki Omnichord Mode (Circle-of-Fifths + Dual Strumplate!)
// ============================================================================
// Cols 0..11 (12 Circle-of-Fifths roots: Db, Ab, Eb, Bb, F, C, G, D, A, E, B, F#)
// Rows 0..4  (5 Chord Qualities):
//   Row 0: Major      (Maj)
//   Row 1: Minor      (Min)
//   Row 2: Dominant 7 (7)
//   Row 3: Major 7    (Maj7)
//   Row 4: Minor 7    (Min7)
//   Multi-button Omnichord combos (hold 2 qualities on same root col):
//     Maj + Min = Diminished (dim7) | Maj + 7 = Augmented (aug) | Min + 7 = Sus4!
// Col 12 (Controls):
//   Row 0: PAD ON/OFF (chord pad plays when chord key pressed)
//   Row 1: HOLD/MEM   (Omnichord Chord Memory latch)
//   Row 2: OCT +
//   Row 3: OCT -
//   Row 4: STOP       (instant silence for pad + ringing strumplate strings)
// Cols 13 & 14 (Dual Vertical Strumplate — 5 rows each, Row 0 high -> Row 4 low):
//   Col 13 (Left strum col):  Warm core chord tones at soft/medium velocity (vel 82)
//   Col 14 (Right strum col): Bright +1 octave / accent sheen at high velocity (vel 124)
//   Strum either column or BOTH together for massive 10-note cascading Omnichord sweeps!
static const uint8_t OMNI_COF_ROOTS[12] = {
    1, 8, 3, 10, 5, 0, 7, 2, 9, 4, 11, 6   // Db, Ab, Eb, Bb, F, C, G, D, A, E, B, F#
};

// Intervals for each quality: 0=Maj, 1=Min, 2=Dom7, 3=Maj7, 4=Min7, 5=Dim7, 6=Aug, 7=Sus4
static const int8_t OMNI_CHORD_IVS[8][5] = {
    {0, 4, 7, 12, 16},  // 0: Maj
    {0, 3, 7, 12, 15},  // 1: Min
    {0, 4, 7, 10, 14},  // 2: Dom7 (+9th top)
    {0, 4, 7, 11, 14},  // 3: Maj7 (+9th top)
    {0, 3, 7, 10, 14},  // 4: Min7 (+9th top)
    {0, 3, 6,  9, 12},  // 5: Dim7 (Maj + Min)
    {0, 4, 8, 12, 16},  // 6: Aug  (Maj + 7)
    {0, 5, 7, 12, 17},  // 7: Sus4 (Min + 7)
};

static uint8_t  omni_root_col       = 5;     // Default C (index 5 in Circle of Fifths)
static uint8_t  omni_quality        = 0;     // 0..7
static uint8_t  omni_held_row_mask  = 0;     // Bitmask of quality rows currently held on omni_root_col
static bool     omni_pad_enabled    = true;
static bool     omni_memory_latch   = false;
static uint8_t  omni_pad_notes[4]   = {0};
static uint8_t  omni_pad_count      = 0;

// Ringing strumplate note auto-decay pool (10 strings: 2 cols x 5 rows)
static int16_t  omni_str_note[2][5] = {{-1,-1,-1,-1,-1}, {-1,-1,-1,-1,-1}};
static uint32_t omni_str_off[2][5]  = {{0,0,0,0,0}, {0,0,0,0,0}};
static uint16_t omni_str_glow[2][5] = {{0,0,0,0,0}, {0,0,0,0,0}};

static void omni_stop_pad(void) {
    for (uint8_t i = 0; i < omni_pad_count; i++) {
        midi_send_noteoff(&midi_device, 0, omni_pad_notes[i], 0);
    }
    omni_pad_count = 0;
}

static void omni_stop_strings(void) {
    for (uint8_t sc = 0; sc < 2; sc++) {
        for (uint8_t r = 0; r < 5; r++) {
            if (omni_str_note[sc][r] >= 0) {
                midi_send_noteoff(&midi_device, 0, (uint8_t)omni_str_note[sc][r], 0);
                omni_str_note[sc][r] = -1;
                omni_str_off[sc][r]  = 0;
            }
        }
    }
}

static void omni_stop_all(void) {
    omni_stop_pad();
    omni_stop_strings();
    omni_held_row_mask = 0;
}

static void omni_play_pad(void) {
    omni_stop_pad();
    if (!omni_pad_enabled) return;
    int16_t base = (int16_t)(octave * 12) + (int16_t)OMNI_COF_ROOTS[omni_root_col];
    uint8_t cnt  = (omni_quality <= 1 || omni_quality == 6 || omni_quality == 7) ? 3 : 4;
    for (uint8_t i = 0; i < cnt && omni_pad_count < 4; i++) {
        int16_t n = base + OMNI_CHORD_IVS[omni_quality][i];
        if (n >= 0 && n <= 127) {
            omni_pad_notes[omni_pad_count++] = (uint8_t)n;
            midi_send_noteon(&midi_device, 0, (uint8_t)n, 78);
        }
    }
}

static void omni_tick(void) {
    uint32_t now = timer_read32();
    for (uint8_t sc = 0; sc < 2; sc++) {
        for (uint8_t r = 0; r < 5; r++) {
            if (omni_str_note[sc][r] >= 0 && (int32_t)(now - omni_str_off[sc][r]) >= 0) {
                midi_send_noteoff(&midi_device, 0, (uint8_t)omni_str_note[sc][r], 0);
                omni_str_note[sc][r] = -1;
                omni_str_off[sc][r]  = 0;
            }
        }
    }
}

static void update_omni_leds(void) {
    rgb_matrix_set_color_all(0, 0, 0);

    // 12 Circle-of-Fifths chord columns x 5 quality rows
    static const uint8_t Q_RGB[5][3] = {
        { 70, 175, 255},  // Row 0 Maj: Sky Blue
        {255, 130,  40},  // Row 1 Min: Warm Amber
        {170,  70, 255},  // Row 2 7: Purple
        { 60, 230, 180},  // Row 3 Maj7: Mint
        {255,  70, 150},  // Row 4 Min7: Rose
    };

    for (uint8_t c = 0; c < 12; c++) {
        uint8_t root_pc  = OMNI_COF_ROOTS[c];
        uint8_t rel      = (uint8_t)((root_pc + 12 - key_signature) % 12);
        bool    is_key   = (rel == 0);
        bool    in_sc    = is_in_scale(rel);

        for (uint8_t r = 0; r < 5; r++) {
            bool is_active = (c == omni_root_col) &&
                             ((omni_quality == r) ||
                              (omni_quality == 5 && (r == 0 || r == 1)) ||
                              (omni_quality == 6 && (r == 0 || r == 2)) ||
                              (omni_quality == 7 && (r == 1 || r == 2)));
            if (is_active) {
                set_vis_led_rgb(c, r, 255, 255, 255);  // Active latched chord: bright white
            } else if (is_key && r == 0) {
                set_vis_led_rgb(c, r, 150, 200, 255);  // Tonic landmark (I)
            } else if (in_sc) {
                set_vis_led_rgb(c, r, Q_RGB[r][0] / 5, Q_RGB[r][1] / 5, Q_RGB[r][2] / 5);
            } else {
                set_vis_led_rgb(c, r, Q_RGB[r][0] / 14, Q_RGB[r][1] / 14, Q_RGB[r][2] / 14);
            }
        }
    }

    // Col 12 Controls: PAD, HOLD, OCT+, OCT-, STOP
    set_vis_led_rgb(12, 0, 0, omni_pad_enabled ? 220 : 35, omni_pad_enabled ? 120 : 25);
    set_vis_led_rgb(12, 1, omni_memory_latch ? 255 : 40, omni_memory_latch ? 180 : 30, 0);
    set_vis_led_rgb(12, 2, 40, 120, 40);
    set_vis_led_rgb(12, 3, 120, 40, 40);
    set_vis_led_rgb(12, 4, 200, 25, 0);  // STOP

    // Cols 13 & 14 Dual Vertical Strumplate (Col 13 = warm soft/mid cyan-gold, Col 14 = bright accent gold-pink)
    for (uint8_t r = 0; r < 5; r++) {
        bool glow0 = (omni_str_glow[0][r] != 0 && timer_elapsed(omni_str_glow[0][r]) < 320);
        bool glow1 = (omni_str_glow[1][r] != 0 && timer_elapsed(omni_str_glow[1][r]) < 320);

        if (glow0) set_vis_led_rgb(13, r, 180, 255, 255);
        else       set_vis_led_rgb(13, r, 20, 75, 95);     // Left strumplate: calm cool teal

        if (glow1) set_vis_led_rgb(14, r, 255, 240, 150);
        else       set_vis_led_rgb(14, r, 95, 55, 15);     // Right strumplate: warm bright amber-gold
    }
}

static void process_omni_key(uint8_t vis_row, uint8_t vis_col, bool pressed) {
    // Cols 0..11: 12 Circle-of-Fifths chord buttons
    if (vis_col < 12) {
        if (pressed) {
            if (vis_col != omni_root_col) {
                omni_root_col      = vis_col;
                omni_held_row_mask = 0;
            }
            omni_held_row_mask |= (uint8_t)(1U << vis_row);

            // Classic Omnichord multi-button quality combos!
            if ((omni_held_row_mask & 0x03U) == 0x03U)      omni_quality = 5; // Maj + Min = Dim7
            else if ((omni_held_row_mask & 0x05U) == 0x05U) omni_quality = 6; // Maj + 7   = Aug
            else if ((omni_held_row_mask & 0x06U) == 0x06U) omni_quality = 7; // Min + 7   = Sus4
            else                                            omni_quality = vis_row;

            omni_play_pad();
        } else {
            if (vis_col == omni_root_col) {
                omni_held_row_mask &= (uint8_t)~(1U << vis_row);
                if (omni_held_row_mask == 0 && !omni_memory_latch) {
                    omni_stop_pad();
                }
            }
        }
        return;
    }

    // Col 12: Controls
    if (vis_col == 12) {
        if (!pressed) return;
        if (vis_row == 0) {
            omni_pad_enabled = !omni_pad_enabled;
            if (!omni_pad_enabled) omni_stop_pad();
        } else if (vis_row == 1) {
            omni_memory_latch = !omni_memory_latch;
            if (!omni_memory_latch && omni_held_row_mask == 0) omni_stop_pad();
        } else if (vis_row == 2 && octave < 6) {
            octave++;
        } else if (vis_row == 3 && octave > 1) {
            octave--;
        } else if (vis_row == 4) {
            omni_stop_all();
        }
        return;
    }

    // Cols 13 & 14: Dual Vertical Strumplate (Row 0 = high .. Row 4 = low)
    if (vis_col == 13 || vis_col == 14) {
        if (!pressed) return;
        uint8_t sc  = vis_col - 13;       // 0 = left col (soft/warm core), 1 = right col (loud/+1 oct bright accent)
        uint8_t idx = 4 - vis_row;        // 0 (bottom/low) .. 4 (top/high)

        // Retrigger cleanly if string is still ringing
        if (omni_str_note[sc][vis_row] >= 0) {
            midi_send_noteoff(&midi_device, 0, (uint8_t)omni_str_note[sc][vis_row], 0);
        }

        int16_t base = (int16_t)((octave + (sc == 1 ? 2 : 1)) * 12) + (int16_t)OMNI_COF_ROOTS[omni_root_col];
        int16_t note = base + OMNI_CHORD_IVS[omni_quality][idx];
        while (note < 24) note += 12;
        while (note > 118) note -= 12;

        uint8_t vel = (sc == 0) ? (uint8_t)(76 + idx * 4) : (uint8_t)(116 + idx * 2);
        midi_send_noteon(&midi_device, 0, (uint8_t)note, vel);
        omni_str_note[sc][vis_row] = note;
        omni_str_off[sc][vis_row]  = timer_read32() + 650UL;  // Natural SonicStrings harp ring-out
        omni_str_glow[sc][vis_row] = timer_read();
    }
}
