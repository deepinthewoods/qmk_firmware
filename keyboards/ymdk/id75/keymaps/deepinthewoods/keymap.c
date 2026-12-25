//Midi keyboard with automatic chord playing and guides for Stephen Mugglin's Chord Maps

#include QMK_KEYBOARD_H
#include "custom_actions.c"
#include "quantum.h"
#include "midi.h"
#include "qmk_midi.h"
#include "rgb_matrix.h"
#if __has_include("id75.h")
#    include "id75.h"
#endif
#include "markov_chord_maps.h"
#ifdef RAW_ENABLE
#    include "raw_hid.h"
#endif


#if defined(CONSOLE_ENABLE)
    #include "print.h"
#else
    #include "debug.h"
#endif


#define MIDI_CC_TOGGLE_1 20
#define MIDI_CC_TOGGLE_2 21
#define MIDI_CC_TOGGLE_3 22
#define MIDI_CC_TOGGLE_4 23
#define MIDI_CC_TOGGLE_5 24
#define MIDI_CC_TOGGLE_6 25
#define MIDI_CC_TOGGLE_7 26
#define MIDI_CC_TOGGLE_8 27
#define MIDI_CC_TOGGLE_9 28
#define MIDI_CC_TOGGLE_10 29
#define MIDI_CC_EXT_9TH  30
#define MIDI_CC_EXT_11TH 31
#define MIDI_CC_EXT_13TH 32
#define MIDI_CC_UJAM_1   80  // RISKY + PHR3 toggle (0/127, per-plugin Ableton mapping)
#define MIDI_CC_UJAM_2   81  // RISKY + PHR5 toggle (0/127, per-plugin Ableton mapping)
#define MIDI_CC_RANDOM_0_UP 111
#define MIDI_CC_RANDOM_1_UP 112
#define MIDI_CC_RANDOM_0_DOWN 113
#define MIDI_CC_RANDOM_1_DOWN 114


#define MIDI_CC_KEY 101

// Ableton Control Surface MIDI Protocol (MIDI Channel 16 = 0-indexed 15)
#define ABLETON_MIDI_CH         15
#define ABLETON_CC_GENERIC_ALL  13   // Host -> ID75: set/clear all 14 Generic Inst LEDs to val (0=all off)
#define ABLETON_CC_GENERIC_BASE 14   // Bidirectional: CC 14..27 = 14 Generic Inst buttons (row*3 + col-12, bottom-right is RISKY); out 127/0, in 0..127 LED color
#define ABLETON_CC_BRIGHTNESS   29   // App -> ID75: 0..127 global LED brightness (mapped to 32..255)
#define ABLETON_CC_GEN_SPEED    30   // App -> ID75: 0..127 generative tick ms (50..380ms)
#define ABLETON_CC_GEN_DENSITY  31   // App -> ID75: 1..6 max notes per tick
#define ABLETON_CC_GEN_CHAN     32   // App -> ID75: 0..15 output MIDI channel
#define ABLETON_CC_GEN_OCT      33   // App -> ID75: 1..6 base octave
#define ABLETON_CC_GEN_VARIANT  34   // App -> ID75: 0..3 rule/physics variant
#define ABLETON_CC_GEN_GRAVITY  35   // App -> ID75: 0..2 gravity strength
#define ABLETON_CC_GEN_GATE     36   // App -> ID75: 1..127 gate duration %
#define ABLETON_CC_GEN_PAUSE    37   // App -> ID75: 0=run, 1+=pause
#define ABLETON_CC_GEN_CLEAR    38   // App -> ID75: clear canvas + stop notes
#define ABLETON_CC_POLY_CTRL    39   // App -> ID75: (lane<<4)|len(1..15), or 127=toggle play
#define ABLETON_CC_MIXER_SEL    40   // Bidirectional: (param_0_3 << 4) | track_0_11
#define ABLETON_CC_MIXER_VAL    41   // Bidirectional: 0..127 value for target in CC 40
#define ABLETON_CC_MIXER_VU     42   // Ableton -> ID75: (track_0_11 << 3) | vu_0_5
#define ABLETON_CC_MACRO_BASE   44   // Bidirectional: CC 44..55 = 12 device macros (0..127)
#define ABLETON_CC_MACRO_ACT    56   // ID75 -> Ableton: 0=PrevDev,1=NextDev,2=ToggleOn,3=Lock
#define ABLETON_CC_FX_BASE      60   // ID75 -> Ableton: CC 60..74 = 15 punch-in FX columns (0..127)
#define ABLETON_CC_TRANSPORT    79   // Ableton -> ID75: bit0=is_playing, bit1=session_record
#define ABLETON_CC_CLIP_INDEX   80   // Bidirectional: 0..47 clip (row*12+col) | Ableton->ID75: 48..51 scene, 52..63 track
#define ABLETON_CC_CLIP_STATE   81   // Ableton -> ID75: 0=empty,1=stopped,2=playing,3=queued,4=rec,5=rec_queued,127=clear all
#define ABLETON_CC_CLIP_COLOR   82   // Ableton -> ID75: 0=default, 1..127=HSV hue for target in CC 80
#define ABLETON_CC_CLIP_SCENE   83   // ID75 -> Ableton: 0..3 fire scene row 0..3
#define ABLETON_CC_CLIP_TRK_ACT 84   // ID75 -> Ableton: act*12+col (0=STOP,1=MUTE,2=SOLO,3=ARM,4=SELECT)
#define ABLETON_CC_CLIP_NAV     85   // ID75 -> Ableton: 0=Up,1=Down,2=Left,3=Right,4=Play/Stop,5=Rec,6=StopAll
#define ABLETON_CC_CLIP_FLG_LO  86   // Ableton -> ID75: bits 0..6 for tracks 0..6 of next CC 87 flag mask
#define ABLETON_CC_CLIP_FLG_HI  87   // Ableton -> ID75: bits 0..4 = tracks 7..11, bits 5..6 = type (0=Mute,1=Solo,2=Arm,3=Playing)
#define ABLETON_CC_DRUM_BARS    88   // ID75->Ableton: 0=bar-, 127=bar+ | Ableton->ID75: active bar count (1..8)
#define ABLETON_CC_DRUM_CLIP    89   // ID75->Ableton: 0=clip-, 127=clip+ | Ableton->ID75: 0=none, 1..127=clip color hue
#define ABLETON_CC_DRUM_BANK    90   // Bidirectional: 0=Page 1 (pads 1-8), 1=Page 2 (pads 9-16)
#define ABLETON_CC_DRUM_RES     91   // Bidirectional: 0=1/16, 1=1/8, 2=1/32, 3=1/16T
#define ABLETON_CC_LAYER_0      92   // Bidirectional: ID75->Ableton 127=hold, 0=rel, 64=3x-tap reset | Ableton->ID75 LED 0=off, 1..126=hue, 127=on
#define ABLETON_CC_LAYER_1      93   // Bidirectional: Drum Layer 2 (top-right of 2x2)
#define ABLETON_CC_LAYER_2      94   // Bidirectional: Drum Layer 3 (bottom-left of 2x2)
#define ABLETON_CC_LAYER_3      95   // Bidirectional: Drum Layer 4 (bottom-right of 2x2)
#define ABLETON_CC_SAMPLE_SLOT  96   // Bidirectional: 0..24 sample key in 5x5 grid (127 = none)
#define ABLETON_CC_SAMPLE_COLOR 97   // Ableton -> ID75: 0 = default cyan-white, 1..127 = HSV hue for selected sample key
#define ABLETON_CC_DRUM_VOL     98   // Bidirectional: 0..6 selected drum pad volume [MUTE,-18,-12,-6,-3,0dB,+3dB]
#define ABLETON_CC_SCALE_LO     99   // Ableton -> ID75: 6-bit mask for scale intervals 0..5
#define ABLETON_CC_SCALE_HI     100  // Ableton -> ID75: 6-bit mask for scale intervals 6..11
#define ABLETON_CC_KEY_SIG      101  // Bidirectional: 0..11 (C..B); incoming does not echo
#define ABLETON_CC_MODE         102  // Ableton -> ID75: 0=Normal, 1=UJAM, 2=Drum Seq | ID75 -> Ableton: 0=resync req
#define ABLETON_CC_DRUM_PAD     103  // Bidirectional: 0..7 (selected drum pad)
#define ABLETON_CC_PLAYHEAD     104  // Ableton -> ID75: 0..31 (16th step), 127=stopped
#define ABLETON_CC_CLEAR_STEPS  105  // Ableton -> ID75: clear all 32 step LEDs
#define ABLETON_CC_PADS_LO      106  // Ableton -> ID75: bits 0..6 for pads 0..6 loaded
#define ABLETON_CC_PADS_HI      107  // Ableton -> ID75: bit 0 for pad 7 loaded
#define ABLETON_CC_STEP_ON      108  // Ableton -> ID75: step 0..31 ON | ID75 -> Ableton: toggle step
#define ABLETON_CC_STEP_OFF     109  // Ableton -> ID75: step 0..31 OFF
#define ABLETON_CC_STEPS_B0     110  // Ableton -> ID75: steps 0..6 bitmask
#define ABLETON_CC_STEPS_B1     111  // Ableton -> ID75: steps 7..13 bitmask
#define ABLETON_CC_STEPS_B2     112  // Ableton -> ID75: steps 14..20 bitmask
#define ABLETON_CC_STEPS_B3     113  // Ableton -> ID75: steps 21..27 bitmask
#define ABLETON_CC_STEPS_B4     114  // Ableton -> ID75: steps 28..31 bitmask
#define ABLETON_CC_STEP_SELECT  115  // Bidirectional: 0..31 target step, 127 = all active steps on selected pad
#define ABLETON_CC_STEP_TIMING  116  // Bidirectional: 1..127 (64 = on-grid; centers 10,28,46,64,82,100,118; offset = (val-64)/600 beats)
#define ABLETON_CC_STEP_VEL     117  // Bidirectional: 0..6 velocity level [25,45,70,100,110,120,127]
#define ABLETON_CC_STEP_PROB    118  // Bidirectional: 0..6 probability [15%,30%,50%,65%,80%,90%,100%]
#define ABLETON_CC_STEP_VEL_DEV 119  // Bidirectional: 0..6 Live 12 velocity_deviation [0,6,12,20,30,45,64]

// 12-bit pitch-class bitmasks for scale detection
#define MAJOR_SCALE_MASK            0x0AB5U  // {0, 2, 4, 5, 7, 9, 11}
#define NATURAL_MINOR_SCALE_MASK    0x05ADU  // {0, 2, 3, 5, 7, 8, 10}
#define HARMONIC_MINOR_SCALE_MASK   0x09ADU  // {0, 2, 3, 5, 7, 8, 11}
#define MELODIC_MINOR_SCALE_MASK    0x0AADU  // {0, 2, 3, 5, 7, 9, 11}
#define MAJOR_PENTATONIC_SCALE_MASK 0x0295U  // {0, 2, 4, 7, 9}
#define MINOR_BLUES_SCALE_MASK      0x04E9U  // {0, 3, 5, 6, 7, 10}

// Parent scale families cycled via RISKY + (KEY+ & KEY- together).
// Relative modes within each family are navigated via RISKY + KEY+ (MOD+) / KEY- (MOD-).
#define NUM_SCALE_FAMILIES 5
static const uint16_t SCALE_FAMILIES[NUM_SCALE_FAMILIES] = {
    MAJOR_SCALE_MASK,            // 0 (Red):    Diatonic (Major / Dorian / Phrygian / Lydian / Mixolydian / Minor / Locrian)
    HARMONIC_MINOR_SCALE_MASK,   // 1 (Orange): Harmonic Minor (+ relative modes e.g. Phrygian Dominant)
    MELODIC_MINOR_SCALE_MASK,    // 2 (Yellow): Melodic Minor (+ relative modes e.g. Lydian Dominant, Altered)
    MAJOR_PENTATONIC_SCALE_MASK, // 3 (Green):  Pentatonic (Major / Minor Pentatonic)
    MINOR_BLUES_SCALE_MASK,      // 4 (Cyan):   Blues (Minor / Major Blues)
};

static inline uint16_t rotate_scale_mask_right(uint16_t mask, uint8_t shift) {
    mask &= 0x0FFFU;
    shift %= 12;
    if (shift == 0) return mask;
    return (uint16_t)(((mask >> shift) | (mask << (12 - shift))) & 0x0FFFU);
}

static int8_t get_scale_family_index(uint16_t mask) {
    mask &= 0x0FFFU;
    for (uint8_t f = 0; f < NUM_SCALE_FAMILIES; f++) {
        uint16_t base = SCALE_FAMILIES[f];
        for (uint8_t s = 0; s < 12; s++) {
            if (rotate_scale_mask_right(base, s) == mask) {
                return (int8_t)f;
            }
        }
    }
    return -1;
}

#define DRUM_SEQ_STEPS          32
#define DRUM_SEQ_COLS           8
#define DRUM_SEQ_ROWS           4
#define DRUM_SEQ_NUM_PADS       8
#define DRUM_NUM_BANKS          2
#define DRUM_TOTAL_PADS         (DRUM_SEQ_NUM_PADS * DRUM_NUM_BANKS)
#define DRUM_NUM_RES            4
#define DRUM_PLAYHEAD_STOPPED   127
#define DRUM_SLIDER_START_COL   8
#define DRUM_SLIDER_COLS        7
#define DRUM_SAMPLE_START_COL   8    // 5x5 Drum Selection: cols 8..12 (left of far-right 2x5 special keys)
#define DRUM_SAMPLE_COLS        5
#define DRUM_SAMPLE_ROWS        5
#define DRUM_CTRL_START_COL     13   // 2x5 Special Keys: cols 13..14 (same far-right position as Normal mode!)
#define DRUM_SAMPLE_NONE        127
#define DRUM_NUM_LAYERS         4
#define DRUM_LAYER_CLEAR_VAL    64
#define DRUM_TIMING_CENTER_DEF  64
#define DRUM_VEL_DEF            3   // 100 (Ableton default)
#define DRUM_PROB_DEF           6   // 100%
#define DRUM_VEL_DEV_DEF        0   // +/-0
#define DRUM_VOL_DEF            5   // 0 dB unity gain
#define DRUM_STEP_SELECT_ALL    127
#define DRUM_HOLD_INSPECT_MS    300

#define CLIP_GRID_COLS          12
#define CLIP_GRID_ROWS          4
#define CLIP_GRID_COUNT         (CLIP_GRID_COLS * CLIP_GRID_ROWS)

// Multi-track MIDI playback feedback (USB MIDI Ch 2..13 -> tracks 0..11)
// Note-On velocity bit 6 (>=64) = All-Octave (pitch class), <64 = Exact Octave;
// lower 6 bits (1..63) = LED brightness (e.g. 63=root, 25=non-root chord tone).
#define FB_NUM_TRACKS           12
#define FB_MAX_NOTES_PER_TRACK  8
#define FB_CYCLE_MS             357UL  // 2.8 Hz (< 3 Hz WCAG photosensitive safety threshold)
#define FB_FADE_MS              120UL  // Smooth constant-brightness RGB crossfade window

#define NUM_MIDI_KEYS 65

// Uses QMK's global `midi_device` from qmk_midi.h (initialized by setup_midi())

typedef enum {
    MODE_NORMAL         = 0,
    MODE_UJAM           = 1,
    MODE_DRUM_SEQUENCER = 2,
    MODE_CLIP_LAUNCHER  = 3,
    MODE_MIXER          = 4,
    MODE_MACROS         = 5,
    MODE_MELODIC_SEQ    = 6,
    MODE_PUNCH_FX       = 7,
    MODE_ALT_PLAY       = 8,
    MODE_GUIDE_TONE     = 9,
    MODE_MODAL_MATRIX   = 10,
    MODE_STRUM_HARP     = 11,
    MODE_POLYMETRIC     = 12,
    MODE_BOUNCING_BALLS = 13,
    MODE_GAME_OF_LIFE   = 14,
    MODE_RIPPLE_POND    = 15,
    MODE_GRAVITY_ORBITS = 16,
    MODE_RAIN_PINBALL   = 17,
    MODE_SANDPILE       = 18,
    MODE_OMNICHORD      = 19,
    MODE_GENERIC_INST   = 20,
    MODE_COUNT          = 21,
} device_mode_t;

static inline bool is_generative_mode(device_mode_t m) {
    return (m >= MODE_BOUNCING_BALLS && m <= MODE_SANDPILE);
}

// 5x RISKY-tap Custom Mode Picker overlay state
static bool     mode_picker_active = false;
static bool     manual_mode_lock   = false;  // When true, Ableton track switches won't kick out of custom mode
static uint8_t  risky_tap_count    = 0;
static uint16_t risky_tap_timer    = 0;
static uint8_t  risky_saved_res    = 0;

static device_mode_t current_mode          = MODE_NORMAL;
static uint16_t      current_scale_mask    = MAJOR_SCALE_MASK;  // 12-bit mask of active scale intervals
static bool          startup_resync_sent   = false;
static uint16_t      startup_timer         = 0;
static uint32_t      drum_steps_mask       = 0;
static uint8_t       drum_selected_pad     = 0;  // 0..7 within current bank
static uint8_t       drum_pad_bank         = 0;  // 0=Page 1 (pads 1-8), 1=Page 2 (pads 9-16)
static uint8_t       drum_num_bars         = 2;  // 1, 2, 4, 8 (feedback from Ableton CC 88)
static uint8_t       drum_clip_color       = 0;  // 0=default, 1..127=HSV hue (feedback from Ableton CC 89)
static uint8_t       drum_step_res         = 0;  // 0=1/16, 1=1/8, 2=1/32, 3=1/16T (CC 91)
static uint8_t       drum_loaded_pads_mask = 0xFF;
static uint8_t       drum_playhead_step    = DRUM_PLAYHEAD_STOPPED;
static uint8_t       drum_step_timing_cc[DRUM_SEQ_STEPS];
static uint8_t       drum_step_vel[DRUM_SEQ_STEPS];
static uint8_t       drum_step_prob[DRUM_SEQ_STEPS];
static uint8_t       drum_step_vel_dev[DRUM_SEQ_STEPS];
static uint8_t       drum_pad_vol[DRUM_TOTAL_PADS];
static uint8_t       drum_pad_def_timing_cc[DRUM_TOTAL_PADS];
static uint8_t       drum_pad_def_vel[DRUM_TOTAL_PADS];
static uint8_t       drum_pad_def_prob[DRUM_TOTAL_PADS];
static uint8_t       drum_pad_def_vel_dev[DRUM_TOTAL_PADS];
static uint8_t       drum_pad_sample_slot[DRUM_TOTAL_PADS][DRUM_NUM_LAYERS];
static uint8_t       drum_pad_sample_color[DRUM_TOTAL_PADS][DRUM_NUM_LAYERS];
static uint8_t       drum_pad_layer_led[DRUM_TOTAL_PADS][DRUM_NUM_LAYERS];

static inline uint8_t drum_abs_pad(void) {
    uint8_t p = (drum_selected_pad < DRUM_SEQ_NUM_PADS) ? drum_selected_pad : 0;
    uint8_t b = (drum_pad_bank < DRUM_NUM_BANKS) ? drum_pad_bank : 0;
    return (uint8_t)((b * DRUM_SEQ_NUM_PADS) + p);
}
static int8_t        drum_held_layer       = -1;
static int8_t        drum_layer_tap_idx    = -1;
static uint8_t       drum_layer_tap_count  = 0;
static uint16_t      drum_layer_tap_timer  = 0;
static bool          drum_layer_sample_used = false;
static int8_t        drum_held_step        = -1;
static bool          drum_held_step_was_on = false;
static bool          drum_held_step_edited = false;
static uint16_t      drum_held_step_timer  = 0;
static int8_t        drum_held_pad         = -1;
static uint8_t       drum_rx_target_step   = DRUM_STEP_SELECT_ALL;

// Clip Launcher Mode state (12 tracks x 4 scenes + bottom stop/select row + 3x5 controls)
static uint8_t       clip_state[CLIP_GRID_COUNT]     = {0};  // 0=empty,1=stopped,2=playing,3=queued,4=rec,5=rec_queued
static uint8_t       clip_color[CLIP_GRID_COUNT]     = {0};  // 0=default, 1..127=HSV hue
static uint8_t       clip_scene_color[CLIP_GRID_ROWS] = {0};
static uint8_t       clip_track_color[CLIP_GRID_COLS] = {0};
static uint16_t      clip_muted_mask                 = 0;
static uint16_t      clip_solo_mask                  = 0;
static uint16_t      clip_arm_mask                   = 0;
static uint16_t      clip_playing_mask               = 0;
static uint8_t       clip_transport_flags            = 0;    // bit0=playing, bit1=session_record
static uint8_t       clip_rx_target                  = 0;    // 0..47 clip, 48..51 scene, 52..63 track
static uint8_t       clip_rx_flags_lo                = 0;
static int8_t        clip_held_mod                   = -1;   // -1=none(STOP), 1=MUTE, 2=SOLO, 3=ARM, 4=SELECT

// Generic Instrument Controller Mode (MODE_GENERIC_INST = 20):
// Left 12 cols = Normal fretboard; right 3x5 minus bottom-right RISKY = 14 CC buttons (CC 14..27)
// Hold RISKY + Row 0 Col 12 (NORM) latches Normal right-hand controls until next RISKY press (same as UJAM!)
#define GENERIC_CC_COUNT 14
static uint8_t  generic_cc_led[GENERIC_CC_COUNT] = {0};
static uint16_t generic_cc_held_mask             = 0;
static bool     generic_normal_override          = false;

static void stop_all_generic_ccs(void) {
    for (uint8_t i = 0; i < GENERIC_CC_COUNT; i++) {
        if (generic_cc_held_mask & (1U << i)) {
            midi_send_cc(&midi_device, ABLETON_MIDI_CH, (uint8_t)(ABLETON_CC_GENERIC_BASE + i), 0);
        }
    }
    generic_cc_held_mask = 0;
}

static RGB generic_led_rgb(uint8_t val) {
    RGB out = {0, 0, 0};
    if (val == 0) return out;
    if (val == 1) { out.r = 35; out.g = 35; out.b = 42; return out; }        // Dim white
    if (val == 2 || val == 127) { out.r = 255; out.g = 255; out.b = 255; return out; } // Bright white
    if (val <= 64) {
        // 3..64: Dim 360-degree HSV color wheel (~30% brightness)
        HSV hsv = { (uint8_t)(((uint16_t)(val - 3U) * 255U) / 61U), 255, 80 };
        return hsv_to_rgb(hsv);
    }
    // 65..126: Bright 360-degree HSV color wheel (100% brightness; dim_val + 62 = same hue bright)
    HSV hsv = { (uint8_t)(((uint16_t)(val - 65U) * 255U) / 61U), 255, 255 };
    return hsv_to_rgb(hsv);
}

typedef struct {
    uint8_t note;     // 0..127 (0xFF = empty slot)
    uint8_t bright;   // 1..63
    bool    all_oct;  // true = pitch-class across all strings, false = exact MIDI note
} fb_note_slot_t;

static fb_note_slot_t fb_notes[FB_NUM_TRACKS][FB_MAX_NOTES_PER_TRACK];

static void fb_clear_track(uint8_t track) {
    if (track >= FB_NUM_TRACKS) return;
    for (uint8_t i = 0; i < FB_MAX_NOTES_PER_TRACK; i++) {
        fb_notes[track][i].note   = 0xFF;
        fb_notes[track][i].bright = 0;
        fb_notes[track][i].all_oct = false;
    }
}

static void fb_clear_all(void) {
    for (uint8_t t = 0; t < FB_NUM_TRACKS; t++) {
        fb_clear_track(t);
    }
}

static void fb_note_on(uint8_t track, uint8_t note, uint8_t vel) {
    if (track >= FB_NUM_TRACKS) return;
    bool    all_oct = (vel >= 64);
    uint8_t bright  = vel & 0x3FU;
    if (bright == 0) bright = 63;

    // Update existing slot if note is already active on this track
    int8_t empty_idx = -1;
    for (uint8_t i = 0; i < FB_MAX_NOTES_PER_TRACK; i++) {
        if (fb_notes[track][i].note == note) {
            fb_notes[track][i].bright  = bright;
            fb_notes[track][i].all_oct = all_oct;
            return;
        }
        if (empty_idx < 0 && fb_notes[track][i].note == 0xFF) {
            empty_idx = (int8_t)i;
        }
    }
    uint8_t dst = (empty_idx >= 0) ? (uint8_t)empty_idx : (FB_MAX_NOTES_PER_TRACK - 1);
    fb_notes[track][dst].note    = note;
    fb_notes[track][dst].bright  = bright;
    fb_notes[track][dst].all_oct = all_oct;
}

static void fb_note_off(uint8_t track, uint8_t note) {
    if (track >= FB_NUM_TRACKS) return;
    for (uint8_t i = 0; i < FB_MAX_NOTES_PER_TRACK; i++) {
        if (fb_notes[track][i].note == note) {
            fb_notes[track][i].note   = 0xFF;
            fb_notes[track][i].bright = 0;
            fb_notes[track][i].all_oct = false;
        }
    }
}

static RGB fb_track_rgb(uint8_t track) {
    uint8_t th = (track < CLIP_GRID_COLS) ? clip_track_color[track] : 0;
    if (th > 0) {
        HSV hsv = { (uint8_t)(((uint16_t)(th - 1) * 255U) / 126U), 255, 255 };
        return hsv_to_rgb(hsv);
    }
    // Distinct warm/vivid fallback hues if Ableton hasn't sent CC 80/82 for this track yet
    static const uint8_t FALLBACK_HUES[FB_NUM_TRACKS] = {
        0, 22, 42, 85, 210, 235, 14, 175, 64, 195, 110, 248
    };
    HSV hsv = { FALLBACK_HUES[track % FB_NUM_TRACKS], 255, 255 };
    return hsv_to_rgb(hsv);
}

static inline uint8_t drum_timing_bucket(uint8_t cc_val) {
    if (cc_val <= 1) return 0;
    uint8_t b = (uint8_t)((cc_val - 1) / 18);
    return (b > 6) ? 6 : b;
}

static inline uint8_t drum_timing_bucket_center(uint8_t bucket) {
    if (bucket > 6) bucket = 6;
    return (uint8_t)(10 + bucket * 18);
}

// Pick a random timing CC within [center-9, center+9] (between previous and next key midpoints)
static uint8_t drum_timing_random_in_bucket(uint8_t bucket, uint8_t prev_val) {
    uint8_t center = drum_timing_bucket_center(bucket);
    uint8_t lo     = (center > 9) ? (uint8_t)(center - 9) : 1;
    uint8_t hi     = (center + 9 <= 127) ? (uint8_t)(center + 9) : 127;
    uint8_t span   = (uint8_t)(hi - lo + 1);
    uint8_t val    = (uint8_t)(lo + (rand() % span));
    if (val == prev_val && span > 1) {
        val = (val < hi) ? (uint8_t)(val + 1) : lo;
    }
    return val;
}

static void drum_reset_step_params(void) {
    for (uint8_t s = 0; s < DRUM_SEQ_STEPS; s++) {
        drum_step_timing_cc[s] = DRUM_TIMING_CENTER_DEF;
        drum_step_vel[s]       = DRUM_VEL_DEF;
        drum_step_prob[s]      = DRUM_PROB_DEF;
        drum_step_vel_dev[s]   = DRUM_VEL_DEV_DEF;
    }
}

static void drum_init_layer_state(void) {
    for (uint8_t p = 0; p < DRUM_TOTAL_PADS; p++) {
        drum_pad_vol[p]           = DRUM_VOL_DEF;
        drum_pad_def_timing_cc[p] = DRUM_TIMING_CENTER_DEF;
        drum_pad_def_vel[p]       = DRUM_VEL_DEF;
        drum_pad_def_prob[p]      = DRUM_PROB_DEF;
        drum_pad_def_vel_dev[p]   = DRUM_VEL_DEV_DEF;
        for (uint8_t l = 0; l < DRUM_NUM_LAYERS; l++) {
            drum_pad_sample_slot[p][l]  = DRUM_SAMPLE_NONE;
            drum_pad_sample_color[p][l] = 0;
            drum_pad_layer_led[p][l]    = (l == 0) ? 127 : 0;  // Main layer (0) lit by default
        }
    }
}

static void drum_send_step_param(uint8_t step_target, uint8_t cc, uint8_t val) {
    midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_STEP_SELECT, step_target);
    midi_send_cc(&midi_device, ABLETON_MIDI_CH, cc, val);
}
static bool          ujam_common_bank      = false;  // false = Style Phrases (48..59), true = Common Phrases (36..47)
static bool          ujam_normal_override  = false;  // RISKY + PHR1 temporarily shows Normal right-hand controls until next RISKY press
static bool          ujam_cc_toggles[2]    = {false, false};  // [0]=CC 80 (PHR3), [1]=CC 81 (PHR5)
static uint8_t       ujam_held_notes[MATRIX_ROWS][3] = {{0}};
static bool          key_up_mod_held       = false;
static bool          key_down_mod_held     = false;
static bool          key_mod_combo_fired   = false;
static uint8_t       scale_combo_streak    = 0;
static uint16_t      scale_combo_timer     = 0;

// Fixed UJAM Style Phrases MIDI note table (Ableton C3=60 -> C2..B2 = 48..59)
// Physically right-side-up on desk (y=4 is TOP, y=0 is BOTTOM; x=2 left, x=1 mid, x=0 far-right):
//   vis_row 0 (y=4 TOP):    PHR1(48) | PHR2(50) | ADD1(49)
//   vis_row 1 (y=3):        PHR3(52) | PHR4(53) | ADD2(51)
//   vis_row 2 (y=2):        PHR5(55) | PHR6(57) | ADD3(54)
//   vis_row 3 (y=1):        RND1(0)  | RND0(0)  | ADD4(56)
//   vis_row 4 (y=0 BOTTOM): STOP(59) | END(58)  | RISKY(0)
static const uint8_t UJAM_STYLE_NOTES[MATRIX_ROWS][3] = {
    { 0, 58, 59},  // y=0 (BOTTOM): x=0 RISKY(0), x=1 END(58),  x=2 STOP(59)
    {56,  0,  0},  // y=1:          x=0 ADD4(56), x=1 RND0(0),  x=2 RND1(0)
    {54, 57, 55},  // y=2:          x=0 ADD3(54), x=1 PHR6(57), x=2 PHR5(55)
    {51, 53, 52},  // y=3:          x=0 ADD2(51), x=1 PHR4(53), x=2 PHR3(52)
    {49, 50, 48},  // y=4 (TOP):    x=0 ADD1(49), x=1 PHR2(50), x=2 PHR1(48)
};

static void stop_all_ujam_keys(void) {
    for (uint8_t r = 0; r < MATRIX_ROWS; r++) {
        for (uint8_t c = 0; c < 3; c++) {
            if (ujam_held_notes[r][c] != 0) {
                midi_send_noteoff(&midi_device, 0, ujam_held_notes[r][c], 0);
                ujam_held_notes[r][c] = 0;
            }
        }
    }
}

typedef enum {
    CHORD_MAP_NONE   = 0,  // Exotic/pentatonic scales: scale LEDs only, single notes
    CHORD_MAP_MAJOR  = 1,  // System 0 Mugglin Major
    CHORD_MAP_MINOR  = 2,  // System 0 Mugglin Minor (Natural & Harmonic Minor)
    CHORD_MAP_MARKOV = 3,  // 2nd-order Markov Genre Engine (Pop/Rock/Jazz/Classical/All + System 0 modal fallback)
} chord_map_kind_t;

// System / Genre selection state (0=Mugglin, 1=Pop, 2=Rock, 3=Jazz, 4=Classical, 5=All Chords)
uint8_t current_system = 0;

// 6 Genre / System Slots (selected via RISKY + SUS2/SUS4):
//   0 (Red)    = Stephen Mugglin (Major & Minor; auto Pop Markov fallback for other church modes)
//   1 (Orange) = Pop / Modern (2nd-order Markov)
//   2 (Yellow) = Rock (2nd-order Markov)
//   3 (Green)  = Jazz (2nd-order Markov)
//   4 (Cyan)   = Classical (2nd-order Markov)
//   5 (Blue)   = All Diatonic Chords (any of the 7 modes)
static inline chord_map_kind_t get_active_chord_map(void) {
    int8_t mmode = markov_mode_from_scale_mask(current_scale_mask);
    if (mmode < 0) {
        return CHORD_MAP_NONE;
    }
    if (current_system == 0) {
        if (mmode == 0) return CHORD_MAP_MAJOR;
        if (mmode == 1 || mmode == 2) return CHORD_MAP_MINOR;
        return CHORD_MAP_MARKOV;  // Auto modal Markov fallback (Mixolydian/Dorian/Lydian/Phrygian)
    }
    return CHORD_MAP_MARKOV;
}

static inline uint8_t get_active_markov_genre(void) {
    if (current_system >= 1 && current_system <= 4) {
        return current_system - 1;  // 1=POP(0), 2=ROCK(1), 3=JAZZ(2), 4=CLASSICAL(3)
    }
    return MGENRE_POP;
}

static inline bool is_harmonic_minor_active(void) {
    return (current_scale_mask & 0x0FFFU) == HARMONIC_MINOR_SCALE_MASK;
}

static uint16_t midi_rx_count = 0;
static uint8_t  midi_last_b0  = 0;
static uint8_t  midi_last_b1  = 0;
static uint8_t  midi_last_b2  = 0;

void stop_all_held_chords(void);

// Global LED brightness scalar (32..255, adjusted via Mode Picker BRI-/BRI+ or Ch 16 CC 29)
static uint8_t led_brightness = 255;

static inline void id75_set_led_scaled(uint8_t idx, uint8_t r, uint8_t g, uint8_t b) {
    if (idx == NO_LED) return;
    if (led_brightness == 255) {
        rgb_matrix_set_color(idx, r, g, b);
    } else {
        rgb_matrix_set_color(idx,
            (uint8_t)(((uint16_t)r * led_brightness) / 255U),
            (uint8_t)(((uint16_t)g * led_brightness) / 255U),
            (uint8_t)(((uint16_t)b * led_brightness) / 255U));
    }
}
#define rgb_matrix_set_color(idx, r, g, b) id75_set_led_scaled((idx), (r), (g), (b))

// Physical layout is rotated 180 degrees relative to QMK matrix coordinates:
//   visual top-left (high G, fret 0)     = matrix (x=14, y=4)
//   visual bottom-left (low B, fret 0)   = matrix (x=14, y=0)
//   visual right-hand controls           = matrix (x=0..2)
static inline uint8_t vis_to_mat_x(uint8_t vis_col) { return (MATRIX_COLS - 1) - vis_col; }
static inline uint8_t vis_to_mat_y(uint8_t vis_row) { return (MATRIX_ROWS - 1) - vis_row; }
static inline uint8_t mat_to_vis_col(uint8_t mat_x) { return (MATRIX_COLS - 1) - mat_x; }
static inline uint8_t mat_to_vis_row(uint8_t mat_y) { return (MATRIX_ROWS - 1) - mat_y; }

static void set_vis_led_rgb(uint8_t vis_col, uint8_t vis_row, uint8_t r, uint8_t g, uint8_t b) {
    uint8_t led_index = g_led_config.matrix_co[vis_to_mat_y(vis_row)][vis_to_mat_x(vis_col)];
    if (led_index != NO_LED) {
        rgb_matrix_set_color(led_index, r, g, b);
    }
}

bool toggle_states[10] = {false, false, false, false, false, false, false, true, true, true};
bool ext_toggle_states[3] = {false, false, false};  // [0]=9th, [1]=11th, [2]=13th (toggled via RISKY + 3rd/5th/7th)

uint8_t relativeNotes[MATRIX_ROWS][MATRIX_COLS]  = {0};

uint8_t key_signature = 0;

bool enabledSus4 = false, enabledSus2 = false, enabledGreen = false;

const uint8_t major_scale[] = {0, 2, 4, 5, 7, 9, 11};

uint8_t prev_chord_index = 0;
uint8_t last_chord_index = 1;
bool risky_mode = false;

int8_t octave = 3;

// Active chord index & probability weight (0..255) per matrix key
uint8_t chord_grid[MATRIX_ROWS][MATRIX_COLS]      = {0};
uint8_t chord_prob_grid[MATRIX_ROWS][MATRIX_COLS] = {0};

bool risky_chord_played = false;

bool initted = false;

bool sus2_active = false;
bool sus4_active = false;

// Feature toggle: Allow playing any diatonic chord even if not in current progression system
bool ENABLE_FREE_DIATONIC_CHORDS = true;


int8_t extra_octaves = 0;

// UJAM layer state variable
bool LOWER_OCTAVE_MODE = false;

bool chord_button_held = false;
bool sus2_button_held = false;
bool sus4_button_held = false;
uint16_t current_chord_keycode = 0;

enum custom_keycodes {
    MIDI_CC_UP = SAFE_RANGE,
    MIDI_CC_DOWN,
	TOGGLE_1,
    TOGGLE_2,
    TOGGLE_3,
	TOGGLE_4,
	TOGGLE_5,
    TOGGLE_6,
    TOGGLE_7,
    TOGGLE_8,
    TOGGLE_9,
    TOGGLE_10,
	SUS2_ENABLE,
	SUS4_ENABLE,
	RISKY_CHORDS_ENABLE,
    KEY_CENTER_UP,
    KEY_CENTER_DOWN,
    OCTAVE_UP,
    OCTAVE_DOWN,
    RANDOM_CC_0,
    RANDOM_CC_1
	
};

const uint8_t IIIm7b5 = 8,
		sIdim7 = 9,
		VI = 10,
		sIVm7b5 = 11,
		VII = 12,
		sIIdim7 = 13,
		Vm = 14,
		I = 15,
		//16
		Im6 = 17,
		vo2 = 18,
		II = 19,
		bVI = 20,
		bVII = 21,
		VIm7b5ob3 = 22,
		sVdim7 = 23,
		III = 24,
		VIIm7b5 = 25,
		//sIdim7 = 26,
		//VI = 99,
		Idimob3 = 27,
		bVI7 = 28,
		bVII9 = 29,
		//sIVm7b5 = 30,
		Io5 = 31,
		IVm7 = 32,
		bII7 = 33,
        It6 = 34,
        Fr6 = 35,
        Ger6 = 36;

const int8_t chord_tones[][5] = {
    {0, -1, -1, -1, -1},  // 0 (blank)
    {0, 4, 7, 11, -1},     // 1 (I7)
    {0, 4, 7, 11, -1},     // 2 (II7)
    {0, 4, 7, 11, -1},     // 3 (III7)
    {0, 4, 7, 11, -1},     // 4 (IV7)
    {0, 4, 7, 11, -1},     // 5 (V7)
    {0, 4, 7, 11, -1},     // 6 (VI7)
    {0, 4, 7, 10, -1},     // 7 (VII7) - Note: typically a diminished 7th
    {0, 3, 6, 10, -1},     // 8 (IIIm7b5)
    {0, 3, 6, 9, -1},      // 9 (#Idim7)
    {0, 4, 7, -1, -1},     // 10 (VI)
    {0, 3, 6, 10, -1},     // 11 (#IVm7b5)
    {0, 4, 7, -1, -1},     // 12 (VII)
    {0, 3, 6, 9, -1},      // 13 (#IIdim7)
    {0, 3, 7, -1, -1},     // 14 (Vm)
    {0, 4, 7, -1, -1},     // 15 (I)
    {-1, -1, -1, -1, -1},  // 16 (blank)
    {0, 4, 7, 9, -1},      // 17 (Im6)
    {0, 2, 7, -1, -1},     // 18 (vo2)
    {0, 4, 7, -1, -1},     // 19 (II)
    {0, 4, 7, -1, -1},     // 20 (bVI)
    {0, 4, 7, -1, -1},     // 21 (bVII)
    {0, 3, 6, 10, -1},     // 22 (VIm7b5ob3)
    {0, 3, 6, 9, -1},      // 23 (#Vdim7)
    {0, 4, 7, -1, -1},     // 24 (III)
    {0, 3, 6, 10, -1},     // 25 (VIIm7b5)
    {-1, -1, -1, -1, -1},  // 26 (blank)
    {0, 3, 6, -1, -1},     // 27 (Idimob3)
    {0, 4, 7, 10, -1},     // 28 (bVI7)
    {0, 4, 7, 10, 14},     // 29 (bVII9)
    {-1, -1, -1, -1, -1},  // 30 (blank)
    {0, 7, -1, -1, -1},    // 31 (Io5)
    {0, 3, 7, 10, -1},     // 32 (IVm7)
    {0, 4, 7, 10, -1},     // 33 (bII7)
    {0, 4, 6, -1, -1},      // 34 (It+6) - built on b6: root, major third, augmented fourth
    {0, 2, 4, 6, -1},       // 35 (Fr+6) - built on b6: root, major second, major third, augmented fourth
    {0, 3, 4, 6, -1},    // 36 (Ger+6) - built on b6: root, minor third, major third, augmented fourth
};

const int8_t chord_tones_sus2[][5] = {
    {0, -1, -1, -1, -1},  // 0 (blank)
    {0, 2, 7, 11, -1},    // 1 (Isus2) - root, major second, fifth, seventh
    {0, 2, 7, 11, -1},    // 2 (IIsus2)
    {0, 2, 7, 11, -1},    // 3 (IIIsus2) - changed from minor second to major second
    {0, 2, 7, 11, -1},    // 4 (IVsus2)
    {0, 2, 7, 11, -1},    // 5 (Vsus2)
    {0, 2, 7, 11, -1},    // 6 (VIsus2)
    {0, 2, 7, 10, -1},    // 7 (VIIsus2) - keeps diminished seventh
    {0, 2, 6, 10, -1},    // 8 (IIIm7b5sus2)
    {0, 2, 6, 9, -1},     // 9 (#Idim7sus2)
    {0, 2, 7, -1, -1},    // 10 (VIsus2)
    {0, 2, 6, 10, -1},    // 11 (#IVm7b5sus2)
    {0, 2, 7, -1, -1},    // 12 (VIIsus2)
    {0, 2, 6, 9, -1},     // 13 (#IIdim7sus2)
    {0, 2, 7, -1, -1},    // 14 (Vmsus2)
    {0, 2, 7, -1, -1},    // 15 (Isus2)
    {-1, -1, -1, -1, -1}, // 16 (blank)
    {0, 2, 7, 9, -1},     // 17 (Im6sus2)
    {0, 2, 7, -1, -1},    // 18 (vo2sus2)
    {0, 2, 7, -1, -1},    // 19 (IIsus2)
    {0, 2, 7, -1, -1},    // 20 (bVIsus2)
    {0, 2, 7, -1, -1},    // 21 (bVIIsus2)
    {0, 2, 6, 10, -1},    // 22 (VIm7b5ob3sus2)
    {0, 2, 6, 9, -1},     // 23 (#Vdim7sus2)
    {0, 2, 7, -1, -1},    // 24 (IIIsus2)
    {0, 2, 6, 10, -1},    // 25 (VIIm7b5sus2)
    {-1, -1, -1, -1, -1}, // 26 (blank)
    {0, 2, 6, -1, -1},    // 27 (Idimob3sus2)
    {0, 2, 7, 10, -1},    // 28 (bVI7sus2)
    {0, 2, 7, 10, 14},    // 29 (bVII9sus2)
    {-1, -1, -1, -1, -1}, // 30 (blank)
    {0, 2, 7, -1, -1},    // 31 (Io5sus2)
    {0, 2, 7, 10, -1},    // 32 (IVm7sus2)
    {0, 2, 7, 10, -1},    // 33 (bII7sus2)
    {0, 4, 6, -1, -1},    // 34 (It+6)
    {0, 2, 4, 6, -1},     // 35 (Fr+6)
    {0, 3, 4, 6, -1},     // 36 (Ger+6)
};

const int8_t chord_tones_sus4[][5] = {
    {0, -1, -1, -1, -1},  // 0 (blank)
    {0, 5, 7, 11, -1},    // 1 (Isus4) - root, perfect fourth, fifth, seventh
    {0, 5, 7, 11, -1},    // 2 (IIsus4)
    {0, 5, 7, 11, -1},    // 3 (IIIsus4)
    {0, 5, 7, 11, -1},    // 4 (IVsus4)
    {0, 5, 7, 11, -1},    // 5 (Vsus4)
    {0, 5, 7, 11, -1},    // 6 (VIsus4)
    {0, 5, 7, 10, -1},    // 7 (VIIsus4) - keeps diminished seventh
    {0, 5, 6, 10, -1},    // 8 (IIIm7b5sus4)
    {0, 5, 6, 9, -1},     // 9 (#Idim7sus4)
    {0, 5, 7, -1, -1},    // 10 (VIsus4)
    {0, 5, 6, 10, -1},    // 11 (#IVm7b5sus4)
    {0, 5, 7, -1, -1},    // 12 (VIIsus4)
    {0, 5, 6, 9, -1},     // 13 (#IIdim7sus4)
    {0, 5, 7, -1, -1},    // 14 (Vmsus4)
    {0, 5, 7, -1, -1},    // 15 (Isus4)
    {-1, -1, -1, -1, -1}, // 16 (blank)
    {0, 5, 7, 9, -1},     // 17 (Im6sus4)
    {0, 5, 7, -1, -1},    // 18 (vo2sus4)
    {0, 5, 7, -1, -1},    // 19 (IIsus4)
    {0, 5, 7, -1, -1},    // 20 (bVIsus4)
    {0, 5, 7, -1, -1},    // 21 (bVIIsus4)
    {0, 5, 6, 10, -1},    // 22 (VIm7b5ob3sus4)
    {0, 5, 6, 9, -1},     // 23 (#Vdim7sus4)
    {0, 5, 7, -1, -1},    // 24 (IIIsus4)
    {0, 5, 6, 10, -1},    // 25 (VIIm7b5sus4)
    {-1, -1, -1, -1, -1}, // 26 (blank)
    {0, 5, 6, -1, -1},    // 27 (Idimob3sus4)
    {0, 5, 7, 10, -1},    // 28 (bVI7sus4)
    {0, 5, 7, 10, 14},    // 29 (bVII9sus4)
    {-1, -1, -1, -1, -1}, // 30 (blank)
    {0, 5, 7, -1, -1},    // 31 (Io5sus4)
    {0, 5, 7, 10, -1},    // 32 (IVm7sus4)
    {0, 5, 7, 10, -1},    // 33 (bII7sus4)
    {0, 4, 6, -1, -1},    // 34 (It+6)
    {0, 2, 4, 6, -1},     // 35 (Fr+6)
    {0, 3, 4, 6, -1},     // 36 (Ger+6)
};

const int8_t chord_root_offsets[] = {
    -1,  // 0 (blank)
    0,   // 1 (I)
    2,   // 2 (II)
    4,   // 3 (III)
    5,   // 4 (IV)
    7,   // 5 (V)
    9,   // 6 (VI)
    11,  // 7 (VII)
    4,   // 8 (IIIm7b5)
    1,   // 9 (#Idim7)
    9,   // 10 (VI)
    6,   // 11 (#IVm7b5)
    11,  // 12 (VII)
    3,   // 13 (#IIdim7)
    7,   // 14 (Vm)
    0,   // 15 (I)
    -1,  // 16 (blank)
    0,   // 17 (Im6)
    7,   // 18 (vo2)
    2,   // 19 (II)
    8,   // 20 (bVI)
    10,  // 21 (bVII)
    9,   // 22 (VIm7b5ob3)
    8,   // 23 (#Vdim7)
    4,   // 24 (III)
    11,  // 25 (VIIm7b5)
    -1,  // 26 (blank)
    0,   // 27 (Idimob3)
    8,   // 28 (bVI7)
    10,  // 29 (bVII9)
    -1,  // 30 (blank)
    0,   // 31 (Io5)
    5,   // 32 (IVm7)
    1,   // 33 (bII7)
    8,   // 34 (It+6) - built on b6
    8,   // 35 (Fr+6) - built on b6
    8,   // 36 (Ger+6) - built on b6
};

const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
        [0] = LAYOUT_ortho_5x15(RISKY_CHORDS_ENABLE, TOGGLE_10, MI_B2, MI_As2, MI_A2, MI_Gs2, MI_G2, MI_Fs2, MI_F2, MI_E2, MI_Ds2, MI_D2, MI_Cs2, MI_C2, MI_B1,
								SUS2_ENABLE, TOGGLE_9, MI_E3, MI_Ds3, MI_D3, MI_Cs3, MI_C3, MI_B2, MI_As2, MI_A2, MI_Gs2, MI_G2, MI_Fs2, MI_F2, MI_E2,
								SUS4_ENABLE, TOGGLE_8, MI_A3, MI_Gs3, MI_G3, MI_Fs3, MI_F3, MI_E3, MI_Ds3, MI_D3, MI_Cs3, MI_C3, MI_B2, MI_As2, MI_A2,
								OCTAVE_DOWN, KEY_CENTER_DOWN, MI_D4, MI_Cs4, MI_C4, MI_B3, MI_As3, MI_A3, MI_Gs3, MI_G3, MI_Fs3, MI_F3, MI_E3, MI_Ds3, MI_D3,
								OCTAVE_UP, KEY_CENTER_UP, MI_G4, MI_Fs4, MI_F4, MI_E4, MI_Ds4, MI_D4, MI_Cs4, MI_C4, MI_B3, MI_As3, MI_A3, MI_Gs3, MI_G3),
								
        [1] = LAYOUT_ortho_5x15(RISKY_CHORDS_ENABLE, MI_As1, MI_B2, MI_As2, MI_A2, MI_Gs2, MI_G2, MI_Fs2, MI_F2, MI_E2, MI_Ds2, MI_D2, MI_Cs2, MI_C2, MI_B1,
								MI_A2, RANDOM_CC_0, RANDOM_CC_1, MI_Ds3, MI_D3, MI_Cs3, MI_C3, MI_B2, MI_As2, MI_A2, MI_Gs2, MI_G2, MI_Fs2, MI_F2, MI_E2,
								MI_Fs1, MI_G1, MI_Gs1, MI_Gs3, MI_G3, MI_Fs3, MI_F3, MI_E3, MI_Ds3, MI_D3, MI_Cs3, MI_C3, MI_B2, MI_As2, MI_A2,
								MI_Ds1, MI_E1, MI_F1, MI_Cs4, MI_C4, MI_B3, MI_As3, MI_A3, MI_Gs3, MI_G3, MI_Fs3, MI_F3, MI_E3, MI_Ds3, MI_D3,
								MI_C1, MI_Cs1, MI_D1, MI_Fs4, MI_F4, MI_E4, MI_Ds4, MI_D4, MI_Cs4, MI_C4, MI_B3, MI_As3, MI_A3, MI_Gs3, MI_G3)
};

// Stephen Mugglin Major Progression Map (System 0): [safe_or_risky][chord_index][next_chord_slots]
const uint8_t mugglinMajorNextChords[2][37][8] = {
    { // Safe chords [0]
        {}, // 0
        {2,3,4,5,6}, // 1
        {1, 3,5, 32, 33, 31}, // 2
        {1,4,6}, // 3
        {2,5,1, 31}, // 4
        {1, 3, 6}, // 5
        {2, 4, 1}, // 6
        {}, // 7
        {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {},
        {2, 3, 4, 5, 6}, // 31 (Io5)
        {1}, // 32 (IVm7)
        {1}  // 33 (bII7)
    },
    { // Risky chords [1]
        {}, {}, {}, {}, {}, {}, {}, {},
        {10, 4}, // 8 (IIIm7b5)
        {2}, // 9 (#Idim7)
        {2}, // 10 (VI)
        {12, 31, 5}, // 11 (#IVm7b5)
        {3}, // 12 (VII)
        {3}, // 13 (#IIdim7)
        {15}, // 14 (Vm)
        {4}, // 15 (I)
        {}, // 16
        {19, 18}, // 17 (Im6)
        {19}, // 18 (vo2)
        {5}, // 19 (II)
        {21}, // 20 (bVI)
        {1}, // 21 (bVII)
        {19}, // 22 (VIm7b5ob3)
        {6}, // 23 (#Vdim7)
        {6}, // 24 (III)
        {24}, // 25 (VIIm7b5)
        {}, // 26
        {2}, // 27 (Idimob3)
        {31}, // 28 (bVI7)
        {31}, // 29 (bVII9)
        {}, // 30
        {2, 3, 4, 5, 6}, // 31 (Io5)
        {1}, // 32 (IVm7)
        {1}  // 33 (bII7)
    }
};




#if defined(ENCODER_ENABLE) && defined(ENCODER_MAP_ENABLE)
const uint16_t PROGMEM encoder_map[][NUM_ENCODERS][NUM_DIRECTIONS] = {

};
#endif // defined(ENCODER_ENABLE) && defined(ENCODER_MAP_ENABLE)


// Define colors as 3-element arrays
// Option A+: Light white-pink scale grid + cool chord hints so full vivid color wheel pops for Ableton playback
#define IN_SCALE          {90,  42,  58}   // Soft light white-pink (always clearly visible on all scale notes)
#define NOT_IN_SCALE      {0,    0,   0}
#define CURRENTLY_PLAYED  {90,  42,  58}
#define FEEDBACK_PLAYED   {255, 255, 255}
#define CHORD_GREEN       {110, 245, 195}  // Risky chord hints: pale mint / ice-teal
#define CHORD_BLUE        {45,  165, 255}  // Safe chord hints: crisp ice-blue
#define KEY_CENTER        {210, 225, 255}  // Key center (non-chord): crisp cool white
#define TOGGLE_ON         {100, 100, 100}
#define TOGGLE_OFF        {0,    0,   0}
#define KEY_CENTER_VALID  {255, 255, 255}  // Key center (valid next chord): pure bright white
#define OCTAVE_COLOR_0 {255, 0, 0}    // Bright Red
#define OCTAVE_COLOR_1 {255, 100, 0}    // Bright orange
#define OCTAVE_COLOR_2 {255, 255, 0}  // Bright Yellow
#define OCTAVE_COLOR_3 {0, 255, 0}    // Bright Green
#define OCTAVE_COLOR_4 {0, 255, 255}  // Bright Cyan
#define OCTAVE_COLOR_5 {0, 0, 255}    // Bright Blue

#define SYSTEM_COLOR_0 {255, 0, 0}    // Bright Red (same as OCTAVE_COLOR_0)
#define SYSTEM_COLOR_1 {255, 100, 0}  // Orange (same as OCTAVE_COLOR_1)  
#define SYSTEM_COLOR_2 {255, 255, 0}  // Yellow (same as OCTAVE_COLOR_2)
#define SYSTEM_COLOR_3 {0, 255, 0}    // Green (same as OCTAVE_COLOR_3)
#define SYSTEM_COLOR_4 {0, 255, 255}  // Cyan (same as OCTAVE_COLOR_4)
#define SYSTEM_COLOR_5 {0, 0, 255}    // Blue (same as OCTAVE_COLOR_5)

// Enum for color indices
enum led_colors {
    COLOR_IN_SCALE,
    COLOR_NOT_IN_SCALE,
    COLOR_CURRENTLY_PLAYED,
    COLOR_FEEDBACK_PLAYED,
    COLOR_CHORD_RISKY,
	COLOR_CHORD_SAFE,
	COLOR_KEY_CENTER,
    COLOR_TOGGLE_ON,
    COLOR_TOGGLE_OFF,
    COLOR_KEY_CENTER_VALID,
    COLOR_OCTAVE_COLOR_0,
    COLOR_OCTAVE_COLOR_1,
    COLOR_OCTAVE_COLOR_2,
    COLOR_OCTAVE_COLOR_3,
    COLOR_OCTAVE_COLOR_4,
    COLOR_OCTAVE_COLOR_5,
    COLOR_SYSTEM_COLOR_0,
    COLOR_SYSTEM_COLOR_1,
    COLOR_SYSTEM_COLOR_2,
    COLOR_SYSTEM_COLOR_3,
    COLOR_SYSTEM_COLOR_4,
    COLOR_SYSTEM_COLOR_5,
    // Add more colors as needed
    NUM_LED_COLORS // This will automatically be the count of colors
};

// Create an array of color arrays
const uint8_t PROGMEM LED_COLORS[][3] = {
    IN_SCALE   ,
 	NOT_IN_SCALE ,
 	CURRENTLY_PLAYED ,
 	FEEDBACK_PLAYED ,
 	CHORD_GREEN ,
 	CHORD_BLUE ,
	KEY_CENTER ,
    TOGGLE_ON ,
    TOGGLE_OFF ,
    KEY_CENTER_VALID ,
    OCTAVE_COLOR_0 ,
    OCTAVE_COLOR_1 ,
    OCTAVE_COLOR_2 ,
    OCTAVE_COLOR_3 ,
    OCTAVE_COLOR_4 ,
    OCTAVE_COLOR_5 ,
    SYSTEM_COLOR_0 ,
    SYSTEM_COLOR_1 ,
    SYSTEM_COLOR_2 ,
    SYSTEM_COLOR_3 ,
    SYSTEM_COLOR_4 ,
    SYSTEM_COLOR_5 ,
   
};


bool is_in_scale(uint8_t adjusted_note) {
    if (adjusted_note >= 12) {
        return false;
    }
    return (current_scale_mask & (1U << adjusted_note)) != 0;
}

// Stephen Mugglin's "A Progression Map for Minor Keys" (GenericMapMinor.pdf)
// Safe/blue chords: 1..9 | Risky/green secondary & chromatic chords: 11..19
#define MINOR_CHORD_COUNT 20
#define MINOR_SAFE_MAX    9

const int8_t minor_chord_tones[MINOR_CHORD_COUNT][5] = {
    {0, -1, -1, -1, -1},  // 0  (blank / single note)
    {0, 3, 7, 10, -1},    // 1  (i / im7)
    {0, 3, 6, 10, -1},    // 2  (ii° / iiø7)
    {0, 4, 7, 11, -1},    // 3  (bIII / bIIIM7; becomes bIII+ {0,4,8,11} in Harmonic Minor)
    {0, 3, 7, 10, -1},    // 4  (iv / ivm7)
    {0, 4, 7, 10, -1},    // 5  (V / V7)
    {0, 4, 7, 11, -1},    // 6  (bVI / bVIM7)
    {0, 3, 6, 9, -1},     // 7  (vii° / vii°7)
    {0, 4, 7, 10, -1},    // 8  (bVII / bVII7 - Aeolian)
    {0, 4, 7, -1, -1},    // 9  (bII - Neapolitan bII/4)
    {-1, -1, -1, -1, -1}, // 10 (reserved)
    {0, 4, 7, 10, -1},    // 11 (I7 = V7/iv)
    {0, 4, 7, 10, -1},    // 12 (II7 = V7/V)
    {0, 4, 7, 10, -1},    // 13 (bIII7 = V7/bVI)
    {0, 3, 6, 9, -1},     // 14 (iii°7 = vii°7/iv)
    {0, 3, 6, 9, -1},     // 15 (#iv°7 = vii°7/V)
    {0, 3, 6, 10, -1},    // 16 (Vm7b5 / V°7 -> I7 or bVI)
    {0, 4, 7, 10, -1},    // 17 (bVI7 = Aug6 -> im/5, V)
    {0, 3, 6, 10, -1},    // 18 (vim7b5 = iiø7/V -> II7)
    {0, 3, 6, 10, -1},    // 19 (bviim7b5 = iiø7/bVI -> bIII7)
};

const int8_t minor_chord_tones_sus2[MINOR_CHORD_COUNT][5] = {
    {0, -1, -1, -1, -1},  // 0
    {0, 2, 7, 10, -1},    // 1  (isus2)
    {0, 2, 6, 10, -1},    // 2  (ii°sus2)
    {0, 2, 7, 11, -1},    // 3  (bIIIsus2)
    {0, 2, 7, 10, -1},    // 4  (ivsus2)
    {0, 2, 7, 10, -1},    // 5  (Vsus2)
    {0, 2, 7, 11, -1},    // 6  (bVIsus2)
    {0, 2, 6, 9, -1},     // 7  (vii°sus2)
    {0, 2, 7, 10, -1},    // 8  (bVIIsus2)
    {0, 2, 7, -1, -1},    // 9  (bIIsus2)
    {-1, -1, -1, -1, -1}, // 10
    {0, 2, 7, 10, -1},    // 11
    {0, 2, 7, 10, -1},    // 12
    {0, 2, 7, 10, -1},    // 13
    {0, 2, 6, 9, -1},     // 14
    {0, 2, 6, 9, -1},     // 15
    {0, 2, 6, 10, -1},    // 16
    {0, 2, 7, 10, -1},    // 17
    {0, 2, 6, 10, -1},    // 18
    {0, 2, 6, 10, -1},    // 19
};

const int8_t minor_chord_tones_sus4[MINOR_CHORD_COUNT][5] = {
    {0, -1, -1, -1, -1},  // 0
    {0, 5, 7, 10, -1},    // 1  (isus4)
    {0, 5, 6, 10, -1},    // 2  (ii°sus4)
    {0, 5, 7, 11, -1},    // 3  (bIIIsus4)
    {0, 5, 7, 10, -1},    // 4  (ivsus4)
    {0, 5, 7, 10, -1},    // 5  (Vsus4)
    {0, 5, 7, 11, -1},    // 6  (bVIsus4)
    {0, 5, 6, 9, -1},     // 7  (vii°sus4)
    {0, 5, 7, 10, -1},    // 8  (bVIIsus4)
    {0, 5, 7, -1, -1},    // 9  (bIIsus4)
    {-1, -1, -1, -1, -1}, // 10
    {0, 5, 7, 10, -1},    // 11
    {0, 5, 7, 10, -1},    // 12
    {0, 5, 7, 10, -1},    // 13
    {0, 5, 6, 9, -1},     // 14
    {0, 5, 6, 9, -1},     // 15
    {0, 5, 6, 10, -1},    // 16
    {0, 5, 7, 10, -1},    // 17
    {0, 5, 6, 10, -1},    // 18
    {0, 5, 6, 10, -1},    // 19
};

const int8_t minor_chord_root_offsets[MINOR_CHORD_COUNT] = {
    -1,  // 0  (blank)
    0,   // 1  (i)
    2,   // 2  (ii°)
    3,   // 3  (bIII / bIII+)
    5,   // 4  (iv)
    7,   // 5  (V)
    8,   // 6  (bVI)
    11,  // 7  (vii°)
    10,  // 8  (bVII)
    1,   // 9  (bII)
    -1,  // 10 (reserved)
    0,   // 11 (I7 = V7/iv)
    2,   // 12 (II7 = V7/V)
    3,   // 13 (bIII7 = V7/bVI)
    4,   // 14 (iii°7 = vii°7/iv)
    6,   // 15 (#iv°7 = vii°7/V)
    7,   // 16 (Vm7b5)
    8,   // 17 (bVI7 = Aug6)
    9,   // 18 (vim7b5 = iiø7/V)
    10,  // 19 (bviim7b5 = iiø7/bVI)
};

// [safe_or_risky][chord_index][next_chord_slots]
const uint8_t minorNextChords[2][MINOR_CHORD_COUNT][8] = {
    { // Safe (blue boxes) [0]
        {},                        // 0
        {2, 3, 4, 5, 6, 7, 8, 0},  // 1  (i -> any blue area + bVII)
        {5, 3, 4, 1, 0, 0, 0, 0},  // 2  (ii° -> V, bIII/bIII+, iv, i)
        {4, 6, 1, 9, 0, 0, 0, 0},  // 3  (bIII/bIII+ -> iv, bVI, i, bII)
        {5, 2, 7, 1, 0, 0, 0, 0},  // 4  (iv -> V, ii°, vii°, i)
        {1, 6, 3, 0, 0, 0, 0, 0},  // 5  (V -> i, bVI, bIII)
        {4, 2, 7, 8, 9, 0, 0, 0},  // 6  (bVI -> iv, ii°, vii°, bVII, bII)
        {1, 5, 3, 0, 0, 0, 0, 0},  // 7  (vii° -> i, V, bIII)
        {1, 6, 3, 0, 0, 0, 0, 0},  // 8  (bVII -> i, bVI, bIII)
        {5, 2, 7, 1, 0, 0, 0, 0},  // 9  (bII -> V, ii°, vii°, i)
        {}, {}, {}, {}, {}, {}, {}, {}, {}, {}
    },
    { // Risky (green circles/octagons) [1]
        {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {},
        {4, 9, 0, 0, 0, 0, 0, 0},  // 11 (I7 -> iv, bII)
        {5, 0, 0, 0, 0, 0, 0, 0},  // 12 (II7 -> V)
        {6, 4, 0, 0, 0, 0, 0, 0},  // 13 (bIII7 -> bVI, iv)
        {4, 9, 0, 0, 0, 0, 0, 0},  // 14 (iii°7 -> iv, bII)
        {5, 1, 0, 0, 0, 0, 0, 0},  // 15 (#iv°7 -> V, i)
        {11, 6, 0, 0, 0, 0, 0, 0}, // 16 (Vm7b5 -> I7, bVI)
        {5, 1, 0, 0, 0, 0, 0, 0},  // 17 (bVI7 Aug6 -> V, i)
        {12, 0, 0, 0, 0, 0, 0, 0}, // 18 (vim7b5 -> II7)
        {13, 0, 0, 0, 0, 0, 0, 0}, // 19 (bviim7b5 -> bIII7)
    }
};

// Map diatonic scale degrees to basic chord indices (I-VII = 1-7)
uint8_t get_diatonic_chord_index(uint8_t adjusted_note) {
    for (uint8_t i = 0; i < 7; i++) {
        if (adjusted_note == major_scale[i]) {
            return i + 1;  // Return chord indices 1-7 for scale degrees I-VII
        }
    }
    return 0;  // Not a diatonic root
}

// Map minor scale degrees to basic minor chord indices (1..8)
uint8_t get_diatonic_minor_chord_index(uint8_t adjusted_note) {
    switch (adjusted_note) {
        case 0:  return 1;  // i
        case 2:  return 2;  // ii°
        case 3:  return 3;  // bIII / bIII+
        case 5:  return 4;  // iv
        case 7:  return 5;  // V
        case 8:  return 6;  // bVI
        case 10: return 8;  // bVII
        case 11: return 7;  // vii°
        default: return 0;
    }
}

// Map scale degree to Markov diatonic chord state (1..7) for active genre & mode
uint8_t get_diatonic_markov_chord_index(uint8_t genre, uint8_t mode, uint8_t adjusted_note) {
    for (uint8_t st = 1; st <= 7; st++) {
        if (MARKOV_CHORDS[genre][mode][st].root == (int8_t)adjusted_note) {
            return st;
        }
    }
    return 0;
}

void set_xy_led(uint8_t x, uint8_t y, uint8_t color_index) {
    uint8_t led_index = g_led_config.matrix_co[y][x];
    
    if (led_index != NO_LED) {
        rgb_matrix_set_color(led_index, 
                             pgm_read_byte(&LED_COLORS[color_index][0]),
                             pgm_read_byte(&LED_COLORS[color_index][1]),
                             pgm_read_byte(&LED_COLORS[color_index][2]));
    }
}

// Probability-shaded chord LED using a perceptual quadratic brightness curve:
// prob = 255 -> 100% brightness, prob = 70 -> ~18% brightness (clearly readable yet distinct)
static void set_xy_chord_led(uint8_t x, uint8_t y, uint8_t color_index, uint8_t prob) {
    uint8_t led_index = g_led_config.matrix_co[y][x];
    if (led_index == NO_LED) {
        return;
    }
    uint8_t r = pgm_read_byte(&LED_COLORS[color_index][0]);
    uint8_t g = pgm_read_byte(&LED_COLORS[color_index][1]);
    uint8_t b = pgm_read_byte(&LED_COLORS[color_index][2]);
    if (prob > 0 && prob < 255) {
        uint16_t norm  = (prob > 70) ? (uint16_t)(prob - 70) : 0;  // 0..185
        uint16_t scale = 75 + (uint16_t)((norm * norm * 180UL) / (185UL * 185UL));
        r = (uint8_t)(((uint16_t)r * scale) / 255);
        g = (uint8_t)(((uint16_t)g * scale) / 255);
        b = (uint8_t)(((uint16_t)b * scale) / 255);
    }
    rgb_matrix_set_color(led_index, r, g, b);
}

void update_next_chords(void) {
    if (current_mode == MODE_DRUM_SEQUENCER) {
        return;
    }

    bool show_all_risky = (!risky_chord_played && risky_mode);

    // Clear the chord and probability grids
    memset(chord_grid, 0, sizeof(chord_grid));
    memset(chord_prob_grid, 0, sizeof(chord_prob_grid));

    chord_map_kind_t map_kind = get_active_chord_map();
    if (map_kind == CHORD_MAP_NONE) {
        return;
    }

    // --- 2nd-Order Markov Genre Engine (Pop/Rock/Jazz/Classical/All + System 0 modal fallback) ---
    if (map_kind == CHORD_MAP_MARKOV) {
        int8_t  mmode = markov_mode_from_scale_mask(current_scale_mask);
        uint8_t genre = get_active_markov_genre();
        if (mmode < 0) return;

        if (last_chord_index == 0 || last_chord_index >= MARKOV_NUM_STATES) {
            last_chord_index = 1;
            prev_chord_index = 0;
        }

        // Lookup next chords once (2nd-order with 1st-order fallback)
        const markov_trans_t* next_list = markov_lookup_next(genre, (uint8_t)mmode, prev_chord_index, last_chord_index);
        const markov_trans_t* risky_list = (last_chord_index >= 1 && last_chord_index <= 7)
                                           ? MARKOV_RISKY_FROM_SAFE[genre][mmode][last_chord_index]
                                           : NULL;

        for (int y = 0; y < MATRIX_ROWS; y++) {
            for (int x = 2; x < MATRIX_COLS; x++) {
                uint8_t adjusted_note = relativeNotes[y][x];

                // Keep current chord playable at its root (and visually anchored)
                int8_t cur_root = MARKOV_CHORDS[genre][mmode][last_chord_index].root;
                if (cur_root != -1 && adjusted_note == (uint8_t)cur_root) {
                    chord_grid[y][x]      = last_chord_index;
                    chord_prob_grid[y][x] = (current_system == 5) ? 255 : 110;
                    continue;
                }

                if (show_all_risky) {
                    // First highlight risky chords empirically observed after current chord (shaded by prob)
                    bool matched = false;
                    if (risky_list != NULL) {
                        for (int i = 0; i < MARKOV_MAX_TRANS; i++) {
                            uint8_t st = markov_trans_state(risky_list[i]);
                            if (st == 0) break;
                            if (MARKOV_CHORDS[genre][mmode][st].root == (int8_t)adjusted_note) {
                                chord_grid[y][x]      = st;
                                chord_prob_grid[y][x] = markov_trans_prob(risky_list[i]);
                                matched               = true;
                                break;
                            }
                        }
                    }
                    // Also make all other risky chords in this genre's palette reachable at low glow
                    if (!matched) {
                        for (uint8_t st = 8; st < MARKOV_NUM_STATES; st++) {
                            if (MARKOV_CHORDS[genre][mmode][st].root == (int8_t)adjusted_note) {
                                chord_grid[y][x]      = st;
                                chord_prob_grid[y][x] = 70;
                                break;
                            }
                        }
                    }
                } else if (current_system == 5) {
                    // System 5 ("All Diatonic Chords") at full brightness
                    uint8_t st = get_diatonic_markov_chord_index(genre, (uint8_t)mmode, adjusted_note);
                    if (st != 0) {
                        chord_grid[y][x]      = st;
                        chord_prob_grid[y][x] = 255;
                    }
                } else if (next_list != NULL) {
                    for (int i = 0; i < MARKOV_MAX_TRANS; i++) {
                        uint8_t st = markov_trans_state(next_list[i]);
                        if (st == 0) break;
                        if (MARKOV_CHORDS[genre][mmode][st].root == (int8_t)adjusted_note) {
                            chord_grid[y][x]      = st;
                            chord_prob_grid[y][x] = markov_trans_prob(next_list[i]);
                            break;
                        }
                    }
                }
            }
        }
        return;
    }

    // --- System 0: Stephen Mugglin Minor Progression Map ---
    if (map_kind == CHORD_MAP_MINOR) {
        if (last_chord_index >= MINOR_CHORD_COUNT) {
            last_chord_index = 1;
        }
        const uint8_t (*minor_next)[8] = risky_chord_played ? minorNextChords[1] : minorNextChords[0];

        for (int y = 0; y < MATRIX_ROWS; y++) {
            for (int x = 2; x < MATRIX_COLS; x++) {
                uint8_t adjusted_note = relativeNotes[y][x];

                if (last_chord_index > 0) {
                    int8_t cur_root = minor_chord_root_offsets[last_chord_index];
                    if (cur_root != -1 && adjusted_note == cur_root) {
                        chord_grid[y][x]      = last_chord_index;
                        chord_prob_grid[y][x] = 255;
                        continue;
                    }
                }

                if (show_all_risky) {
                    for (uint8_t ci = 11; ci < MINOR_CHORD_COUNT; ci++) {
                        int8_t root_offset = minor_chord_root_offsets[ci];
                        if (root_offset != -1 && adjusted_note == root_offset) {
                            chord_grid[y][x]      = ci;
                            chord_prob_grid[y][x] = 255;
                            break;
                        }
                    }
                } else {
                    for (int i = 0; i < 8; i++) {
                        uint8_t next_ci = minor_next[last_chord_index][i];
                        if (next_ci == 0) break;
                        int8_t root_offset = minor_chord_root_offsets[next_ci];
                        if (root_offset != -1 && adjusted_note == root_offset) {
                            chord_grid[y][x]      = next_ci;
                            chord_prob_grid[y][x] = 255;
                            break;
                        }
                    }
                }
            }
        }
        return;
    }

    // --- System 0: Stephen Mugglin Major Progression Map ---
    const uint8_t (*next_chords)[8] = risky_chord_played ? mugglinMajorNextChords[1] : mugglinMajorNextChords[0];

    for (int y = 0; y < MATRIX_ROWS; y++) {
        for (int x = 2; x < MATRIX_COLS; x++) {
            uint8_t adjusted_note = relativeNotes[y][x];

            if (last_chord_index > 0 && last_chord_index < sizeof(chord_root_offsets)) {
                int8_t current_root_offset = chord_root_offsets[last_chord_index];
                if (current_root_offset != -1 && adjusted_note == current_root_offset) {
                    chord_grid[y][x]      = last_chord_index;
                    chord_prob_grid[y][x] = 255;
                    continue;
                }
            }

            if (show_all_risky) {
                for (uint8_t chord_index = 8; chord_index < sizeof(chord_root_offsets); chord_index++) {
                    int8_t root_offset = chord_root_offsets[chord_index];
                    if (root_offset != -1 && adjusted_note == root_offset) {
                        chord_grid[y][x]      = chord_index;
                        chord_prob_grid[y][x] = 255;
                        break;
                    }
                }
            } else {
                for (int i = 0; i < 8; i++) {
                    uint8_t next_chord_index = next_chords[last_chord_index][i];
                    if (next_chord_index == 0) break;

                    int8_t root_offset = chord_root_offsets[next_chord_index];
                    if (root_offset != -1 && adjusted_note == root_offset) {
                        chord_grid[y][x]      = next_chord_index;
                        chord_prob_grid[y][x] = 255;
                        break;
                    }
                }
            }
        }
    }
}

static void update_drum_sequencer_leds(void) {
    rgb_matrix_set_color_all(0, 0, 0);

    // Top-left 8x4 step sequencer grid (vis_row 0..3, vis_col 0..7 -> step 0..31)
    for (uint8_t r = 0; r < DRUM_SEQ_ROWS; r++) {
        for (uint8_t c = 0; c < DRUM_SEQ_COLS; c++) {
            uint8_t step        = (r * DRUM_SEQ_COLS) + c;
            bool    has_hit     = (drum_steps_mask & (1UL << step)) != 0;
            bool    is_playhead = (drum_playhead_step < DRUM_SEQ_STEPS) && (drum_playhead_step == step);
            bool    is_held     = (drum_held_step >= 0 && (uint8_t)drum_held_step == step);

            if (is_held) {
                set_vis_led_rgb(c, r, 255, 255, 140);  // Bright yellow-white: step being P-locked
            } else if (is_playhead && has_hit) {
                set_vis_led_rgb(c, r, 255, 255, 255);  // Bright white: playhead on active hit
            } else if (is_playhead) {
                set_vis_led_rgb(c, r, 0, 255, 0);      // Bright green: moving playhead
            } else if (has_hit) {
                // Scale orange brightness subtly with step velocity level (0..6)
                static const uint8_t VEL_BR[7] = {75, 105, 140, 180, 208, 232, 255};
                uint8_t v  = (drum_step_vel[step] <= 6) ? drum_step_vel[step] : DRUM_VEL_DEF;
                uint8_t br = VEL_BR[v];
                set_vis_led_rgb(c, r, br, (uint8_t)((br * 105U) / 255U), 0);
            } else if ((step % 4) == 0) {
                set_vis_led_rgb(c, r, 12, 12, 24);     // Subtle dim marker on quarter-note beats
            }
        }
    }

    // Bottom row leftmost 8 keys (vis_row 4, vis_col 0..7): drum pad selectors 0..7 (current bank)
    for (uint8_t pad = 0; pad < DRUM_SEQ_NUM_PADS; pad++) {
        if (drum_held_pad >= 0 && (uint8_t)drum_held_pad == pad) {
            set_vis_led_rgb(pad, DRUM_SEQ_ROWS, 255, 255, 255);  // White while holding pad to bulk-edit
        } else if (pad == drum_selected_pad) {
            if (drum_pad_bank == 0) set_vis_led_rgb(pad, DRUM_SEQ_ROWS, 0, 255, 255);    // Page 1: bright cyan
            else                    set_vis_led_rgb(pad, DRUM_SEQ_ROWS, 220, 40, 255);   // Page 2: bright magenta
        } else if (drum_loaded_pads_mask & (1U << pad)) {
            if (drum_pad_bank == 0) set_vis_led_rgb(pad, DRUM_SEQ_ROWS, 0, 35, 120);     // Page 1 loaded: dim blue
            else                    set_vis_led_rgb(pad, DRUM_SEQ_ROWS, 70, 12, 95);     // Page 2 loaded: dim purple
        }
    }

    // Right side (vis_col 8..14):
    //   - While holding a step (0..31) or drum pad (0..7): show full 7x5 P-lock & Volume sliders
    //   - While idle (nothing held):
    //       * Top 2x2 (cols 8..9, rows 0..1): Drum Layers 0..3
    //       * Bottom 2x3 (cols 8..9, rows 2..4): BAR-/+, CLIP-/+, BANK, RES
    //       * Rightmost 5x5 (cols 10..14): Sample Selector (outlined in 25% white)
    uint8_t cur_pad = drum_abs_pad();
    bool    editing = (drum_held_step >= 0 || drum_held_pad >= 0);

    if (!editing) {
        // Top 2x2 of far-right cols 13..14 (vis_row 0..1): 4 Drum Layer keys (0=Main, 1..3=Layers)
        for (uint8_t l = 0; l < DRUM_NUM_LAYERS; l++) {
            uint8_t lr  = l / 2;
            uint8_t lc  = DRUM_CTRL_START_COL + (l % 2);
            uint8_t led = drum_pad_layer_led[cur_pad][l];
            if (drum_held_layer >= 0 && (uint8_t)drum_held_layer == l) {
                set_vis_led_rgb(lc, lr, 255, 255, 255);  // Bright white while holding layer key
            } else if (led == 127) {
                if (l == 0) set_vis_led_rgb(lc, lr, 0, 200, 255);   // Main layer ON: cyan
                else        set_vis_led_rgb(lc, lr, 255, 160, 0);   // Override layer ON: amber
            } else if (led > 0) {
                HSV hsv = { (uint8_t)(((uint16_t)(led - 1) * 255U) / 125U), 255, 255 };
                RGB rgb = hsv_to_rgb(hsv);
                set_vis_led_rgb(lc, lr, rgb.r, rgb.g, rgb.b);
            }
        }

        // Row 2, cols 13..14: BAR- / BAR+ (color reflects active bar count: 1=Red, 2=Green, 4=Cyan, 8=Blue, other=Yellow)
        uint8_t br = 220, bg = 200, bb = 0;  // Yellow fallback
        if (drum_num_bars <= 1)      { br = 255; bg = 30;  bb = 0;   }  // 1 bar: Red
        else if (drum_num_bars == 2) { br = 0;   bg = 220; bb = 40;  }  // 2 bars: Green
        else if (drum_num_bars == 4) { br = 0;   bg = 210; bb = 255; }  // 4 bars: Cyan
        else if (drum_num_bars >= 8) { br = 40;  bg = 80;  bb = 255; }  // 8+ bars: Blue
        set_vis_led_rgb(DRUM_CTRL_START_COL + 0, 2, br, bg, bb);
        set_vis_led_rgb(DRUM_CTRL_START_COL + 1, 2, br, bg, bb);

        // Row 3, cols 13..14: CLIP- / CLIP+ (color reflects active Ableton clip color hue via CC 89)
        if (drum_clip_color == 0) {
            set_vis_led_rgb(DRUM_CTRL_START_COL + 0, 3, 90, 90, 90);
            set_vis_led_rgb(DRUM_CTRL_START_COL + 1, 3, 90, 90, 90);
        } else {
            HSV chsv = { (uint8_t)(((uint16_t)(drum_clip_color - 1) * 255U) / 126U), 255, 255 };
            RGB crgb = hsv_to_rgb(chsv);
            set_vis_led_rgb(DRUM_CTRL_START_COL + 0, 3, crgb.r, crgb.g, crgb.b);
            set_vis_led_rgb(DRUM_CTRL_START_COL + 1, 3, crgb.r, crgb.g, crgb.b);
        }

        // Row 4, col 13: BANK (Page 1 pads 1-8 = Cyan, Page 2 pads 9-16 = Magenta)
        if (drum_pad_bank == 0) {
            set_vis_led_rgb(DRUM_CTRL_START_COL + 0, 4, 0, 180, 255);
        } else {
            set_vis_led_rgb(DRUM_CTRL_START_COL + 0, 4, 220, 40, 255);
        }

        // Row 4, col 14: RES (0=1/16 Green, 1=1/8 Cyan, 2=1/32 Orange, 3=1/16T Yellow)
        static const uint8_t RES_COLORS[DRUM_NUM_RES][3] = {
            {  0, 230,  50},  // 0: 1/16 (Green)
            {  0, 210, 255},  // 1: 1/8  (Cyan)
            {255, 110,   0},  // 2: 1/32 (Orange)
            {255, 220,   0},  // 3: 1/16T (Yellow)
        };
        uint8_t r_idx = (drum_step_res < DRUM_NUM_RES) ? drum_step_res : 0;
        set_vis_led_rgb(DRUM_CTRL_START_COL + 1, 4, RES_COLORS[r_idx][0], RES_COLORS[r_idx][1], RES_COLORS[r_idx][2]);

        // Rightmost 5x5 (cols 10..14): Sample Selector for active layer (held layer or Main layer 0)
        uint8_t active_layer = (drum_held_layer >= 0) ? (uint8_t)drum_held_layer : 0;
        uint8_t active_slot  = drum_pad_sample_slot[cur_pad][active_layer];
        uint8_t active_color = drum_pad_sample_color[cur_pad][active_layer];

        for (uint8_t sr = 0; sr < DRUM_SAMPLE_ROWS; sr++) {
            for (uint8_t sc = 0; sc < DRUM_SAMPLE_COLS; sc++) {
                uint8_t col  = DRUM_SAMPLE_START_COL + sc;
                uint8_t slot = (sr * DRUM_SAMPLE_COLS) + sc;
                bool    is_border = (sr == 0 || sr == (DRUM_SAMPLE_ROWS - 1) ||
                                     sc == 0 || sc == (DRUM_SAMPLE_COLS - 1));

                if (active_slot < (DRUM_SAMPLE_ROWS * DRUM_SAMPLE_COLS) && slot == active_slot) {
                    if (active_color == 0) {
                        set_vis_led_rgb(col, sr, 100, 220, 255);  // Default bright cyan-white
                    } else {
                        HSV hsv = { (uint8_t)(((uint16_t)(active_color - 1) * 255U) / 126U), 255, 255 };
                        RGB rgb = hsv_to_rgb(hsv);
                        set_vis_led_rgb(col, sr, rgb.r, rgb.g, rgb.b);
                    }
                } else if (is_border) {
                    set_vis_led_rgb(col, sr, 64, 64, 64);  // 25% brightness white outline
                }
            }
        }
        return;
    }

    // Held step or held drum pad: display full-brightness 7x5 P-lock & Volume sliders
    uint8_t t_cc   = (drum_held_step >= 0) ? drum_step_timing_cc[(uint8_t)drum_held_step] : drum_pad_def_timing_cc[cur_pad];
    uint8_t v_lv   = (drum_held_step >= 0) ? drum_step_vel[(uint8_t)drum_held_step]       : drum_pad_def_vel[cur_pad];
    uint8_t p_lv   = (drum_held_step >= 0) ? drum_step_prob[(uint8_t)drum_held_step]      : drum_pad_def_prob[cur_pad];
    uint8_t vd_lv  = (drum_held_step >= 0) ? drum_step_vel_dev[(uint8_t)drum_held_step]   : drum_pad_def_vel_dev[cur_pad];
    uint8_t vol_lv = drum_pad_vol[cur_pad];

    uint8_t t_bucket  = drum_timing_bucket(t_cc);
    bool    t_is_rand = (t_cc != drum_timing_bucket_center(t_bucket));

    // Row 0: Micro-timing bipolar bar
    for (uint8_t i = 0; i < DRUM_SLIDER_COLS; i++) {
        uint8_t col = DRUM_SLIDER_START_COL + i;
        if (i == t_bucket) {
            if (t_is_rand) {
                if (i < 3)      set_vis_led_rgb(col, 0, 120, 255, 220);
                else if (i > 3) set_vis_led_rgb(col, 0, 255, 180, 70);
                else            set_vis_led_rgb(col, 0, 220, 160, 255);
            } else {
                if (i < 3)      set_vis_led_rgb(col, 0, 0, 200, 255);    // Early: cyan
                else if (i > 3) set_vis_led_rgb(col, 0, 255, 90, 0);     // Late: orange
                else            set_vis_led_rgb(col, 0, 220, 255, 220);  // Grid: white
            }
        } else if (i == 3) {
            set_vis_led_rgb(col, 0, 22, 34, 22);  // Subtle center-grid anchor
        } else if ((t_bucket < 3 && i > t_bucket && i < 3) || (t_bucket > 3 && i > 3 && i < t_bucket)) {
            if (t_bucket < 3) set_vis_led_rgb(col, 0, 0, 45, 65);
            else              set_vis_led_rgb(col, 0, 65, 24, 0);
        }
    }

    // Row 1: Velocity 7-LED meter (blue -> green -> yellow -> red)
    static const uint8_t VEL_COLORS[7][3] = {
        { 30,  80, 255},
        {  0, 160, 220},
        {  0, 220, 120},
        { 40, 255,  40},
        {200, 240,   0},
        {255, 130,   0},
        {255,  25,   0},
    };
    for (uint8_t i = 0; i < DRUM_SLIDER_COLS; i++) {
        uint8_t col = DRUM_SLIDER_START_COL + i;
        if (i <= v_lv) {
            uint8_t scale = (i == v_lv) ? 1 : 3;
            set_vis_led_rgb(col, 1, VEL_COLORS[i][0] / scale, VEL_COLORS[i][1] / scale, VEL_COLORS[i][2] / scale);
        }
    }

    // Row 2: Probability 7-LED meter (purple -> magenta)
    for (uint8_t i = 0; i < DRUM_SLIDER_COLS; i++) {
        uint8_t col = DRUM_SLIDER_START_COL + i;
        if (i <= p_lv) {
            uint8_t scale = (i == p_lv) ? 1 : 3;
            set_vis_led_rgb(col, 2, (160 + i * 15) / scale, (20 + i * 12) / scale, 255 / scale);
        }
    }

    // Row 3: Velocity Humanization / Deviation 7-LED meter
    for (uint8_t i = 0; i < DRUM_SLIDER_COLS; i++) {
        uint8_t col = DRUM_SLIDER_START_COL + i;
        if (i == 0 && vd_lv == 0) {
            set_vis_led_rgb(col, 3, 30, 50, 50);
        } else if (i <= vd_lv) {
            uint8_t scale = (i == vd_lv) ? 1 : 3;
            set_vis_led_rgb(col, 3, (i * 38) / scale, (220 - i * 12) / scale, (180 - i * 25) / scale);
        }
    }

    // Row 4: Selected Drum Pad Volume (0=MUTE, 1=-18, 2=-12, 3=-6, 4=-3, 5=0dB, 6=+3dB)
    static const uint8_t VOL_COLORS[7][3] = {
        {200,   0,   0},  // 0: MUTE (red)
        {  0, 120,  60},  // 1: -18 dB
        {  0, 175,  60},  // 2: -12 dB
        { 20, 220,  40},  // 3: -6 dB
        {120, 240,  20},  // 4: -3 dB
        { 40, 255, 110},  // 5: 0 dB unity (bright green)
        {255,  80,   0},  // 6: +3 dB boost (orange-red)
    };
    for (uint8_t i = 0; i < DRUM_SLIDER_COLS; i++) {
        uint8_t col = DRUM_SLIDER_START_COL + i;
        if (vol_lv == 0) {
            if (i == 0) set_vis_led_rgb(col, 4, VOL_COLORS[0][0], 0, 0);
        } else if (i >= 1 && i <= vol_lv) {
            uint8_t scale = (i == vol_lv) ? 1 : 3;
            set_vis_led_rgb(col, 4, VOL_COLORS[i][0] / scale, VOL_COLORS[i][1] / scale, VOL_COLORS[i][2] / scale);
        }
    }
}

static void update_clip_launcher_leds(void) {
    rgb_matrix_set_color_all(0, 0, 0);

    uint16_t now       = timer_read();
    bool     blink_on  = ((now / 200U) & 1U) == 0;  // 2.5 Hz (< 3 Hz WCAG seizure-safe)
    uint8_t  pulse_idx = (uint8_t)((now / 28U) & 0x1FU);
    uint8_t  pulse_mag = (pulse_idx < 16U) ? pulse_idx : (uint8_t)(31U - pulse_idx);  // 0..15 triangle

    // 12x4 Clip Grid (vis_row 0..3, vis_col 0..11)
    for (uint8_t r = 0; r < CLIP_GRID_ROWS; r++) {
        for (uint8_t c = 0; c < CLIP_GRID_COLS; c++) {
            uint8_t idx   = (r * CLIP_GRID_COLS) + c;
            uint8_t st    = clip_state[idx];
            uint8_t col_h = clip_color[idx];

            RGB rgb = {120, 200, 255};
            if (col_h > 0) {
                HSV hsv = { (uint8_t)(((uint16_t)(col_h - 1) * 255U) / 126U), 255, 255 };
                rgb = hsv_to_rgb(hsv);
            }

            if (st == 0) {
                // Empty slot: subtle red glow if track is armed
                if (clip_arm_mask & (1U << c)) {
                    set_vis_led_rgb(c, r, 18, 0, 0);
                }
            } else if (st == 1) {
                // Stopped clip: dim clip color (~30%)
                set_vis_led_rgb(c, r, rgb.r / 3, rgb.g / 3, rgb.b / 3);
            } else if (st == 2) {
                // Playing clip: bright pulsing clip color (65%..100%)
                uint16_t scale = 165U + ((uint16_t)pulse_mag * 6U);
                set_vis_led_rgb(c, r, (uint8_t)((rgb.r * scale) / 255U),
                                      (uint8_t)((rgb.g * scale) / 255U),
                                      (uint8_t)((rgb.b * scale) / 255U));
            } else if (st == 3) {
                // Queued to play: fast green/white blink
                if (blink_on) set_vis_led_rgb(c, r, 60, 255, 80);
                else          set_vis_led_rgb(c, r, rgb.r / 4, rgb.g / 4, rgb.b / 4);
            } else if (st == 4) {
                // Recording: bright pulsing red
                uint8_t rr = (uint8_t)(135U + pulse_mag * 8U);
                set_vis_led_rgb(c, r, rr, 0, 0);
            } else if (st == 5) {
                // Queued to record: fast red blink
                if (blink_on) set_vis_led_rgb(c, r, 255, 20, 20);
                else          set_vis_led_rgb(c, r, 35, 0, 0);
            }
        }
    }

    // Bottom Row (vis_row 4, vis_col 0..11): Stop (default) or active modifier status (MUTE / SOLO / ARM / SEL)
    for (uint8_t c = 0; c < CLIP_GRID_COLS; c++) {
        uint16_t bit = (uint16_t)(1U << c);
        if (clip_held_mod == 1) {
            // MUTE modifier held: muted = bright red, active = dim green
            if (clip_muted_mask & bit) set_vis_led_rgb(c, 4, 255, 30, 0);
            else                       set_vis_led_rgb(c, 4, 0, 55, 20);
        } else if (clip_held_mod == 2) {
            // SOLO modifier held: soloed = bright blue/cyan, normal = dim blue
            if (clip_solo_mask & bit)  set_vis_led_rgb(c, 4, 0, 170, 255);
            else                       set_vis_led_rgb(c, 4, 0, 20, 45);
        } else if (clip_held_mod == 3) {
            // ARM modifier held: armed = bright red, disarmed = dim red
            if (clip_arm_mask & bit)   set_vis_led_rgb(c, 4, 255, 0, 0);
            else                       set_vis_led_rgb(c, 4, 35, 0, 0);
        } else if (clip_held_mod == 4) {
            // SEL modifier held: show bright track color across all 12 tracks
            uint8_t th = clip_track_color[c];
            if (th > 0) {
                HSV hsv = { (uint8_t)(((uint16_t)(th - 1) * 255U) / 126U), 255, 255 };
                RGB rgb = hsv_to_rgb(hsv);
                set_vis_led_rgb(c, 4, rgb.r, rgb.g, rgb.b);
            } else {
                set_vis_led_rgb(c, 4, 140, 180, 220);
            }
        } else {
            // Default: Track Stop row — bright white-green if playing, dim track color otherwise
            if (clip_playing_mask & bit) {
                set_vis_led_rgb(c, 4, 160, 255, 160);
            } else if (clip_track_color[c] > 0) {
                HSV hsv = { (uint8_t)(((uint16_t)(clip_track_color[c] - 1) * 255U) / 126U), 255, 255 };
                RGB rgb = hsv_to_rgb(hsv);
                set_vis_led_rgb(c, 4, rgb.r / 5, rgb.g / 5, rgb.b / 5);
            } else {
                set_vis_led_rgb(c, 4, 16, 16, 20);
            }
        }
    }

    // Right 3x5 Special Keys (vis_col 12..14, vis_row 0..4):
    //   Row 0: UP(12)    | DOWN(13)  | SCN 1(14)
    //   Row 1: LEFT(12)  | RIGHT(13) | SCN 2(14)
    //   Row 2: PLAY(12)  | REC(13)   | SCN 3(14)
    //   Row 3: MUTE(12)  | SOLO(13)  | SCN 4(14)
    //   Row 4: ARM(12)   | SEL(13)   | STOP ALL(14)
    set_vis_led_rgb(12, 0, 65, 65, 75);
    set_vis_led_rgb(13, 0, 65, 65, 75);
    set_vis_led_rgb(12, 1, 65, 65, 75);
    set_vis_led_rgb(13, 1, 65, 65, 75);

    if (clip_transport_flags & 0x01U) set_vis_led_rgb(12, 2, 0, 255, 50);
    else                              set_vis_led_rgb(12, 2, 0, 55, 15);

    if (clip_transport_flags & 0x02U) set_vis_led_rgb(13, 2, 255, 0, 0);
    else                              set_vis_led_rgb(13, 2, 55, 0, 0);

    if (clip_held_mod == 1)        set_vis_led_rgb(12, 3, 255, 255, 255);
    else if (clip_muted_mask != 0) set_vis_led_rgb(12, 3, 220, 120, 0);
    else                           set_vis_led_rgb(12, 3, 55, 30, 0);

    if (clip_held_mod == 2)        set_vis_led_rgb(13, 3, 255, 255, 255);
    else if (clip_solo_mask != 0)  set_vis_led_rgb(13, 3, 0, 160, 255);
    else                           set_vis_led_rgb(13, 3, 0, 35, 65);

    if (clip_held_mod == 3)        set_vis_led_rgb(12, 4, 255, 255, 255);
    else if (clip_arm_mask != 0)   set_vis_led_rgb(12, 4, 220, 20, 20);
    else                           set_vis_led_rgb(12, 4, 55, 10, 10);

    if (clip_held_mod == 4)        set_vis_led_rgb(13, 4, 255, 255, 255);
    else                           set_vis_led_rgb(13, 4, 0, 70, 90);

    for (uint8_t r = 0; r < CLIP_GRID_ROWS; r++) {
        uint8_t sh = clip_scene_color[r];
        if (sh > 0) {
            HSV hsv = { (uint8_t)(((uint16_t)(sh - 1) * 255U) / 126U), 255, 255 };
            RGB rgb = hsv_to_rgb(hsv);
            set_vis_led_rgb(14, r, rgb.r / 2, rgb.g / 2, rgb.b / 2);
        } else {
            set_vis_led_rgb(14, r, 75, 75, 85);
        }
    }
    set_vis_led_rgb(14, 4, 180, 30, 0);  // STOP ALL
}

// Overlay active Ableton playback feedback notes on fretboard columns [start_x .. MATRIX_COLS-1].
// Multiple tracks sharing the same note smoothly crossfade at 2.8 Hz (357 ms/track, <3 Hz WCAG safe).
static void overlay_playback_feedback_leds(int start_x) {
    uint32_t now32 = timer_read32();

    for (int y = 0; y < MATRIX_ROWS; y++) {
        for (int x = start_x; x < MATRIX_COLS; x++) {
            uint16_t keycode  = pgm_read_word(&keymaps[0][y][x]);
            int16_t  key_midi = (int16_t)(keycode - MI_Cs3 + 60) + (octave - 3) * 12;
            if (key_midi < 0) key_midi = 0;
            if (key_midi > 127) key_midi = 127;
            uint8_t  key_pc   = (uint8_t)(key_midi % 12);

            uint8_t hit_tracks[FB_NUM_TRACKS];
            uint8_t hit_bright[FB_NUM_TRACKS];
            uint8_t hit_count = 0;

            for (uint8_t t = 0; t < FB_NUM_TRACKS; t++) {
                uint8_t max_br = 0;
                for (uint8_t i = 0; i < FB_MAX_NOTES_PER_TRACK; i++) {
                    uint8_t n = fb_notes[t][i].note;
                    if (n == 0xFF) continue;
                    bool match = fb_notes[t][i].all_oct ? ((n % 12) == key_pc) : (n == (uint8_t)key_midi);
                    if (match && fb_notes[t][i].bright > max_br) {
                        max_br = fb_notes[t][i].bright;
                    }
                }
                if (max_br > 0) {
                    hit_tracks[hit_count] = t;
                    hit_bright[hit_count] = max_br;
                    hit_count++;
                }
            }

            if (hit_count == 0) continue;

            uint8_t led_index = g_led_config.matrix_co[y][x];
            if (led_index == NO_LED) continue;

            if (hit_count == 1) {
                RGB rgb = fb_track_rgb(hit_tracks[0]);
                uint16_t br = hit_bright[0];
                rgb_matrix_set_color(led_index,
                    (uint8_t)((rgb.r * br) / 63U),
                    (uint8_t)((rgb.g * br) / 63U),
                    (uint8_t)((rgb.b * br) / 63U));
            } else {
                uint32_t total_ms = (uint32_t)hit_count * FB_CYCLE_MS;
                uint32_t pos      = now32 % total_ms;
                uint8_t  idx0     = (uint8_t)(pos / FB_CYCLE_MS);
                uint8_t  idx1     = (uint8_t)((idx0 + 1U) % hit_count);
                uint32_t rem      = pos % FB_CYCLE_MS;

                RGB c0 = fb_track_rgb(hit_tracks[idx0]);
                RGB c1 = fb_track_rgb(hit_tracks[idx1]);
                uint16_t b0 = hit_bright[idx0];
                uint16_t b1 = hit_bright[idx1];
                uint8_t r0 = (uint8_t)((c0.r * b0) / 63U);
                uint8_t g0 = (uint8_t)((c0.g * b0) / 63U);
                uint8_t bl0 = (uint8_t)((c0.b * b0) / 63U);
                uint8_t r1 = (uint8_t)((c1.r * b1) / 63U);
                uint8_t g1 = (uint8_t)((c1.g * b1) / 63U);
                uint8_t bl1 = (uint8_t)((c1.b * b1) / 63U);

                uint32_t hold_ms = FB_CYCLE_MS - FB_FADE_MS;
                if (rem < hold_ms) {
                    rgb_matrix_set_color(led_index, r0, g0, bl0);
                } else {
                    uint16_t t = (uint16_t)(((rem - hold_ms) * 255UL) / FB_FADE_MS);
                    uint16_t inv = 255U - t;
                    rgb_matrix_set_color(led_index,
                        (uint8_t)((r0 * inv + r1 * t) / 255U),
                        (uint8_t)((g0 * inv + g1 * t) / 255U),
                        (uint8_t)((bl0 * inv + bl1 * t) / 255U));
                }
            }
        }
    }
}

void setKeyLEDs(int8_t keySignature);
void set_device_mode(device_mode_t new_mode);
void update_next_chord_leds(void);

#include "id75_extra_modes.h"
#include "id75_generative.h"

// ============================================================================
// 5x RISKY-Tap Custom Mode Picker Overlay (4 rows x 6 cols on top-left)
// ============================================================================
typedef struct {
    uint8_t       vis_row;
    uint8_t       vis_col;
    device_mode_t mode;
    bool          unlock_auto;
    uint8_t       r, g, b;
} mode_picker_entry_t;

static const mode_picker_entry_t MODE_PICKER_ENTRIES[] = {
    // Row 0: Auto + Part 1 (Push / Grid Modes)
    {0, 0, MODE_NORMAL,         true,  255, 255, 255}, // White: Auto / Normal
    {0, 1, MODE_MIXER,          false,   0, 230,  60}, // Green: 12-Ch Mixer + VU
    {0, 2, MODE_MACROS,         false,   0, 210, 255}, // Cyan: Device Macros + A/B Morph
    {0, 3, MODE_MELODIC_SEQ,    false,  40,  90, 255}, // Blue: 32-Step Melodic Seq
    {0, 4, MODE_PUNCH_FX,       false, 255,  30,  30}, // Red: Punch-In FX
    {0, 5, MODE_ALT_PLAY,       false, 255, 230,   0}, // Yellow: Alt Layouts (In-Key/Split/Harmonic)
    // Row 1: Part 2 (#1-#4 Novel Musical Modes)
    {1, 0, MODE_GUIDE_TONE,     false, 255, 190,   0}, // Gold: Guide-Tone Fretboard
    {1, 1, MODE_MODAL_MATRIX,   false, 255, 100,   0}, // Orange: Modal Brightness Matrix
    {1, 2, MODE_STRUM_HARP,     false, 255,  50, 170}, // Hot Pink: Omnichord Strum Harp
    {1, 3, MODE_POLYMETRIC,     false, 160,  50, 255}, // Violet: 5-Lane Polymetric (1..15)
    {1, 4, MODE_OMNICHORD,      false, 255, 110, 210}, // Rose: Classic Omnichord + Dual Strumplate
    {1, 5, MODE_GENERIC_INST,   false, 120, 180, 255}, // Ice Blue: Generic Instrument (Fretboard + 15 CC Keys)
    // Row 2: Part 2 (#5 Full-75-Key Audience Physics & Cellular Automata Suite)
    {2, 0, MODE_BOUNCING_BALLS, false, 110, 255,   0}, // Lime: Bouncing Balls
    {2, 1, MODE_GAME_OF_LIFE,   false,   0, 210, 165}, // Teal: Game of Life / Automata
    {2, 2, MODE_RIPPLE_POND,    false,  60, 235, 255}, // Aqua: Ripple Pond Interference
    {2, 3, MODE_GRAVITY_ORBITS, false, 255,  85,  90}, // Coral: Gravity Orbits
    {2, 4, MODE_RAIN_PINBALL,   false,  70, 155, 255}, // Sky Blue: Rain & Pinball
    {2, 5, MODE_SANDPILE,       false, 255, 150,  30}, // Warm Gold: Sandpile Avalanche
    // Row 3: Manual Force Core Modes (handy standalone without Ableton)
    {3, 0, MODE_UJAM,           false, 140,  40, 200}, // Purple: UJAM Mode
    {3, 1, MODE_DRUM_SEQUENCER, false, 255,  70,   0}, // Amber-Red: Drum Sequencer
    {3, 2, MODE_CLIP_LAUNCHER,  false,  80, 255, 160}, // Mint: Clip Launcher
};
#define MODE_PICKER_COUNT (sizeof(MODE_PICKER_ENTRIES) / sizeof(MODE_PICKER_ENTRIES[0]))

static void update_mode_picker_leds(void) {
    rgb_matrix_set_color_all(0, 0, 0);
    bool pulse_hi = ((timer_read() / 220U) & 1U) == 0;  // 2.27 Hz (< 3 Hz safe)

    for (uint8_t i = 0; i < MODE_PICKER_COUNT; i++) {
        const mode_picker_entry_t *e = &MODE_PICKER_ENTRIES[i];
        bool is_cur = (e->mode == current_mode) && (!e->unlock_auto || !manual_mode_lock);
        if (is_cur) {
            if (pulse_hi) set_vis_led_rgb(e->vis_col, e->vis_row, 255, 255, 255);
            else          set_vis_led_rgb(e->vis_col, e->vis_row, e->r, e->g, e->b);
        } else {
            set_vis_led_rgb(e->vis_col, e->vis_row, e->r, e->g, e->b);
        }
    }
    // Row 3, Cols 3..4: Brightness Down (dim white) / Brightness Up (full white)
    set_vis_led_rgb(3, 3, 75, 75, 85);
    set_vis_led_rgb(4, 3, 255, 255, 255);
    // Pulse physical RISKY key white so user knows tapping it cancels the picker
    rgb_matrix_set_color(g_led_config.matrix_co[0][0], pulse_hi ? 255 : 90, pulse_hi ? 255 : 90, pulse_hi ? 255 : 90);
}

static bool process_mode_picker_key(uint8_t row, uint8_t col, bool pressed) {
    if (!pressed) return false;
    if (row == 0 && col == 0) {
        mode_picker_active = false;
        update_next_chord_leds();
        return false;
    }
    uint8_t vis_row = mat_to_vis_row(row);
    uint8_t vis_col = mat_to_vis_col(col);
    // Brightness Down (row 3, col 3) / Brightness Up (row 3, col 4) — keep picker open!
    if (vis_row == 3 && vis_col == 3) {
        led_brightness = (led_brightness > 64) ? (uint8_t)(led_brightness - 32) : 32;
        update_next_chord_leds();
        return false;
    }
    if (vis_row == 3 && vis_col == 4) {
        led_brightness = (led_brightness < 223) ? (uint8_t)(led_brightness + 32) : 255;
        update_next_chord_leds();
        return false;
    }
    for (uint8_t i = 0; i < MODE_PICKER_COUNT; i++) {
        const mode_picker_entry_t *e = &MODE_PICKER_ENTRIES[i];
        if (e->vis_row == vis_row && e->vis_col == vis_col) {
            mode_picker_active = false;
            if (e->unlock_auto) {
                manual_mode_lock = false;
                set_device_mode(MODE_NORMAL);
                midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_MODE, 0);  // Resync from Ableton
            } else {
                manual_mode_lock = true;
                set_device_mode(e->mode);
                midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_MODE, (uint8_t)e->mode);
            }
            return false;
        }
    }
    return false;
}

void update_next_chord_leds(void) {
    if (mode_picker_active) {
        update_mode_picker_leds();
        return;
    }
    if (current_mode == MODE_DRUM_SEQUENCER) {
        update_drum_sequencer_leds();
        return;
    }
    if (current_mode == MODE_CLIP_LAUNCHER) {
        update_clip_launcher_leds();
        return;
    }
    if (current_mode == MODE_MIXER) {
        update_mixer_leds();
        return;
    }
    if (current_mode == MODE_MACROS) {
        update_macro_leds();
        return;
    }
    if (current_mode == MODE_MELODIC_SEQ) {
        update_mseq_leds();
        return;
    }
    if (current_mode == MODE_PUNCH_FX) {
        update_punch_fx_leds();
        return;
    }
    if (current_mode == MODE_ALT_PLAY) {
        update_alt_play_leds();
        return;
    }
    if (current_mode == MODE_GUIDE_TONE) {
        update_guide_tone_leds();
        return;
    }
    if (current_mode == MODE_MODAL_MATRIX) {
        update_modal_matrix_leds();
        return;
    }
    if (current_mode == MODE_STRUM_HARP) {
        update_strum_leds();
        return;
    }
    if (current_mode == MODE_POLYMETRIC) {
        update_poly_leds();
        return;
    }
    if (current_mode == MODE_OMNICHORD) {
        update_omni_leds();
        return;
    }
    if (is_generative_mode(current_mode)) {
        gen_render_active(current_mode);
        return;
    }

    uint8_t chord_color = (risky_mode || risky_chord_played) ? COLOR_CHORD_RISKY : COLOR_CHORD_SAFE;
    rgb_matrix_set_color_all(0, 0, 0);
    
    if (LOWER_OCTAVE_MODE) {
        // Physically right-side-up UJAM block (y=4 TOP .. y=0 BOTTOM; x=2 left, x=1 mid, x=0 far-right):
        //   y=4..1, x=0 (above RISKY): ADD 1..4 -> Purple (120, 40, 180)
        //   y=4..2, x=1..2:            PHR 1..6 -> Gray (Style bank) / Soft Cyan (Common bank)
        //   y=1, x=1..2:               RND 0/1  -> Dim white (25, 25, 30)
        //   y=0, x=2:                  STOP     -> Red (200, 0, 0)
        //   y=0, x=1:                  END      -> Amber (200, 120, 0)
        //   y=0, x=0:                  RISKY    -> Off
        for (int y = 1; y < MATRIX_ROWS; y++) {
            rgb_matrix_set_color(g_led_config.matrix_co[y][0], 120, 40, 180);  // ADD 4..1
        }
        for (int y = 2; y <= 4; y++) {
            for (int x = 1; x <= 2; x++) {
                if (ujam_common_bank) {
                    rgb_matrix_set_color(g_led_config.matrix_co[y][x], 60, 150, 180);  // Common bank
                } else {
                    rgb_matrix_set_color(g_led_config.matrix_co[y][x], 128, 128, 128); // Style bank
                }
            }
        }
        rgb_matrix_set_color(g_led_config.matrix_co[1][1], 25, 25, 30);   // RND 0
        rgb_matrix_set_color(g_led_config.matrix_co[1][2], 25, 25, 30);   // RND 1
        rgb_matrix_set_color(g_led_config.matrix_co[0][2], 200, 0, 0);    // STOP (bottom-left of 3x5)
        rgb_matrix_set_color(g_led_config.matrix_co[0][1], 200, 120, 0);  // END
        rgb_matrix_set_color(g_led_config.matrix_co[0][0], 0, 0, 0);      // RISKY
        
        // Handle remaining columns (x=3+) normally (probability-shaded in Markov modes)
        for (int y = 0; y < MATRIX_ROWS; y++) {
            for (int x = 3; x < MATRIX_COLS; x++) {
                uint8_t adjusted_note = relativeNotes[y][x];
                uint8_t chord_index   = chord_grid[y][x];
                uint8_t prob          = chord_prob_grid[y][x];
                bool note_handled     = false;

                // First priority: Chord roots (shaded by Markov probability)
                if (chord_index != 0) {
                    set_xy_chord_led(x, y, chord_color, prob);
                    note_handled = true;
                }

                // Second priority: Key center
                if (adjusted_note == 0) {
                    if (chord_index != 0) {
                        set_xy_chord_led(x, y, COLOR_KEY_CENTER_VALID, prob);
                    } else {
                        set_xy_led(x, y, COLOR_KEY_CENTER);
                    }
                    note_handled = true;
                }

                // Third priority: Scale notes that aren't already highlighted
                if (!note_handled && is_in_scale(adjusted_note)) {
                    set_xy_led(x, y, COLOR_IN_SCALE);
                }
            }
        }

        // Overlay live Ableton multi-track playback feedback on UJAM fretboard cols (x=3..14)
        overlay_playback_feedback_leds(3);

        // When risky key is held in layout 1, show the exact same shift LEDs on cols 0-1 as Normal mode:
        //   x=0, y=1..2: Genre color (GEN-/GEN+)
        //   x=0, y=3..4: Extra octaves color (EXT-/EXT+)
        //   x=1, y=2..0: 9th / 11th / 13th extension toggle states
        if (risky_mode) {
            uint8_t system_color = COLOR_SYSTEM_COLOR_0 + current_system;
            set_xy_led(0, 1, system_color);  // ADD4 position (GEN -)
            set_xy_led(0, 2, system_color);  // ADD3 position (GEN +)

            rgb_matrix_set_color(g_led_config.matrix_co[3][0], 0, 0, 0);
            rgb_matrix_set_color(g_led_config.matrix_co[4][0], 0, 0, 0);
            if (extra_octaves > 0) {
                uint8_t extraOctColor = COLOR_OCTAVE_COLOR_0 + abs(extra_octaves) - 1;
                set_xy_led(0, 4, extraOctColor);  // EXT + (top-right)
            } else if (extra_octaves < 0) {
                uint8_t extraOctColor = COLOR_OCTAVE_COLOR_0 + abs(extra_octaves) - 1;
                set_xy_led(0, 3, extraOctColor);  // EXT -
            }

            rgb_matrix_set_color(g_led_config.matrix_co[2][1], ext_toggle_states[0] ? 100 : 0, ext_toggle_states[0] ? 180 : 0, ext_toggle_states[0] ? 255 : 0); // 9th
            rgb_matrix_set_color(g_led_config.matrix_co[1][1], ext_toggle_states[1] ? 100 : 0, ext_toggle_states[1] ? 180 : 0, ext_toggle_states[1] ? 255 : 0); // 11th
            rgb_matrix_set_color(g_led_config.matrix_co[0][1], ext_toggle_states[2] ? 100 : 0, ext_toggle_states[2] ? 180 : 0, ext_toggle_states[2] ? 255 : 0); // 13th

            // Show UJAM custom CC 80 / CC 81 toggle states on PHR3 (y=3,x=2) & PHR5 (y=2,x=2)
            rgb_matrix_set_color(g_led_config.matrix_co[3][2], ujam_cc_toggles[0] ? 100 : 0, ujam_cc_toggles[0] ? 180 : 0, ujam_cc_toggles[0] ? 255 : 0);
            rgb_matrix_set_color(g_led_config.matrix_co[2][2], ujam_cc_toggles[1] ? 100 : 0, ujam_cc_toggles[1] ? 180 : 0, ujam_cc_toggles[1] ? 255 : 0);
        }
    } else if (current_mode == MODE_GENERIC_INST && !generic_normal_override) {
        // Generic Instrument Controller: Normal fretboard on left 12 cols (x=3..14),
        // host-controlled RGB CC buttons on right 3x5 minus bottom-right RISKY (CC 14..27)
        for (int y = 0; y < MATRIX_ROWS; y++) {
            for (int x = 3; x < MATRIX_COLS; x++) {
                uint8_t adjusted_note = relativeNotes[y][x];
                uint8_t chord_index   = chord_grid[y][x];
                uint8_t prob          = chord_prob_grid[y][x];
                bool note_handled     = false;

                if (chord_index != 0) {
                    set_xy_chord_led(x, y, chord_color, prob);
                    note_handled = true;
                }
                if (adjusted_note == 0) {
                    if (chord_index != 0) {
                        set_xy_chord_led(x, y, COLOR_KEY_CENTER_VALID, prob);
                    } else {
                        set_xy_led(x, y, COLOR_KEY_CENTER);
                    }
                    note_handled = true;
                }
                if (!note_handled && is_in_scale(adjusted_note)) {
                    set_xy_led(x, y, COLOR_IN_SCALE);
                }
            }
        }

        overlay_playback_feedback_leds(3);

        for (uint8_t r = 0; r < MATRIX_ROWS; r++) {
            for (uint8_t c = 12; c < MATRIX_COLS; c++) {
                if (r == 4 && c == 14) {
                    set_vis_led_rgb(c, r, 0, 0, 0);  // RISKY key
                    continue;
                }
                uint8_t idx = (uint8_t)(r * 3U + (c - 12U));
                RGB rgb = generic_led_rgb(generic_cc_led[idx]);
                set_vis_led_rgb(c, r, rgb.r, rgb.g, rgb.b);
            }
        }

        // While holding RISKY, overlay the exact same shift LEDs as Normal/UJAM + NORM key hint
        if (risky_mode) {
            set_vis_led_rgb(12, 0, 120, 180, 255);  // NORM key hint (Ice Blue)

            uint8_t system_color = COLOR_SYSTEM_COLOR_0 + current_system;
            set_xy_led(0, 1, system_color);  // GEN -
            set_xy_led(0, 2, system_color);  // GEN +

            rgb_matrix_set_color(g_led_config.matrix_co[3][0], 0, 0, 0);
            rgb_matrix_set_color(g_led_config.matrix_co[4][0], 0, 0, 0);
            if (extra_octaves > 0) {
                uint8_t extraOctColor = COLOR_OCTAVE_COLOR_0 + abs(extra_octaves) - 1;
                set_xy_led(0, 4, extraOctColor);  // EXT +
            } else if (extra_octaves < 0) {
                uint8_t extraOctColor = COLOR_OCTAVE_COLOR_0 + abs(extra_octaves) - 1;
                set_xy_led(0, 3, extraOctColor);  // EXT -
            }

            int8_t fam = get_scale_family_index(current_scale_mask);
            if (fam >= 0) {
                set_xy_led(1, 4, COLOR_SYSTEM_COLOR_0 + (uint8_t)fam);  // MODE + / scale family
                set_xy_led(1, 3, COLOR_SYSTEM_COLOR_0 + (uint8_t)fam);  // MODE - / scale family
            } else {
                rgb_matrix_set_color(g_led_config.matrix_co[4][1], 180, 180, 180);
                rgb_matrix_set_color(g_led_config.matrix_co[3][1], 180, 180, 180);
            }

            rgb_matrix_set_color(g_led_config.matrix_co[2][1], ext_toggle_states[0] ? 100 : 0, ext_toggle_states[0] ? 180 : 0, ext_toggle_states[0] ? 255 : 0); // 9th
            rgb_matrix_set_color(g_led_config.matrix_co[1][1], ext_toggle_states[1] ? 100 : 0, ext_toggle_states[1] ? 180 : 0, ext_toggle_states[1] ? 255 : 0); // 11th
            rgb_matrix_set_color(g_led_config.matrix_co[0][1], ext_toggle_states[2] ? 100 : 0, ext_toggle_states[2] ? 180 : 0, ext_toggle_states[2] ? 255 : 0); // 13th
        }
    } else {
        for (int y = 0; y < MATRIX_ROWS; y++) {
            for (int x = 2; x < MATRIX_COLS; x++) {
                uint8_t adjusted_note = relativeNotes[y][x];
                uint8_t chord_index   = chord_grid[y][x];
                uint8_t prob          = chord_prob_grid[y][x];
                bool note_handled     = false;

                // First priority: Chord roots (shaded by Markov probability)
                if (chord_index != 0) {
                    set_xy_chord_led(x, y, chord_color, prob);
                    note_handled = true;
                }

                // Second priority: Key center
                if (adjusted_note == 0) {
                    if (chord_index != 0) {
                        set_xy_chord_led(x, y, COLOR_KEY_CENTER_VALID, prob);
                    } else {
                        set_xy_led(x, y, COLOR_KEY_CENTER);
                    }
                    note_handled = true;
                }

                // Third priority: Scale notes that aren't already highlighted
                if (!note_handled && is_in_scale(adjusted_note)) {
                    set_xy_led(x, y, COLOR_IN_SCALE);
                }
            }
        }

        // Overlay live Ableton multi-track playback feedback on Normal fretboard cols (x=2..14)
        overlay_playback_feedback_leds(2);

        // Normal toggle and octave LEDs
        if (current_mode == MODE_UJAM && ujam_normal_override) {
            // Purple reminder on RISKY key: tap RISKY to return to UJAM keys
            rgb_matrix_set_color(g_led_config.matrix_co[0][0], 120, 40, 180);
        } else if (current_mode == MODE_GENERIC_INST && generic_normal_override) {
            // Ice Blue reminder on RISKY key: tap RISKY to return to Generic CC keys
            rgb_matrix_set_color(g_led_config.matrix_co[0][0], 120, 180, 255);
        } else {
            set_xy_led(0, 0, toggle_states[0] ? COLOR_TOGGLE_ON : COLOR_TOGGLE_OFF);
        }
        set_xy_led(0, 1, toggle_states[1] ? COLOR_TOGGLE_ON : COLOR_TOGGLE_OFF);
        set_xy_led(0, 2, toggle_states[2] ? COLOR_TOGGLE_ON : COLOR_TOGGLE_OFF);

        // Set octave and extra octaves colors
        int8_t colorIndex = octave - 3;
        int8_t extraOctaveIndex = extra_octaves;
        uint8_t octColor = COLOR_OCTAVE_COLOR_0 + abs(colorIndex) - 1;
        uint8_t extraOctColor = COLOR_OCTAVE_COLOR_0 + abs(extraOctaveIndex) - 1;

        if (risky_mode) {
            // Display extra octaves when risky mode is active (y=4 TOP = EXT+, y=3 = EXT-)
            if (extra_octaves < 0) {
                set_xy_led(0, 3, extraOctColor);
            } else if (extra_octaves > 0) {
                set_xy_led(0, 4, extraOctColor);
            }
            // Display current system color on SUS2 (y=1) and SUS4 (y=2) buttons in risky mode
            uint8_t system_color = COLOR_SYSTEM_COLOR_0 + current_system;
            set_xy_led(0, 1, system_color);  // SUS2 button shows current system
            set_xy_led(0, 2, system_color);  // SUS4 button shows current system
        } else {
            // Display normal octave when risky mode is not active (y=4 TOP = OCT+, y=3 = OCT-)
            if (colorIndex < 0) {
                set_xy_led(0, 3, octColor);
            } else if (colorIndex > 0) {
                set_xy_led(0, 4, octColor);
            }
        }

        if (risky_mode) {
            // While holding RISKY, show current scale family color on KEY+ (1,4 TOP) & KEY- (1,3)
            int8_t fam = get_scale_family_index(current_scale_mask);
            if (fam >= 0) {
                set_xy_led(1, 4, COLOR_SYSTEM_COLOR_0 + (uint8_t)fam);
                set_xy_led(1, 3, COLOR_SYSTEM_COLOR_0 + (uint8_t)fam);
            } else {
                rgb_matrix_set_color(g_led_config.matrix_co[4][1], 180, 180, 180);
                rgb_matrix_set_color(g_led_config.matrix_co[3][1], 180, 180, 180);
            }

            // While holding RISKY, show 9th / 11th / 13th extension toggle states on 3 (y=2) / 5 (y=1) / 7 (y=0)
            rgb_matrix_set_color(g_led_config.matrix_co[2][1], ext_toggle_states[0] ? 100 : 0, ext_toggle_states[0] ? 180 : 0, ext_toggle_states[0] ? 255 : 0);
            rgb_matrix_set_color(g_led_config.matrix_co[1][1], ext_toggle_states[1] ? 100 : 0, ext_toggle_states[1] ? 180 : 0, ext_toggle_states[1] ? 255 : 0);
            rgb_matrix_set_color(g_led_config.matrix_co[0][1], ext_toggle_states[2] ? 100 : 0, ext_toggle_states[2] ? 180 : 0, ext_toggle_states[2] ? 255 : 0);
        } else {
            set_xy_led(1, 4, toggle_states[5] ? COLOR_TOGGLE_ON : COLOR_TOGGLE_OFF);
            set_xy_led(1, 3, toggle_states[6] ? COLOR_TOGGLE_ON : COLOR_TOGGLE_OFF);
            set_xy_led(1, 2, toggle_states[7] ? COLOR_TOGGLE_ON : COLOR_TOGGLE_OFF); // 3
            set_xy_led(1, 1, toggle_states[8] ? COLOR_TOGGLE_ON : COLOR_TOGGLE_OFF); // 5
            set_xy_led(1, 0, toggle_states[9] ? COLOR_TOGGLE_ON : COLOR_TOGGLE_OFF); // 7
        }
    }
}

void set_device_mode(device_mode_t new_mode) {
    if (new_mode == current_mode) {
        update_next_chord_leds();
        return;
    }

    stop_all_held_chords();
    stop_all_ujam_keys();
    stop_all_generic_ccs();
    alt_stop_all();
    modal_stop_chord();
    strum_stop_all();
    omni_stop_all();
    mseq_stop_sounding();
    poly_stop_all();
    gen_stop_all_notes();
    fx_clear_all();
    ujam_normal_override = false;
    generic_normal_override = false;
    risky_mode = false;
    sus2_active = false;
    sus4_active = false;
    sus2_button_held = false;
    sus4_button_held = false;
    key_up_mod_held = false;
    key_down_mod_held = false;
    key_mod_combo_fired = false;
    scale_combo_streak = 0;
    drum_held_step = -1;
    drum_held_step_was_on = false;
    drum_held_step_edited = false;
    drum_held_pad = -1;
    drum_held_layer = -1;
    drum_layer_tap_idx = -1;
    drum_layer_tap_count = 0;
    drum_layer_sample_used = false;
    clip_held_mod = -1;
    mixer_held_mod = -1;
    mseq_held_step = -1;

    if (new_mode == MODE_NORMAL || new_mode == MODE_GUIDE_TONE || new_mode == MODE_GENERIC_INST) {
        current_mode = new_mode;
        LOWER_OCTAVE_MODE = false;
        layer_off(1);
        update_next_chords();
        update_next_chord_leds();
    } else if (new_mode == MODE_UJAM) {
        // UJAM mode is decoupled from genre/system: keeps your selected genre on the left 12 cols
        current_mode = MODE_UJAM;
        LOWER_OCTAVE_MODE = true;
        layer_on(1);
        update_next_chords();
        update_next_chord_leds();
    } else if (new_mode < MODE_COUNT) {
        current_mode = new_mode;
        LOWER_OCTAVE_MODE = false;
        layer_off(1);
        if (new_mode == MODE_GRAVITY_ORBITS && !g_orbits_init) {
            orbits_clear();
        }
        update_next_chord_leds();
    }
}

void setKeyLEDs_internal(int8_t keySignature, bool send_midi) {
    key_signature = (keySignature + 12) % 12;
    
    for (int y = 0; y < MATRIX_ROWS; y++) {
        for (int x = 2; x < MATRIX_COLS; x++) {
            uint16_t keycode = pgm_read_word(&keymaps[0][y][x]);
            int8_t note_value = (keycode - MI_C1 + 12) % 12;
            int8_t adjusted_note = (note_value - key_signature + 12) % 12;
            relativeNotes[y][x] = adjusted_note;
        }
    }
    update_next_chords();
    update_next_chord_leds();
    if (send_midi) {
        midi_send_cc(&midi_device, 0, MIDI_CC_KEY, key_signature);
        midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_KEY_SIG, key_signature);
    }
}

void setKeyLEDs(int8_t keySignature) {
    setKeyLEDs_internal(keySignature, true);
}

static void send_scale_to_ableton(void) {
    midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_SCALE_LO, (uint8_t)(current_scale_mask & 0x3FU));
    midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_SCALE_HI, (uint8_t)((current_scale_mask >> 6) & 0x3FU));
}

// Rotate root note to the next (+1) or previous (-1) degree of the current scale,
// keeping the exact same set of absolute pitch classes (relative mode).
static void shift_relative_mode(int8_t dir) {
    uint16_t mask = current_scale_mask & 0x0FFFU;
    uint8_t step = 0;
    if (dir > 0) {
        for (uint8_t d = 1; d < 12; d++) {
            if (mask & (1U << d)) {
                step = d;
                break;
            }
        }
    } else {
        for (int8_t d = 11; d >= 1; d--) {
            if (mask & (1U << d)) {
                step = (uint8_t)d;
                break;
            }
        }
    }
    if (step == 0) {
        return;
    }
    current_scale_mask = rotate_scale_mask_right(mask, step);
    scale_combo_streak = 0;
    prev_chord_index   = 0;
    last_chord_index   = 1;
    risky_chord_played = false;
    send_scale_to_ableton();
    setKeyLEDs((int8_t)((key_signature + step) % 12));
}

// Cycle through parent scale families while keeping the current root note.
// Hitting the combo 3 times in a row (within 650 ms between hits) jumps straight back to Major.
static void cycle_scale_family(void) {
    if (scale_combo_streak > 0 && timer_elapsed(scale_combo_timer) < 650) {
        scale_combo_streak++;
    } else {
        scale_combo_streak = 1;
    }
    scale_combo_timer = timer_read();

    if (scale_combo_streak >= 3) {
        current_scale_mask = MAJOR_SCALE_MASK;
        scale_combo_streak = 0;
    } else {
        int8_t fam = get_scale_family_index(current_scale_mask);
        uint8_t next_fam = (fam < 0) ? 0 : (uint8_t)((fam + 1) % NUM_SCALE_FAMILIES);
        current_scale_mask = SCALE_FAMILIES[next_fam];
    }

    prev_chord_index   = 0;
    last_chord_index   = 1;
    risky_chord_played = false;
    send_scale_to_ableton();
    update_next_chords();
    update_next_chord_leds();
}

uint8_t midiR = 0;
void midi_receive_cc(MidiDevice* device, uint16_t cnt, uint8_t byte0, uint8_t byte1, uint8_t byte2) {
    midi_rx_count++;
    midi_last_b0 = byte0;
    midi_last_b1 = byte1;
    midi_last_b2 = byte2;
    midiR++;
    xprintf("midi msg (%u): %02X %02X %02X\n", cnt, byte0, byte1, byte2);

    uint8_t type = byte0 & 0xF0;
    uint8_t chan = byte0 & 0x0F;

    // Multi-track Ableton playback feedback on USB MIDI Channels 2..13 (0-indexed 1..12 -> tracks 0..11)
    if (chan >= 1 && chan <= FB_NUM_TRACKS) {
        uint8_t track = chan - 1;
        uint8_t d1    = byte1 & 0x7F;
        uint8_t d2    = byte2 & 0x7F;
        if (type == 0x90) {
            if (d2 > 0) fb_note_on(track, d1, d2);
            else        fb_note_off(track, d1);
        } else if (type == 0x80) {
            fb_note_off(track, d1);
        } else if (type == 0xB0 && (d1 == 120 || d1 == 123)) {
            fb_clear_track(track);  // All Sound Off / All Notes Off for this track
        }
        return;
    }

    if (type == 0xB0 && chan == ABLETON_MIDI_CH) {  // Control Change on Channel 16
        uint8_t cc  = byte1 & 0x7F;
        uint8_t val = byte2 & 0x7F;

        if (cc >= ABLETON_CC_GENERIC_BASE && cc < (ABLETON_CC_GENERIC_BASE + GENERIC_CC_COUNT)) {
            generic_cc_led[cc - ABLETON_CC_GENERIC_BASE] = val;
            return;
        }
        if (cc == ABLETON_CC_GENERIC_ALL) {
            for (uint8_t i = 0; i < GENERIC_CC_COUNT; i++) {
                generic_cc_led[i] = val;
            }
            return;
        }

        switch (cc) {
            case 120:
            case 123:
                fb_clear_all();  // Global All Notes Off across all 12 feedback tracks
                break;
            case ABLETON_CC_BRIGHTNESS:
                led_brightness = (uint8_t)(32U + ((uint16_t)val * 223U) / 127U);
                break;
            // --- Generative / Audience Engine Controller Settings (CC 30..39) ---
            case ABLETON_CC_GEN_SPEED:
                gen_tick_ms = (uint16_t)(50U + ((uint32_t)val * 330UL) / 127UL);
                break;
            case ABLETON_CC_GEN_DENSITY:
                gen_density_cap = (val < 1) ? 1 : (val > 6) ? 6 : val;
                break;
            case ABLETON_CC_GEN_CHAN:
                gen_midi_ch = val & 0x0FU;
                break;
            case ABLETON_CC_GEN_OCT:
                gen_base_oct = (val < 1) ? 1 : (val > 6) ? 6 : (int8_t)val;
                break;
            case ABLETON_CC_GEN_VARIANT:
                gen_rule_variant = val & 0x03U;
                break;
            case ABLETON_CC_GEN_GRAVITY:
                gen_gravity = (val > 2) ? 2 : val;
                break;
            case ABLETON_CC_GEN_GATE:
                gen_note_dur_pct = (val < 15) ? 15 : val;
                break;
            case ABLETON_CC_GEN_PAUSE:
                gen_paused = (val > 0);
                if (gen_paused) gen_stop_all_notes();
                break;
            case ABLETON_CC_GEN_CLEAR:
                gen_clear_current(current_mode);
                break;
            case ABLETON_CC_POLY_CTRL:
                if (val == 127) {
                    poly_playing = !poly_playing;
                    if (!poly_playing) poly_stop_all();
                } else {
                    uint8_t lane = (val >> 4) & 0x07U;
                    uint8_t len  = val & 0x0FU;
                    if (lane < 5 && len >= 1 && len <= 15) {
                        poly_len[lane] = len;
                        if (poly_pos[lane] >= len) poly_pos[lane] = 0;
                    }
                }
                break;
            // --- Mixer & Macro Inbound Sync (CC 40..55) ---
            case ABLETON_CC_MIXER_SEL:
                mixer_rx_track = val;
                break;
            case ABLETON_CC_MIXER_VAL: {
                uint8_t pg  = (mixer_rx_track >> 4) & 0x03U;
                uint8_t trk = mixer_rx_track & 0x0FU;
                if (trk < 12) mixer_values[pg][trk] = val;
                break;
            }
            case ABLETON_CC_MIXER_VU: {
                uint8_t trk = (val >> 3) & 0x0FU;
                uint8_t lv  = val & 0x07U;
                if (trk < 12) mixer_vu[trk] = (lv > 5) ? 5 : lv;
                break;
            }
            case ABLETON_CC_MACRO_BASE + 0:  case ABLETON_CC_MACRO_BASE + 1:
            case ABLETON_CC_MACRO_BASE + 2:  case ABLETON_CC_MACRO_BASE + 3:
            case ABLETON_CC_MACRO_BASE + 4:  case ABLETON_CC_MACRO_BASE + 5:
            case ABLETON_CC_MACRO_BASE + 6:  case ABLETON_CC_MACRO_BASE + 7:
            case ABLETON_CC_MACRO_BASE + 8:  case ABLETON_CC_MACRO_BASE + 9:
            case ABLETON_CC_MACRO_BASE + 10: case ABLETON_CC_MACRO_BASE + 11:
                macro_vals[cc - ABLETON_CC_MACRO_BASE] = val;
                break;
            case ABLETON_CC_TRANSPORT:
                clip_transport_flags = val;
                break;
            case ABLETON_CC_CLIP_INDEX:
                clip_rx_target = val;
                break;
            case ABLETON_CC_CLIP_STATE:
                if (val == 127) {
                    for (uint8_t i = 0; i < CLIP_GRID_COUNT; i++) {
                        clip_state[i] = 0;
                        clip_color[i] = 0;
                    }
                } else if (clip_rx_target < CLIP_GRID_COUNT && val <= 5) {
                    clip_state[clip_rx_target] = val;
                }
                break;
            case ABLETON_CC_CLIP_COLOR:
                if (clip_rx_target < CLIP_GRID_COUNT) {
                    clip_color[clip_rx_target] = val;
                } else if (clip_rx_target >= CLIP_GRID_COUNT && clip_rx_target < (CLIP_GRID_COUNT + CLIP_GRID_ROWS)) {
                    clip_scene_color[clip_rx_target - CLIP_GRID_COUNT] = val;
                } else if (clip_rx_target >= (CLIP_GRID_COUNT + CLIP_GRID_ROWS) &&
                           clip_rx_target < (CLIP_GRID_COUNT + CLIP_GRID_ROWS + CLIP_GRID_COLS)) {
                    clip_track_color[clip_rx_target - (CLIP_GRID_COUNT + CLIP_GRID_ROWS)] = val;
                }
                break;
            case ABLETON_CC_CLIP_FLG_LO:
                clip_rx_flags_lo = val & 0x7FU;
                break;
            case ABLETON_CC_CLIP_FLG_HI: {
                uint16_t mask = (uint16_t)clip_rx_flags_lo | ((uint16_t)(val & 0x1FU) << 7);
                uint8_t  kind = (val >> 5) & 0x03U;
                if (kind == 0)      clip_muted_mask   = mask;
                else if (kind == 1) clip_solo_mask    = mask;
                else if (kind == 2) clip_arm_mask     = mask;
                else                clip_playing_mask = mask;
                break;
            }
            case ABLETON_CC_DRUM_BARS:
                if (val >= 1) {
                    drum_num_bars = val;
                }
                break;
            case ABLETON_CC_DRUM_CLIP:
                drum_clip_color = val;
                break;
            case ABLETON_CC_DRUM_BANK:
                if (val < DRUM_NUM_BANKS) {
                    if (val != drum_pad_bank) {
                        drum_pad_bank = val;
                        drum_reset_step_params();
                    }
                }
                break;
            case ABLETON_CC_DRUM_RES:
                if (val < DRUM_NUM_RES) {
                    drum_step_res = val;
                }
                break;
            case ABLETON_CC_LAYER_0:
            case ABLETON_CC_LAYER_1:
            case ABLETON_CC_LAYER_2:
            case ABLETON_CC_LAYER_3: {
                uint8_t ap    = drum_abs_pad();
                uint8_t layer = cc - ABLETON_CC_LAYER_0;
                drum_pad_layer_led[ap][layer] = val;
                if (val == 0) {
                    drum_pad_sample_slot[ap][layer]  = DRUM_SAMPLE_NONE;
                    drum_pad_sample_color[ap][layer] = 0;
                }
                break;
            }
            case ABLETON_CC_SAMPLE_SLOT: {
                uint8_t ap           = drum_abs_pad();
                uint8_t active_layer = (drum_held_layer >= 0) ? (uint8_t)drum_held_layer : 0;
                drum_pad_sample_slot[ap][active_layer] =
                    (val < (DRUM_SAMPLE_ROWS * DRUM_SAMPLE_COLS)) ? val : DRUM_SAMPLE_NONE;
                break;
            }
            case ABLETON_CC_SAMPLE_COLOR: {
                uint8_t ap           = drum_abs_pad();
                uint8_t active_layer = (drum_held_layer >= 0) ? (uint8_t)drum_held_layer : 0;
                drum_pad_sample_color[ap][active_layer] = val;
                break;
            }
            case ABLETON_CC_DRUM_VOL:
                drum_pad_vol[drum_abs_pad()] = (val > 6) ? 6 : val;
                break;
            case ABLETON_CC_SCALE_LO: {
                uint16_t prev_mask = current_scale_mask;
                current_scale_mask = (current_scale_mask & 0x0FC0U) | (uint16_t)(val & 0x3FU);
                if (current_scale_mask != prev_mask) {
                    prev_chord_index = 0;
                    last_chord_index = 1;
                    risky_mode = false;
                    risky_chord_played = false;
                }
                update_next_chords();
                update_next_chord_leds();
                break;
            }
            case ABLETON_CC_SCALE_HI: {
                uint16_t prev_mask = current_scale_mask;
                current_scale_mask = (current_scale_mask & 0x003FU) | ((uint16_t)(val & 0x3FU) << 6);
                if (current_scale_mask != prev_mask) {
                    prev_chord_index = 0;
                    last_chord_index = 1;
                    risky_mode = false;
                    risky_chord_played = false;
                }
                update_next_chords();
                update_next_chord_leds();
                break;
            }
            case ABLETON_CC_KEY_SIG:
                setKeyLEDs_internal(val, false);
                break;
            case ABLETON_CC_MODE:
                if (val == 127) {
                    // Explicit unlock from Ableton/app
                    manual_mode_lock = false;
                } else if (val < MODE_COUNT) {
                    // Auto-switchable track modes: 0..3 + MODE_GENERIC_INST (20).
                    // If user manually locked a custom mode, ignore routine auto-switches
                    // unless app explicitly selects a custom mode or lock is off.
                    bool is_auto_mode = (val <= 3 || val == MODE_GENERIC_INST);
                    if (!manual_mode_lock || !is_auto_mode) {
                        if (!is_auto_mode) manual_mode_lock = true;
                        set_device_mode((device_mode_t)val);
                    }
                }
                break;
            case ABLETON_CC_DRUM_PAD:
                if (val < DRUM_SEQ_NUM_PADS) {
                    if (val != drum_selected_pad) {
                        drum_selected_pad = val;
                        drum_reset_step_params();
                    }
                }
                break;
            case ABLETON_CC_PLAYHEAD:
                drum_playhead_step = (val < DRUM_SEQ_STEPS) ? val : DRUM_PLAYHEAD_STOPPED;
                break;
            case ABLETON_CC_CLEAR_STEPS:
                drum_steps_mask = 0;
                drum_reset_step_params();
                break;
            case ABLETON_CC_PADS_LO:
                drum_loaded_pads_mask = (drum_loaded_pads_mask & 0x80) | (val & 0x7F);
                break;
            case ABLETON_CC_PADS_HI:
                drum_loaded_pads_mask = (drum_loaded_pads_mask & 0x7F) | ((val & 0x01) << 7);
                break;
            case ABLETON_CC_STEP_ON:
                if (val < DRUM_SEQ_STEPS) {
                    drum_steps_mask |= (1UL << val);
                }
                break;
            case ABLETON_CC_STEP_OFF:
                if (val < DRUM_SEQ_STEPS) {
                    drum_steps_mask &= ~(1UL << val);
                    drum_step_timing_cc[val] = DRUM_TIMING_CENTER_DEF;
                    drum_step_vel[val]       = DRUM_VEL_DEF;
                    drum_step_prob[val]      = DRUM_PROB_DEF;
                    drum_step_vel_dev[val]   = DRUM_VEL_DEV_DEF;
                }
                break;
            case ABLETON_CC_STEPS_B0:
                drum_steps_mask = (drum_steps_mask & ~(0x7FUL << 0)) | ((uint32_t)(val & 0x7F) << 0);
                break;
            case ABLETON_CC_STEPS_B1:
                drum_steps_mask = (drum_steps_mask & ~(0x7FUL << 7)) | ((uint32_t)(val & 0x7F) << 7);
                break;
            case ABLETON_CC_STEPS_B2:
                drum_steps_mask = (drum_steps_mask & ~(0x7FUL << 14)) | ((uint32_t)(val & 0x7F) << 14);
                break;
            case ABLETON_CC_STEPS_B3:
                drum_steps_mask = (drum_steps_mask & ~(0x7FUL << 21)) | ((uint32_t)(val & 0x7F) << 21);
                break;
            case ABLETON_CC_STEPS_B4:
                drum_steps_mask = (drum_steps_mask & ~(0x0FUL << 28)) | ((uint32_t)(val & 0x0F) << 28);
                break;
            case ABLETON_CC_STEP_SELECT:
                if (val < DRUM_SEQ_STEPS || val == DRUM_STEP_SELECT_ALL) {
                    drum_rx_target_step = val;
                }
                break;
            case ABLETON_CC_STEP_TIMING: {
                uint8_t tv = (val < 1) ? 1 : val;
                if (drum_rx_target_step < DRUM_SEQ_STEPS) {
                    drum_step_timing_cc[drum_rx_target_step] = tv;
                } else if (drum_rx_target_step == DRUM_STEP_SELECT_ALL) {
                    for (uint8_t s = 0; s < DRUM_SEQ_STEPS; s++) {
                        if (drum_steps_mask & (1UL << s)) drum_step_timing_cc[s] = tv;
                    }
                }
                break;
            }
            case ABLETON_CC_STEP_VEL: {
                uint8_t vv = (val > 6) ? 6 : val;
                if (drum_rx_target_step < DRUM_SEQ_STEPS) {
                    drum_step_vel[drum_rx_target_step] = vv;
                } else if (drum_rx_target_step == DRUM_STEP_SELECT_ALL) {
                    for (uint8_t s = 0; s < DRUM_SEQ_STEPS; s++) {
                        if (drum_steps_mask & (1UL << s)) drum_step_vel[s] = vv;
                    }
                }
                break;
            }
            case ABLETON_CC_STEP_PROB: {
                uint8_t pv = (val > 6) ? 6 : val;
                if (drum_rx_target_step < DRUM_SEQ_STEPS) {
                    drum_step_prob[drum_rx_target_step] = pv;
                } else if (drum_rx_target_step == DRUM_STEP_SELECT_ALL) {
                    for (uint8_t s = 0; s < DRUM_SEQ_STEPS; s++) {
                        if (drum_steps_mask & (1UL << s)) drum_step_prob[s] = pv;
                    }
                }
                break;
            }
            case ABLETON_CC_STEP_VEL_DEV: {
                uint8_t dv = (val > 6) ? 6 : val;
                if (drum_rx_target_step < DRUM_SEQ_STEPS) {
                    drum_step_vel_dev[drum_rx_target_step] = dv;
                } else if (drum_rx_target_step == DRUM_STEP_SELECT_ALL) {
                    for (uint8_t s = 0; s < DRUM_SEQ_STEPS; s++) {
                        if (drum_steps_mask & (1UL << s)) drum_step_vel_dev[s] = dv;
                    }
                }
                break;
            }
            default:
                break;
        }
    }
}

#ifdef RAW_ENABLE
void raw_hid_receive(uint8_t *data, uint8_t length) {
    if (length < 8) {
        return;
    }
    if (data[0] == 0xDE && data[1] == 0xAD && data[2] == 0xBE && data[3] == 0xEF) {
        if (data[4] == 'B' && data[5] == 'O' && data[6] == 'O' && data[7] == 'T') {
            uint8_t ack[32] = {'O', 'K', 'B', 'O', 'O', 'T'};
            raw_hid_send(ack, sizeof(ack));
            wait_ms(50);
            reset_keyboard();
        } else if (data[4] == 'S' && data[5] == 'T' && data[6] == 'A' && data[7] == 'T') {
            uint8_t resp[32] = {0};
            resp[0]  = 'S';
            resp[1]  = 'T';
            resp[2]  = 'A';
            resp[3]  = 'T';
            resp[4]  = (uint8_t)(midi_rx_count & 0xFF);
            resp[5]  = (uint8_t)((midi_rx_count >> 8) & 0xFF);
            resp[6]  = midi_last_b0;
            resp[7]  = midi_last_b1;
            resp[8]  = midi_last_b2;
            resp[9]  = key_signature;
            resp[10] = (midi_device.pre_input_process_callback != NULL) ? 1 : 0;
            resp[11] = (midi_device.input_catchall_callback != NULL) ? 1 : 0;
            resp[12] = (uint8_t)current_mode;
            resp[13] = current_system;
            resp[14] = LOWER_OCTAVE_MODE ? 1 : 0;
            resp[15] = drum_selected_pad;
            resp[16] = drum_playhead_step;
            resp[17] = drum_loaded_pads_mask;
            resp[18] = (uint8_t)(drum_steps_mask & 0xFF);
            resp[19] = (uint8_t)((drum_steps_mask >> 8) & 0xFF);
            resp[20] = (uint8_t)((drum_steps_mask >> 16) & 0xFF);
            resp[21] = (uint8_t)((drum_steps_mask >> 24) & 0xFF);
            resp[22] = (uint8_t)(current_scale_mask & 0xFF);
            resp[23] = (uint8_t)((current_scale_mask >> 8) & 0xFF);
            resp[24] = (uint8_t)get_active_chord_map();
            resp[25] = last_chord_index;
            {
                uint8_t nonzero = 0;
                for (int ry = 0; ry < MATRIX_ROWS; ry++) {
                    for (int rx = 2; rx < MATRIX_COLS; rx++) {
                        if (chord_grid[ry][rx] != 0) nonzero++;
                    }
                }
                resp[26] = nonzero;
            }
            resp[27] = prev_chord_index;
            resp[28] = (uint8_t)markov_mode_from_scale_mask(current_scale_mask);
            raw_hid_send(resp, sizeof(resp));
        } else if (data[4] == 'S' && data[5] == 'Y' && data[6] == 'S' && data[7] <= 5) {
            current_system     = data[7];
            prev_chord_index   = 0;
            last_chord_index   = 1;
            risky_chord_played = false;
            update_next_chords();
            update_next_chord_leds();
            uint8_t ack[32] = {'O', 'K', 'S', 'Y', current_system};
            raw_hid_send(ack, sizeof(ack));
        }
    }
}
#endif



void matrix_init_user(void) {
    initted = true;
    drum_reset_step_params();
    drum_init_layer_state();
    fb_clear_all();
    // NOTE: Do NOT call midi_device_init(&midi_device) here!
    // setup_midi() already ran in protocol_pre_init() and wired up usb_get_midi
    // as pre_input_process_callback; calling midi_device_init() again wipes
    // pre_input_process_callback to NULL and kills all USB MIDI input.
    rgb_matrix_enable();
    // xprintf("RGB Matrix initialized\n");
    setKeyLEDs(key_signature);
    // rgb_matrix_set_color_all(0, 0, 0);  // Turn off all LEDs
}

void keyboard_pre_init_user(void) {
    debug_enable=true;
    debug_matrix=true;
    // dprint("keyboard_pre_init_user\n");
}

void keyboard_post_init_user(void) {
    midi_register_catchall_callback(&midi_device, midi_receive_cc);
    startup_timer = timer_read();
    startup_resync_sent = false;
}

void housekeeping_task_user(void) {
    if (!startup_resync_sent && timer_elapsed(startup_timer) > 1500) {
        startup_resync_sent = true;
        // Request initial state sync from Ableton Control Surface if connected
        midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_MODE, 0);
    }
    if (current_mode == MODE_MELODIC_SEQ) {
        mseq_tick();
    } else if (current_mode == MODE_POLYMETRIC) {
        poly_tick();
    } else if (current_mode == MODE_OMNICHORD) {
        omni_tick();
    } else if (is_generative_mode(current_mode)) {
        gen_tick_active(current_mode);
    }
}



#define MAX_NOTES_PER_CHORD 28

struct ChordState {
    uint8_t notes[MAX_NOTES_PER_CHORD];
    uint8_t note_count;
};

struct ChordState chord_states[NUM_MIDI_KEYS];

void stop_all_held_chords(void) {
    for (int k = 0; k < NUM_MIDI_KEYS; k++) {
        if (chord_states[k].note_count > 0) {
            for (int i = 0; i < chord_states[k].note_count; i++) {
                midi_send_noteoff(&midi_device, 0, chord_states[k].notes[i], 0);
            }
            chord_states[k].note_count = 0;
        }
    }
    chord_button_held = false;
    current_chord_keycode = 0;
}

// Add this helper function to compare note arrays
bool contains_note(const uint8_t* notes, uint8_t note_count, uint8_t note) {
    for (int i = 0; i < note_count; i++) {
        if (notes[i] == note) return true;
    }
    return false;
}

void find_keycode_position(uint16_t keycode, uint8_t *row, uint8_t *col) {
    for (uint8_t r = 0; r < MATRIX_ROWS; r++) {
        for (uint8_t c = 0; c < MATRIX_COLS; c++) {
            if (pgm_read_word(&keymaps[0][r][c]) == keycode) {
                *row = r;
                *col = c;
                return;
            }
        }
    }
    // If not found, set invalid values
    *row = 0xFF;
    *col = 0xFF;
}

// Add this function to calculate the new chord state without playing notes
void calculate_chord_state(uint16_t keycode, uint8_t row, uint8_t col, struct ChordState* new_state) {
    new_state->note_count = 0;

    chord_map_kind_t map_kind = get_active_chord_map();
    uint8_t chord_type = (map_kind != CHORD_MAP_NONE) ? chord_grid[row][col] : 0;
    int8_t  mmode      = markov_mode_from_scale_mask(current_scale_mask);
    uint8_t mgenre     = get_active_markov_genre();

    // Check for free diatonic chords if main chord grid is empty
    if (chord_type == 0 && ENABLE_FREE_DIATONIC_CHORDS) {
        uint8_t adjusted_note = relativeNotes[row][col];
        if (map_kind == CHORD_MAP_MAJOR) {
            chord_type = get_diatonic_chord_index(adjusted_note);
        } else if (map_kind == CHORD_MAP_MINOR) {
            chord_type = get_diatonic_minor_chord_index(adjusted_note);
        } else if (map_kind == CHORD_MAP_MARKOV && mmode >= 0) {
            chord_type = get_diatonic_markov_chord_index(mgenre, (uint8_t)mmode, adjusted_note);
        }
    }
    uint8_t base_note = keycode - MI_Cs3 + 60;
    
    // Apply octave transpose, but skip for first 3 columns (0,1,2) in LOWER_OCTAVE_MODE
    int16_t octave_transpose = 0;
    if (!LOWER_OCTAVE_MODE || col > 2) {
        octave_transpose = (octave - 3) * 12;
    }
    int16_t transposed_base = base_note + octave_transpose;
    
    if (transposed_base < 0) transposed_base = 0;
    if (transposed_base > 127) transposed_base = 127;
    
    const int8_t (*chord_tones_to_use)[5];
    uint8_t tone_row = chord_type;

    if (map_kind == CHORD_MAP_MARKOV && mmode >= 0) {
        if (chord_type >= MARKOV_NUM_STATES) chord_type = 0;
        if (chord_type == 0) {
            chord_tones_to_use = chord_tones;  // row 0 = single note {0, -1...}
            tone_row = 0;
        } else {
            uint8_t q = MARKOV_CHORDS[mgenre][mmode][chord_type].quality;
            if (q >= 9) q = MQ_MAJ;
            if (sus4_active && sus4_button_held) {
                chord_tones_to_use = MARKOV_QUALITY_TONES_SUS4;
            } else if (sus2_active && sus2_button_held) {
                chord_tones_to_use = MARKOV_QUALITY_TONES_SUS2;
            } else {
                chord_tones_to_use = MARKOV_QUALITY_TONES;
            }
            tone_row = q;
        }
    } else if (map_kind == CHORD_MAP_MINOR) {
        if (chord_type >= MINOR_CHORD_COUNT) chord_type = 0;
        if (sus4_active && sus4_button_held) {
            chord_tones_to_use = minor_chord_tones_sus4;
        } else if (sus2_active && sus2_button_held) {
            chord_tones_to_use = minor_chord_tones_sus2;
        } else {
            chord_tones_to_use = minor_chord_tones;
        }
        tone_row = chord_type;
    } else {
        if (sus4_active && sus4_button_held) {
            chord_tones_to_use = chord_tones_sus4;
        } else if (sus2_active && sus2_button_held) {
            chord_tones_to_use = chord_tones_sus2;
        } else {
            chord_tones_to_use = chord_tones;
        }
        tone_row = chord_type;
    }

    // Resolve scale-aware upper extension intervals (9th, 11th, 13th) for this chord root
    uint8_t root_pc = relativeNotes[row][col] % 12;
    int8_t ext_intervals[3] = {14, 17, 21};  // Default: M9 (14), P11 (17), M13 (21)
    if (!is_in_scale((root_pc + 2) % 12) && is_in_scale((root_pc + 1) % 12)) {
        ext_intervals[0] = 13;  // b9 when diatonic (e.g. iii in Major, V in Harmonic Minor, i in Phrygian)
    }
    if (!is_in_scale((root_pc + 5) % 12) && is_in_scale((root_pc + 6) % 12)) {
        ext_intervals[1] = 18;  // #11 when diatonic (e.g. IV in Major, bVI in Minor, I in Lydian)
    }
    if (!is_in_scale((root_pc + 9) % 12) && is_in_scale((root_pc + 8) % 12)) {
        ext_intervals[2] = 20;  // b13 when diatonic (e.g. vi/iii in Major, i/V in Minor)
    }

    for (int octave_offset = 0; octave_offset <= extra_octaves; octave_offset++) {
        for (int i = 0; i < 5; i++) {
            int8_t interval = chord_tones_to_use[tone_row][i];
            if (interval == -1) break;
            // In Harmonic Minor Mugglin mode, bIII (chord_type 3) is augmented (bIII+: raised 5th = 8)
            if (map_kind == CHORD_MAP_MINOR && chord_type == 3 && i == 2 && is_harmonic_minor_active()) {
                interval = 8;
            }
           
            int16_t note = transposed_base + interval + (octave_offset * 12);
            
            if (note < 0) note = 0;
            if (note > 127) note = 127;

            // Always honor the 3rd / 5th / 7th toggles for BOTH diatonic and borrowed/risky chords
            // (prevents e.g. IVm7 after ii from blasting a full chord when in single-note mode)
            bool add_note = false;
            if (i == 0) {
                add_note = true;
            } else if (map_kind == CHORD_MAP_MAJOR && chord_type == Io5 && i == 1) {
                add_note = toggle_states[8]; // Io5 = {0, 7}: index 1 is the 5th
            } else if (i == 1) {
                add_note = toggle_states[7]; // 3rd (or sus2/sus4)
            } else if (i == 2) {
                add_note = toggle_states[8]; // 5th
            } else if (i == 3) {
                add_note = toggle_states[9]; // 7th (or 6th)
            } else if (i == 4) {
                add_note = toggle_states[9] || ext_toggle_states[0]; // built-in 9th (e.g. bVII9)
            }

            if (add_note && new_state->note_count < MAX_NOTES_PER_CHORD &&
                !contains_note(new_state->notes, new_state->note_count, (uint8_t)note)) {
                new_state->notes[new_state->note_count++] = note;
            }
        }

        // Add enabled upper extensions (9th, 11th, 13th) for any active chord
        if (chord_type != 0) {
            for (int e = 0; e < 3; e++) {
                if (ext_toggle_states[e]) {
                    int16_t ext_note = transposed_base + ext_intervals[e] + (octave_offset * 12);
                    if (ext_note >= 0 && ext_note <= 127 &&
                        new_state->note_count < MAX_NOTES_PER_CHORD &&
                        !contains_note(new_state->notes, new_state->note_count, (uint8_t)ext_note)) {
                        new_state->notes[new_state->note_count++] = (uint8_t)ext_note;
                    }
                }
            }
        }
    }
}

// Modified play_current_chord_variation function
void play_current_chord_variation(keyrecord_t *record) {
    if (current_chord_keycode) {
        struct ChordState *current_chord = &chord_states[current_chord_keycode - MI_B1];
        struct ChordState new_chord_state = {0};
        
        // Find the actual matrix position for the current chord keycode
        uint8_t row, col;
        find_keycode_position(current_chord_keycode, &row, &col);
        
        if (row != 0xFF && col != 0xFF) {
            // Calculate the new chord state
            calculate_chord_state(current_chord_keycode, row, col, &new_chord_state);
            
            // Compare and only send necessary MIDI messages
            // First, note-offs for notes that aren't in the new chord
            for (int i = 0; i < current_chord->note_count; i++) {
                if (!contains_note(new_chord_state.notes, new_chord_state.note_count, current_chord->notes[i])) {
                    midi_send_noteoff(&midi_device, 0, current_chord->notes[i], 0);
                }
            }
            
            // Then, note-ons for new notes that weren't in the old chord
            for (int i = 0; i < new_chord_state.note_count; i++) {
                if (!contains_note(current_chord->notes, current_chord->note_count, new_chord_state.notes[i])) {
                    midi_send_noteon(&midi_device, 0, new_chord_state.notes[i], 127);
                }
            }
            
            // Update the current chord state
            *current_chord = new_chord_state;
        }
    }
}

// Modified process_midi_messages function
bool process_midi_messages(uint16_t keycode, keyrecord_t *record) {
    if (keycode >= MI_B1 && keycode <= MI_G4) {
        uint8_t chord_index = keycode - MI_B1;
        struct ChordState *chord = &chord_states[chord_index];

        if (record->event.pressed) {
            chord_button_held = true;
            current_chord_keycode = keycode;
            
            uint8_t row = record->event.key.row;
            uint8_t col = record->event.key.col;
            
            // Calculate new chord state and play it
            struct ChordState new_chord_state = {0};
            calculate_chord_state(keycode, row, col, &new_chord_state);
            
            // Send note-on for all notes in the new chord
            for (int i = 0; i < new_chord_state.note_count; i++) {
                midi_send_noteon(&midi_device, 0, new_chord_state.notes[i], 127);
            }
            
            *chord = new_chord_state;
            
            update_next_chords();
            update_next_chord_leds();
        } else {
            // When chord key is released, turn off all notes
            chord_button_held = false;
            for (int i = 0; i < chord->note_count; i++) {
                midi_send_noteoff(&midi_device, 0, chord->notes[i], 0);
            }
            chord->note_count = 0;
            current_chord_keycode = 0;
        }
        return false;
    }
    return true;
}






bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    xprintf("process_record_user called: keycode = %u %d\n", keycode, midiR);

    // Custom Mode Picker overlay intercepts all keys when open
    if (mode_picker_active) {
        return process_mode_picker_key(record->event.key.row, record->event.key.col, record->event.pressed);
    }

    // Global 5x rapid tap on physical RISKY button (matrix row 0, col 0) opens Mode Picker from ANY mode!
    if (record->event.key.row == 0 && record->event.key.col == 0) {
        if (record->event.pressed) {
            if (risky_tap_count > 0 && timer_elapsed(risky_tap_timer) < 500) {
                risky_tap_count++;
            } else {
                risky_tap_count = 1;
                risky_saved_res = drum_step_res;
            }
            risky_tap_timer = timer_read();
            if (risky_tap_count >= 5) {
                risky_tap_count = 0;
                if (current_mode == MODE_DRUM_SEQUENCER) {
                    drum_step_res = risky_saved_res;  // Restore RES if it cycled during the 5x tap
                }
                risky_mode = false;
                mode_picker_active = true;
                update_next_chord_leds();
                return false;
            }
        }
    } else if (record->event.pressed) {
        risky_tap_count = 0;
    }

    // Dispatch new custom modes (all visual coordinates 0..4, 0..14)
    if (current_mode == MODE_MIXER) {
        process_mixer_key(mat_to_vis_row(record->event.key.row), mat_to_vis_col(record->event.key.col), record->event.pressed);
        return false;
    }
    if (current_mode == MODE_MACROS) {
        process_macro_key(mat_to_vis_row(record->event.key.row), mat_to_vis_col(record->event.key.col), record->event.pressed);
        return false;
    }
    if (current_mode == MODE_MELODIC_SEQ) {
        process_mseq_key(mat_to_vis_row(record->event.key.row), mat_to_vis_col(record->event.key.col), record->event.pressed);
        return false;
    }
    if (current_mode == MODE_PUNCH_FX) {
        process_punch_fx_key(mat_to_vis_row(record->event.key.row), mat_to_vis_col(record->event.key.col), record->event.pressed);
        return false;
    }
    if (current_mode == MODE_ALT_PLAY) {
        process_alt_play_key(mat_to_vis_row(record->event.key.row), mat_to_vis_col(record->event.key.col), record->event.pressed);
        return false;
    }
    if (current_mode == MODE_MODAL_MATRIX) {
        process_modal_matrix_key(mat_to_vis_row(record->event.key.row), mat_to_vis_col(record->event.key.col), record->event.pressed);
        return false;
    }
    if (current_mode == MODE_STRUM_HARP) {
        process_strum_key(mat_to_vis_row(record->event.key.row), mat_to_vis_col(record->event.key.col), record->event.pressed);
        return false;
    }
    if (current_mode == MODE_POLYMETRIC) {
        process_poly_key(mat_to_vis_row(record->event.key.row), mat_to_vis_col(record->event.key.col), record->event.pressed);
        return false;
    }
    if (current_mode == MODE_OMNICHORD) {
        process_omni_key(mat_to_vis_row(record->event.key.row), mat_to_vis_col(record->event.key.col), record->event.pressed);
        return false;
    }
    if (is_generative_mode(current_mode)) {
        gen_key_active(current_mode, mat_to_vis_row(record->event.key.row), mat_to_vis_col(record->event.key.col), record->event.pressed);
        return false;
    }

    if (current_mode == MODE_GENERIC_INST && !generic_normal_override) {
        uint8_t vis_row = mat_to_vis_row(record->event.key.row);
        uint8_t vis_col = mat_to_vis_col(record->event.key.col);
        if (vis_col >= 12) {
            // Bottom-right key (4, 14) = RISKY modifier (falls through to RISKY_CHORDS_ENABLE)
            if (vis_row == 4 && vis_col == 14) {
                // Fall through to normal RISKY_CHORDS_ENABLE handler
            } else {
                uint8_t idx = (uint8_t)(vis_row * 3U + (vis_col - 12U));
                // Always honor release of an already-pressed generic CC button (even if RISKY was pressed mid-hold)
                if (!record->event.pressed && (generic_cc_held_mask & (1U << idx))) {
                    generic_cc_held_mask &= (uint16_t)~(1U << idx);
                    midi_send_cc(&midi_device, ABLETON_MIDI_CH, (uint8_t)(ABLETON_CC_GENERIC_BASE + idx), 0);
                    return false;
                }
                if (risky_mode) {
                    // Hold RISKY + Row 0 Col 12 (NORM): latch Normal controls until next RISKY press
                    if (vis_row == 0 && vis_col == 12) {
                        if (record->event.pressed) {
                            stop_all_generic_ccs();
                            generic_normal_override = true;
                            risky_mode              = false;
                            update_next_chords();
                            update_next_chord_leds();
                        }
                        return false;
                    }
                    // Cols 13..14 while holding RISKY: fall through to Normal RISKY-hold controls
                    // (MODE+/-, EXT+/-, 9/11/13, GEN+/-)
                    if (vis_col >= 13) {
                        // Fall through to Normal keymap[0] handlers
                    } else {
                        return false;
                    }
                } else {
                    if (record->event.pressed) {
                        generic_cc_held_mask |= (uint16_t)(1U << idx);
                        midi_send_cc(&midi_device, ABLETON_MIDI_CH, (uint8_t)(ABLETON_CC_GENERIC_BASE + idx), 127);
                    }
                    return false;
                }
            }
        }
        // Left 12 columns (vis_col 0..11) fall through to Normal fretboard MIDI playing!
    }

    if (current_mode == MODE_CLIP_LAUNCHER) {
        uint8_t vis_row = mat_to_vis_row(record->event.key.row);
        uint8_t vis_col = mat_to_vis_col(record->event.key.col);

        if (vis_col < CLIP_GRID_COLS) {
            if (record->event.pressed) {
                if (clip_held_mod > 0) {
                    // Modifier held (1=MUTE, 2=SOLO, 3=ARM, 4=SELECT): act on track column vis_col
                    uint8_t act = (uint8_t)clip_held_mod;
                    midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_CLIP_TRK_ACT, (uint8_t)(act * CLIP_GRID_COLS + vis_col));
                } else if (vis_row < CLIP_GRID_ROWS) {
                    // Launch clip slot (row * 12 + col)
                    uint8_t idx = (vis_row * CLIP_GRID_COLS) + vis_col;
                    midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_CLIP_INDEX, idx);
                } else {
                    // Bottom row (vis_row == 4): Stop track vis_col
                    midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_CLIP_TRK_ACT, vis_col);
                }
            }
            return false;
        }

        // Right 3x5 special keys (vis_col 12..14, vis_row 0..4)
        if (vis_col == 14) {
            if (record->event.pressed) {
                if (vis_row < CLIP_GRID_ROWS) {
                    midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_CLIP_SCENE, vis_row);
                } else {
                    midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_CLIP_NAV, 6);  // STOP ALL
                }
            }
        } else if (vis_row == 0) {
            if (record->event.pressed) {
                midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_CLIP_NAV, (vis_col == 12) ? 0 : 1);  // UP / DOWN
            }
        } else if (vis_row == 1) {
            if (record->event.pressed) {
                midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_CLIP_NAV, (vis_col == 12) ? 2 : 3);  // LEFT / RIGHT
            }
        } else if (vis_row == 2) {
            if (record->event.pressed) {
                midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_CLIP_NAV, (vis_col == 12) ? 4 : 5);  // PLAY / REC
            }
        } else if (vis_row == 3 || vis_row == 4) {
            // Hold modifiers: (3,12)=1 MUTE, (3,13)=2 SOLO, (4,12)=3 ARM, (4,13)=4 SEL
            int8_t mod = (vis_row == 3) ? ((vis_col == 12) ? 1 : 2) : ((vis_col == 12) ? 3 : 4);
            if (record->event.pressed) {
                clip_held_mod = mod;
            } else if (clip_held_mod == mod) {
                clip_held_mod = -1;
            }
        }
        return false;
    }

    if (current_mode == MODE_DRUM_SEQUENCER) {
        uint8_t vis_row = mat_to_vis_row(record->event.key.row);
        uint8_t vis_col = mat_to_vis_col(record->event.key.col);

        if (vis_row < DRUM_SEQ_ROWS && vis_col < DRUM_SEQ_COLS) {
            uint8_t step = (vis_row * DRUM_SEQ_COLS) + vis_col;
            if (record->event.pressed) {
                bool was_on = (drum_steps_mask & (1UL << step)) != 0;
                drum_held_step        = (int8_t)step;
                drum_held_step_was_on = was_on;
                drum_held_step_edited = false;
                drum_held_step_timer  = timer_read();

                if (!was_on) {
                    // Turning an empty step ON immediately with this drum pad's current defaults
                    uint8_t pad = drum_abs_pad();
                    uint8_t dt  = drum_pad_def_timing_cc[pad];
                    uint8_t dv  = drum_pad_def_vel[pad];
                    uint8_t dp  = drum_pad_def_prob[pad];
                    uint8_t dvd = drum_pad_def_vel_dev[pad];
                    drum_steps_mask |= (1UL << step);
                    drum_step_timing_cc[step] = dt;
                    drum_step_vel[step]       = dv;
                    drum_step_prob[step]      = dp;
                    drum_step_vel_dev[step]   = dvd;
                    midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_STEP_ON, step);
                    if (dt != DRUM_TIMING_CENTER_DEF || dv != DRUM_VEL_DEF ||
                        dp != DRUM_PROB_DEF || dvd != DRUM_VEL_DEV_DEF) {
                        midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_STEP_SELECT, step);
                        if (dt  != DRUM_TIMING_CENTER_DEF) midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_STEP_TIMING, dt);
                        if (dv  != DRUM_VEL_DEF)           midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_STEP_VEL, dv);
                        if (dp  != DRUM_PROB_DEF)          midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_STEP_PROB, dp);
                        if (dvd != DRUM_VEL_DEV_DEF)       midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_STEP_VEL_DEV, dvd);
                    }
                }
            } else {
                if (drum_held_step == (int8_t)step) {
                    // Quick tap (<300ms) on an already-ON step without editing deletes it;
                    // holding to inspect or editing via Rows 0..3 keeps it ON.
                    if (drum_held_step_was_on && !drum_held_step_edited && timer_elapsed(drum_held_step_timer) < DRUM_HOLD_INSPECT_MS) {
                        drum_steps_mask &= ~(1UL << step);
                        drum_step_timing_cc[step] = DRUM_TIMING_CENTER_DEF;
                        drum_step_vel[step]       = DRUM_VEL_DEF;
                        drum_step_prob[step]      = DRUM_PROB_DEF;
                        drum_step_vel_dev[step]   = DRUM_VEL_DEV_DEF;
                        midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_STEP_OFF, step);
                    }
                    drum_held_step        = -1;
                    drum_held_step_was_on = false;
                    drum_held_step_edited = false;
                }
            }
        } else if (vis_row == DRUM_SEQ_ROWS && vis_col < DRUM_SEQ_NUM_PADS) {
            if (record->event.pressed) {
                if (vis_col != drum_selected_pad) {
                    drum_selected_pad = vis_col;
                    drum_reset_step_params();
                }
                drum_held_pad = (int8_t)vis_col;
                midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_DRUM_PAD, drum_selected_pad);
            } else {
                if (drum_held_pad == (int8_t)vis_col) {
                    drum_held_pad = -1;
                }
            }
        } else if (vis_col >= DRUM_SLIDER_START_COL && vis_col < (DRUM_SLIDER_START_COL + DRUM_SLIDER_COLS) && vis_row <= 4) {
            uint8_t cur_pad = drum_abs_pad();

            // Idle (no step and no drum pad held):
            //   - Middle 5x5 (cols 8..12, rows 0..4): Sample Selector (CC 96 = 0..24) for held layer (or Main layer 0)
            //   - Far-right 2x5 (cols 13..14):
            //       * Top 2x2 (rows 0..1): Drum Layer buttons 0..3 (momentary CC 92..95 = 127/0, 3x-tap = 64)
            //       * Bottom 2x3 (rows 2..4): BAR-/+ (CC 88), CLIP-/+ (CC 89), BANK (CC 90), RES (CC 91)
            if (drum_held_step < 0 && drum_held_pad < 0) {
                if (vis_col >= DRUM_CTRL_START_COL && vis_row < 2) {
                    uint8_t layer = (vis_row * 2) + (vis_col - DRUM_CTRL_START_COL);  // 0..3
                    if (record->event.pressed) {
                        if (drum_layer_tap_idx == (int8_t)layer &&
                            timer_elapsed(drum_layer_tap_timer) < 650 &&
                            !drum_layer_sample_used) {
                            drum_layer_tap_count++;
                        } else {
                            drum_layer_tap_idx   = (int8_t)layer;
                            drum_layer_tap_count = 1;
                        }
                        drum_layer_tap_timer   = timer_read();
                        drum_layer_sample_used = false;
                        drum_held_layer        = (int8_t)layer;

                        if (drum_layer_tap_count >= 3) {
                            drum_layer_tap_count = 0;
                            drum_pad_sample_slot[cur_pad][layer]  = DRUM_SAMPLE_NONE;
                            drum_pad_sample_color[cur_pad][layer] = 0;
                            if (layer > 0) {
                                drum_pad_layer_led[cur_pad][layer] = 0;
                            }
                            midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_LAYER_0 + layer, DRUM_LAYER_CLEAR_VAL);
                        } else {
                            midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_LAYER_0 + layer, 127);
                        }
                    } else {
                        if (drum_held_layer == (int8_t)layer) {
                            drum_held_layer = -1;
                        }
                        midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_LAYER_0 + layer, 0);
                    }
                } else if (record->event.pressed && vis_col >= DRUM_CTRL_START_COL && vis_row >= 2) {
                    bool is_right = (vis_col == DRUM_CTRL_START_COL + 1);
                    if (vis_row == 2) {
                        // BAR - (0) / BAR + (127)
                        midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_DRUM_BARS, is_right ? 127 : 0);
                    } else if (vis_row == 3) {
                        // CLIP - (0) / CLIP + (127)
                        midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_DRUM_CLIP, is_right ? 127 : 0);
                    } else if (vis_row == 4 && !is_right) {
                        // BANK: toggle Page 1 (pads 1-8) <-> Page 2 (pads 9-16)
                        drum_pad_bank = (drum_pad_bank + 1) % DRUM_NUM_BANKS;
                        drum_reset_step_params();
                        midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_DRUM_BANK, drum_pad_bank);
                    } else if (vis_row == 4 && is_right) {
                        // RES: cycle 1/16 -> 1/8 -> 1/32 -> 1/16T
                        drum_step_res = (drum_step_res + 1) % DRUM_NUM_RES;
                        midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_DRUM_RES, drum_step_res);
                    }
                } else if (record->event.pressed &&
                           vis_col >= DRUM_SAMPLE_START_COL &&
                           vis_col < (DRUM_SAMPLE_START_COL + DRUM_SAMPLE_COLS)) {
                    uint8_t slot         = (vis_row * DRUM_SAMPLE_COLS) + (vis_col - DRUM_SAMPLE_START_COL);
                    uint8_t active_layer = (drum_held_layer >= 0) ? (uint8_t)drum_held_layer : 0;
                    drum_pad_sample_slot[cur_pad][active_layer] = slot;
                    if (drum_held_layer >= 0) {
                        drum_layer_sample_used = true;
                        drum_layer_tap_count   = 0;
                    }
                    midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_SAMPLE_SLOT, slot);
                }
                return false;
            }

            if (record->event.pressed) {

                // Holding a step or drum pad: full 7x5 (cols 8..14) edits P-locks & Volume
                uint8_t idx = vis_col - DRUM_SLIDER_START_COL;  // 0..6
                if (vis_row == 0) {
                    // Row 0: Micro-timing (-3 .. 0 .. +3); re-tapping selected key randomizes within that key's range
                    if (drum_held_step >= 0) {
                        uint8_t s      = (uint8_t)drum_held_step;
                        uint8_t cur    = drum_step_timing_cc[s];
                        uint8_t new_cc = (drum_timing_bucket(cur) == idx)
                            ? drum_timing_random_in_bucket(idx, cur)
                            : drum_timing_bucket_center(idx);
                        drum_step_timing_cc[s] = new_cc;
                        drum_held_step_edited  = true;
                        drum_send_step_param(s, ABLETON_CC_STEP_TIMING, new_cc);
                    } else if (drum_held_pad >= 0) {
                        bool re_tap = (drum_timing_bucket(drum_pad_def_timing_cc[cur_pad]) == idx);
                        if (re_tap) {
                            drum_pad_def_timing_cc[cur_pad] = drum_timing_random_in_bucket(idx, drum_pad_def_timing_cc[cur_pad]);
                            for (uint8_t s = 0; s < DRUM_SEQ_STEPS; s++) {
                                if (drum_steps_mask & (1UL << s)) {
                                    uint8_t rcc = drum_timing_random_in_bucket(idx, drum_step_timing_cc[s]);
                                    drum_step_timing_cc[s] = rcc;
                                    drum_send_step_param(s, ABLETON_CC_STEP_TIMING, rcc);
                                }
                            }
                        } else {
                            uint8_t c_cc = drum_timing_bucket_center(idx);
                            drum_pad_def_timing_cc[cur_pad] = c_cc;
                            for (uint8_t s = 0; s < DRUM_SEQ_STEPS; s++) {
                                if (drum_steps_mask & (1UL << s)) {
                                    drum_step_timing_cc[s] = c_cc;
                                }
                            }
                            drum_send_step_param(DRUM_STEP_SELECT_ALL, ABLETON_CC_STEP_TIMING, c_cc);
                        }
                    }
                } else if (vis_row == 1) {
                    // Row 1: Velocity (0..6)
                    if (drum_held_step >= 0) {
                        uint8_t s = (uint8_t)drum_held_step;
                        drum_step_vel[s]      = idx;
                        drum_held_step_edited = true;
                        drum_send_step_param(s, ABLETON_CC_STEP_VEL, idx);
                    } else if (drum_held_pad >= 0) {
                        drum_pad_def_vel[cur_pad] = idx;
                        for (uint8_t s = 0; s < DRUM_SEQ_STEPS; s++) {
                            if (drum_steps_mask & (1UL << s)) drum_step_vel[s] = idx;
                        }
                        drum_send_step_param(DRUM_STEP_SELECT_ALL, ABLETON_CC_STEP_VEL, idx);
                    }
                } else if (vis_row == 2) {
                    // Row 2: Probability (0..6)
                    if (drum_held_step >= 0) {
                        uint8_t s = (uint8_t)drum_held_step;
                        drum_step_prob[s]     = idx;
                        drum_held_step_edited = true;
                        drum_send_step_param(s, ABLETON_CC_STEP_PROB, idx);
                    } else if (drum_held_pad >= 0) {
                        drum_pad_def_prob[cur_pad] = idx;
                        for (uint8_t s = 0; s < DRUM_SEQ_STEPS; s++) {
                            if (drum_steps_mask & (1UL << s)) drum_step_prob[s] = idx;
                        }
                        drum_send_step_param(DRUM_STEP_SELECT_ALL, ABLETON_CC_STEP_PROB, idx);
                    }
                } else if (vis_row == 3) {
                    // Row 3: Velocity Humanization / Deviation (0..6)
                    if (drum_held_step >= 0) {
                        uint8_t s = (uint8_t)drum_held_step;
                        drum_step_vel_dev[s]  = idx;
                        drum_held_step_edited = true;
                        drum_send_step_param(s, ABLETON_CC_STEP_VEL_DEV, idx);
                    } else if (drum_held_pad >= 0) {
                        drum_pad_def_vel_dev[cur_pad] = idx;
                        for (uint8_t s = 0; s < DRUM_SEQ_STEPS; s++) {
                            if (drum_steps_mask & (1UL << s)) drum_step_vel_dev[s] = idx;
                        }
                        drum_send_step_param(DRUM_STEP_SELECT_ALL, ABLETON_CC_STEP_VEL_DEV, idx);
                    }
                } else if (vis_row == 4) {
                    // Row 4: Selected Drum Pad Volume (0=MUTE .. 5=0dB .. 6=+3dB)
                    drum_pad_vol[cur_pad] = idx;
                    midi_send_cc(&midi_device, ABLETON_MIDI_CH, ABLETON_CC_DRUM_VOL, idx);
                }
            }
        }
        return false;
    }

    // UJAM Mode: rightmost 3 columns (x=0..2), excluding RISKY (r=0,c=0) and RND0/RND1 (r=1,c=1..2)
    // Physically right-side-up (r=4 TOP .. r=0 BOTTOM):
    //   r=4 (TOP):    PHR1 [NORM] (c=2), PHR2 (c=1), ADD1 [EXT+] (c=0)
    //   r=3:          PHR3 [CC80] (c=2), PHR4 (c=1), ADD2 [EXT-] (c=0)
    //   r=2:          PHR5 [CC81] (c=2), PHR6 [9] (c=1), ADD3 [GEN+] (c=0)
    //   r=1:          RND1 (c=2), RND0 (c=1), ADD4 [GEN-] (c=0)
    //   r=0 (BOTTOM): STOP [BANK] (c=2), END [13] (c=1), RISKY (c=0)
    if (LOWER_OCTAVE_MODE && record->event.key.col < 3 &&
        !(record->event.key.row == 0 && record->event.key.col == 0) &&
        !(record->event.key.row == 1 && (record->event.key.col == 1 || record->event.key.col == 2))) {
        uint8_t r = record->event.key.row;
        uint8_t c = record->event.key.col;

        if (record->event.pressed) {
            // RISKY + PHR1 (r=4, c=2): Temporarily switch to Normal right-hand controls until next RISKY press
            if (risky_mode && r == 4 && c == 2) {
                stop_all_ujam_keys();
                ujam_normal_override = true;
                LOWER_OCTAVE_MODE    = false;
                layer_off(1);
                risky_mode           = false;
                update_next_chords();
                update_next_chord_leds();
                return false;
            }
            // RISKY + PHR3 (r=3, c=2): Toggle UJAM custom CC 80 (0/127)
            if (risky_mode && r == 3 && c == 2) {
                ujam_cc_toggles[0] = !ujam_cc_toggles[0];
                midi_send_cc(&midi_device, midi_config.channel, MIDI_CC_UJAM_1, ujam_cc_toggles[0] ? 127 : 0);
                update_next_chord_leds();
                return false;
            }
            // RISKY + PHR5 (r=2, c=2): Toggle UJAM custom CC 81 (0/127)
            if (risky_mode && r == 2 && c == 2) {
                ujam_cc_toggles[1] = !ujam_cc_toggles[1];
                midi_send_cc(&midi_device, midi_config.channel, MIDI_CC_UJAM_2, ujam_cc_toggles[1] ? 127 : 0);
                update_next_chord_leds();
                return false;
            }
            // RISKY + STOP (r=0, c=2): Toggle Style (48..59) vs Common (36..47) keyswitch bank
            if (risky_mode && r == 0 && c == 2) {
                stop_all_ujam_keys();
                ujam_common_bank = !ujam_common_bank;
                update_next_chord_leds();
                return false;
            }
            // Columns c=0 & c=1 while holding RISKY match Normal mode 100%:
            if (risky_mode && c == 0) {
                if (r == 1) {  // GEN - (same as SUS2)
                    if (current_system > 0) {
                        current_system--;
                        prev_chord_index   = 0;
                        last_chord_index   = 1;
                        risky_chord_played = false;
                    }
                    update_next_chords();
                    update_next_chord_leds();
                    return false;
                } else if (r == 2) {  // GEN + (same as SUS4)
                    if (current_system < 5) {
                        current_system++;
                        prev_chord_index   = 0;
                        last_chord_index   = 1;
                        risky_chord_played = false;
                    }
                    update_next_chords();
                    update_next_chord_leds();
                    return false;
                } else if (r == 3) {  // EXT - (same as OCT-)
                    extra_octaves = (extra_octaves - 1 < 0) ? 0 : extra_octaves - 1;
                    update_next_chord_leds();
                    return false;
                } else if (r == 4) {  // EXT + (same as OCT+)
                    extra_octaves = (extra_octaves + 1 > 3) ? 3 : extra_octaves + 1;
                    update_next_chord_leds();
                    return false;
                }
            }
            if (risky_mode && c == 1 && (r == 2 || r == 0)) {
                // 9th (r=2) / 13th (r=0) chord extension toggles (same keys as 3 / 7 in Normal mode)
                uint8_t ext_idx = (r == 2) ? 0 : 2;
                ext_toggle_states[ext_idx] = !ext_toggle_states[ext_idx];
                midi_send_cc(&midi_device, midi_config.channel, MIDI_CC_EXT_9TH + ext_idx, ext_toggle_states[ext_idx] ? 127 : 0);
                update_next_chord_leds();
                if (chord_button_held) {
                    play_current_chord_variation(record);
                }
                return false;
            }
            uint8_t base_note = UJAM_STYLE_NOTES[r][c];
            if (base_note != 0) {
                uint8_t note = ujam_common_bank ? (uint8_t)(base_note - 12) : base_note;
                ujam_held_notes[r][c] = note;
                midi_send_noteon(&midi_device, 0, note, 127);
            }
        } else {
            uint8_t note = ujam_held_notes[r][c];
            if (note != 0) {
                midi_send_noteoff(&midi_device, 0, note, 0);
                ujam_held_notes[r][c] = 0;
            }
        }
        return false;
    }

    if (keycode >= MI_B1 && keycode <= MI_G4) {
        chord_map_kind_t map_kind = get_active_chord_map();
        if (record->event.pressed && map_kind != CHORD_MAP_NONE) {
            uint8_t y = record->event.key.row;
            uint8_t x = record->event.key.col;
            uint8_t chord_index = chord_grid[y][x];
            
            // Check for free diatonic chords if main chord grid is empty
            if (chord_index == 0 && ENABLE_FREE_DIATONIC_CHORDS) {
                uint8_t adjusted_note = relativeNotes[y][x];
                if (map_kind == CHORD_MAP_MAJOR) {
                    chord_index = get_diatonic_chord_index(adjusted_note);
                } else if (map_kind == CHORD_MAP_MINOR) {
                    chord_index = get_diatonic_minor_chord_index(adjusted_note);
                } else if (map_kind == CHORD_MAP_MARKOV) {
                    int8_t mmode = markov_mode_from_scale_mask(current_scale_mask);
                    if (mmode >= 0) {
                        chord_index = get_diatonic_markov_chord_index(get_active_markov_genre(), (uint8_t)mmode, adjusted_note);
                    }
                }
            }
            
            if (chord_index != 0) { // If a valid chord index is found
                if (chord_index != last_chord_index) {
                    prev_chord_index = last_chord_index;
                    last_chord_index = chord_index;
                }
                
                // Check if this is a risky chord (Major/Markov: >7, Minor Mugglin: >9)
                bool is_risky_chord = (map_kind == CHORD_MAP_MINOR) ? (chord_index > MINOR_SAFE_MAX) : (chord_index > 7);
                
                if (is_risky_chord) {
                    risky_chord_played = true;
                } else if (risky_chord_played) {
                    // If we're playing a safe chord after a risky one, reset
                    risky_chord_played = false;
                    risky_mode = false;
                }
                
                xprintf("Chord played: %d, Risky: %d\n", last_chord_index, risky_chord_played);
                
                // Update chord progression system after chord change
                update_next_chords();
                update_next_chord_leds();
            }
        }
        
        return process_midi_messages(keycode, record);
    }

    switch (keycode) {
        case MIDI_CC_UP:
            if (record->event.pressed) {
                midi_cc_up(midi_device);
            }
            return false;
        case MIDI_CC_DOWN:
            if (record->event.pressed) {
                midi_cc_down(midi_device);
            }
            return false;
        
        case TOGGLE_1:case TOGGLE_4:case TOGGLE_5:
        case TOGGLE_2:case TOGGLE_6:case TOGGLE_7:
        case TOGGLE_3:case TOGGLE_8:case TOGGLE_9:case TOGGLE_10:
            if (record->event.pressed) {
                if (risky_mode && keycode >= TOGGLE_8 && keycode <= TOGGLE_10) {
                    // RISKY + 3rd/5th/7th toggles 9th/11th/13th upper chord extensions
                    uint8_t ext_idx = keycode - TOGGLE_8;  // 0=9th, 1=11th, 2=13th
                    ext_toggle_states[ext_idx] = !ext_toggle_states[ext_idx];
                    midi_send_cc(&midi_device, midi_config.channel, MIDI_CC_EXT_9TH + ext_idx, ext_toggle_states[ext_idx] ? 127 : 0);
                    update_next_chord_leds();
                } else {
                    uint8_t index = keycode - TOGGLE_1;
                    toggle_states[index] = !toggle_states[index];
                    midi_send_cc(&midi_device, midi_config.channel, MIDI_CC_TOGGLE_1 + index, toggle_states[index] ? 127 : 0);
                    update_next_chord_leds();
                }
                if (chord_button_held) {
                    play_current_chord_variation(record);
                }
            }
            return false;
        case RISKY_CHORDS_ENABLE:
            if (record->event.pressed) {
                if (current_mode == MODE_UJAM && ujam_normal_override) {
                    // Return to UJAM special keys on next RISKY press
                    stop_all_held_chords();
                    ujam_normal_override = false;
                    LOWER_OCTAVE_MODE    = true;
                    layer_on(1);
                    risky_mode           = false;
                    update_next_chords();
                    update_next_chord_leds();
                    return false;
                }
                if (current_mode == MODE_GENERIC_INST && generic_normal_override) {
                    // Return to Generic Instrument CC keys on next RISKY press
                    stop_all_held_chords();
                    generic_normal_override = false;
                    risky_mode              = false;
                    update_next_chords();
                    update_next_chord_leds();
                    return false;
                }
                risky_mode = true;
                update_next_chords();
                update_next_chord_leds();
            } else {
                if (!risky_chord_played) {
                    risky_mode = false;
                    update_next_chords();
                    update_next_chord_leds();
                }
            }
            return false;
        case SUS2_ENABLE:
    if (record->event.pressed) {
        if (risky_mode) {
            // Genre / System down (decrease current_system)
            if (current_system > 0) {
                current_system--;
                prev_chord_index   = 0;
                last_chord_index   = 1;
                risky_chord_played = false;
            }
            update_next_chords();
            update_next_chord_leds();
        } else {
            sus2_button_held = true;
            // Only activate sus2 if sus4 isn't held (sus4 takes priority)
            if (!sus4_button_held) {
                if (chord_button_held) {
                    // First, send note-off for all currently playing notes
                    struct ChordState *current_chord = &chord_states[current_chord_keycode - MI_B1];
                    for (int i = 0; i < current_chord->note_count; i++) {
                        midi_send_noteoff(&midi_device, 0, current_chord->notes[i], 0);
                    }
                    current_chord->note_count = 0;
                }
                sus2_active = true;
                sus4_active = false;
                play_current_chord_variation(record);
            }
        }
    } else {  // Button released
        if (!risky_mode) {
            sus2_button_held = false;
            sus2_active = false;
            
            if (chord_button_held) {  // Only play new variation if chord is still held
                // First, send note-off for all currently playing notes
                struct ChordState *current_chord = &chord_states[current_chord_keycode - MI_B1];
                for (int i = 0; i < current_chord->note_count; i++) {
                    midi_send_noteoff(&midi_device, 0, current_chord->notes[i], 0);
                }
                current_chord->note_count = 0;
                
                if (sus4_button_held) {
                    // If sus4 is held, switch to sus4 variation
                    sus4_active = true;
                    play_current_chord_variation(record);
                } else {
                    // Switch back to normal version
                    play_current_chord_variation(record);
                }
            }
        }
    }
    return false;

case SUS4_ENABLE:
    if (record->event.pressed) {
        if (risky_mode) {
            // Genre / System up (increase current_system)
            if (current_system < 5) {
                current_system++;
                prev_chord_index   = 0;
                last_chord_index   = 1;
                risky_chord_played = false;
            }
            update_next_chords();
            update_next_chord_leds();
        } else {
            sus4_button_held = true;
            if (chord_button_held) {
                // First, send note-off for all currently playing notes
                struct ChordState *current_chord = &chord_states[current_chord_keycode - MI_B1];
                for (int i = 0; i < current_chord->note_count; i++) {
                    midi_send_noteoff(&midi_device, 0, current_chord->notes[i], 0);
                }
                current_chord->note_count = 0;
            }
            // sus4 always takes priority over sus2
            sus4_active = true;
            sus2_active = false;
            play_current_chord_variation(record);
        }
    } else {  // Button released
        if (!risky_mode) {
            sus4_button_held = false;
            sus4_active = false;
            
            if (chord_button_held) {  // Only play new variation if chord is still held
                // First, send note-off for all currently playing notes
                struct ChordState *current_chord = &chord_states[current_chord_keycode - MI_B1];
                for (int i = 0; i < current_chord->note_count; i++) {
                    midi_send_noteoff(&midi_device, 0, current_chord->notes[i], 0);
                }
                current_chord->note_count = 0;
                
                if (sus2_button_held) {
                    // If sus2 is held, switch to sus2 variation
                    sus2_active = true;
                    play_current_chord_variation(record);
                } else {
                    // Switch back to normal version
                    play_current_chord_variation(record);
                }
            }
        }
    }
    return false;
        case KEY_CENTER_UP:
            if (record->event.pressed) {
                if (risky_mode) {
                    key_up_mod_held = true;
                    if (key_down_mod_held) {
                        key_mod_combo_fired = true;
                        cycle_scale_family();
                    }
                } else {
                    scale_combo_streak = 0;
                    setKeyLEDs((uint8_t)(key_signature + 1));
                }
            } else {
                if (key_up_mod_held) {
                    key_up_mod_held = false;
                    if (!key_mod_combo_fired) {
                        shift_relative_mode(+1);
                    }
                    if (!key_down_mod_held) {
                        key_mod_combo_fired = false;
                    }
                }
            }
            return false;
        case KEY_CENTER_DOWN:
            if (record->event.pressed) {
                if (risky_mode) {
                    key_down_mod_held = true;
                    if (key_up_mod_held) {
                        key_mod_combo_fired = true;
                        cycle_scale_family();
                    }
                } else {
                    scale_combo_streak = 0;
                    setKeyLEDs((uint8_t)(key_signature - 1));
                }
            } else {
                if (key_down_mod_held) {
                    key_down_mod_held = false;
                    if (!key_mod_combo_fired) {
                        shift_relative_mode(-1);
                    }
                    if (!key_up_mod_held) {
                        key_mod_combo_fired = false;
                    }
                }
            }
            return false;
        case OCTAVE_UP:
            if (record->event.pressed) {
                if (risky_mode) {
                    extra_octaves = (extra_octaves + 1 > 3) ? 3 : extra_octaves + 1;
                } else {
                    octave = (octave + 1) % 10;
                    midi_config.transpose = (octave - 3) * 12;
                }
                update_next_chord_leds();
            }
            return false;
        case OCTAVE_DOWN:
            if (record->event.pressed) {
                if (risky_mode) {
                    extra_octaves = (extra_octaves - 1 < 0) ? 0 : extra_octaves - 1;
                } else {
                    octave = (octave - 1 + 10) % 10;
                    midi_config.transpose = (octave - 3) * 12;
                }
                update_next_chord_leds();
            }
            return false;
        case RANDOM_CC_0:
            {
                uint8_t random_value = rand() & 0x7F;  // 0-127
                uint8_t cc_offset = risky_mode ? 4 : 0;
                if (record->event.pressed) {
                    midi_send_cc(&midi_device, 0, MIDI_CC_RANDOM_0_DOWN + cc_offset, random_value);
                } else {
                    midi_send_cc(&midi_device, 0, MIDI_CC_RANDOM_0_UP + cc_offset, random_value);
                }
            }
            return false;
        case RANDOM_CC_1:
            {
                uint8_t random_value = rand() & 0x7F;  // 0-127
                uint8_t cc_offset = risky_mode ? 4 : 0;
                if (record->event.pressed) {
                    midi_send_cc(&midi_device, 0, MIDI_CC_RANDOM_1_DOWN + cc_offset, random_value);
                } else {
                    midi_send_cc(&midi_device, 0, MIDI_CC_RANDOM_1_UP + cc_offset, random_value);
                }
            }
            return false;
        default:
            return true;
    }
}



bool rgb_matrix_indicators_advanced_user(uint8_t led_min, uint8_t led_max) {
    
    update_next_chord_leds();
   
   

    return false;
}