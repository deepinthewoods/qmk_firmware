# Idobao × YMDK ID75 — STM32F103CBT6 / APM32F103CBT6 Build (`ymdk/id75_f103`)

This target builds the **full 20-mode musical controller keymap** (shared directly with `keyboards/ymdk/id75/keymaps/deepinthewoods/` — zero duplicated C code) for the **128 KB ARM Cortex-M3** revision of the YMDK / Idobao ID75 PCB (**APM32F103CBT6** / **STM32F103CBT6**).

> **Note:** Your other board (`ymdk/id75`) uses an **RP2040** (2 MB Flash / 264 KB RAM). Keep using `ymdk/id75:deepinthewoods` for the RP2040 PCB and `ymdk/id75_f103:deepinthewoods` for the 128 KB F103 PCB.

---

## Verified Memory Usage (All 20 Modes + Full 2nd-Order Markov)

| Resource | F103 (`ymdk/id75_f103`) | F103 Capacity | Headroom | RP2040 (`ymdk/id75`) |
|---|---|---|---|---|
| **Flash** | **96,972 B (94.7 KB)** | 114,688 B (112.0 KB after 16 KB `uf2boot`) | **17.3 KB** (~15.3 KB before 2 KB top-of-Flash EEPROM) | 139,512 B (136.2 KB) / 2,048 KB |
| **RAM** | **15,208 B (14.85 KB)** *(incl. 3 KB stacks + 2.36 KB PWM DMA + 1.03 KB wear-leveling)* | 20,480 B (20.0 KB; `_board_magic_reg` at 16 KB) | **5.15 KB total** (**1,176 B below** the 16 KB bootloader magic register) | ~17.5 KB / 264 KB |

### Markov Table Breakdown (with `ID75_COMPACT_MARKOV`)
- `MARKOV_BIGRAMS`: `23,275 B` *(packed from `39,900 B`)*
- `MARKOV_ORDER1`: `2,800 B` *(packed from `5,600 B`)*
- `MARKOV_RISKY_FROM_SAFE`: `1,120 B` *(packed from `2,240 B`)*
- `MARKOV_CHORDS`: `1,120 B`

---

## Modifications Made vs. the RP2040 Build

All modifications live in `keyboards/ymdk/id75_f103/` and a compile-time `#ifdef ID75_COMPACT_MARKOV` guard in `markov_chord_maps.h` — the RP2040 build is completely untouched:

1. **1-Byte Packed Markov Transitions (`#define ID75_COMPACT_MARKOV`)**
   - Packs each transition from 2 bytes (`uint8_t state` + `uint8_t prob`) into 1 byte: **5 bits** for chord state (`0..19`) + **3 bits** for LED probability shading (`70..255` in 8 steps).
   - Saves **20,545 B (~20.1 KB) of Flash** while keeping **100% of all 4 genres (Pop, Rock, Jazz, Classical), all 7 modal scales, and all 3,325 2nd-order bigrams**.
2. **Trimmed Unused QMK Features & Stock RGB Animations**
   - Disabled `CONSOLE_ENABLE`, `COMMAND_ENABLE`, `MOUSEKEY_ENABLE`, `EXTRAKEY_ENABLE`, `NKRO_ENABLE`, and all 43 stock QMK RGB Matrix animations (since the keymap drives all 89 LEDs directly across all 20 modes).
   - Frees ~15–20 KB Flash **and** keeps total USB endpoints to 4 (`EP0` + Keyboard HID + Raw HID + USB MIDI), avoiding STM32F103's 8-endpoint / 512 B USB PMA RAM limits.
3. **Link-Time Optimization (`LTO_ENABLE = yes`)**
   - Enabled in `rules.mk` to eliminate dead code across QMK/ChibiOS and keep `.text` at 62.3 KB.
4. **Hardware Config Restored from Upstream F103 Definition**
   - `STM32F103` (`MCU_LDSCRIPT = STM32F103xB`, `uf2boot`, `DFU_SUFFIX_ARGS = -p FFFF -v FFFF` for APM32 compatibility), `STM32_HSECLK = 16000000`, PWM TIM4 DMA on `B9` for 89 WS2812 LEDs, `RGB_MATRIX_MAXIMUM_BRIGHTNESS = 128`, VID `0x594D` / PID `0x0075`.

---

## Limitations & Hardware Notes

- **Requires the 128 KB (`CB`) chip:** Will **not** fit on a 64 KB `STM32F103C8` / `APM32F103C8` PCB (which only has 48 KB usable Flash after `uf2boot`).
- **Per-key RGB LEDs may need soldering:** Some YMDK F103 ID75 listings ship with only the 14 bottom underglow LEDs pre-soldered and empty pads for the 75 switch LEDs (*"3528 WS2812s Reversed RGB LED — you can add on yourself"*). If your PCB doesn't have per-key LEDs populated, you'll need to solder 75× 3528 reversed WS2812s to see the per-key musical guides.
- **Markov LED shading uses 8 brightness steps instead of 255:** Visually indistinguishable on WS2812 LEDs at 128 max brightness; chord logic, genres, and 2nd-order transitions are 100% identical to RP2040.
- **No VIA / Console / Mousekey / Media Keys / NKRO:** Disabled to preserve Flash, RAM, and STM32F103 USB PMA endpoints (USB MIDI + Raw HID + standard 6KRO keyboard HID all remain active).
- **Tighter headroom for future features:** ~15 KB Flash and ~1.1 KB static RAM below `_board_magic_reg` remain. Large new lookup tables or big global arrays could push the F103 over limit even if they easily fit on RP2040 (if that ever happens, disabling `MARKOV_BIGRAMS` alone frees another ~23 KB Flash on F103).
- **Max LED brightness capped at `128 / 255`** (vs `200` on RP2040) to stay within the F103 board's USB power budget.

---

## Building & Flashing (`ymdk_id75_f103_deepinthewoods.uf2`)

### Build (Windows PowerShell / QMK MSYS)
```powershell
$env:MSYSTEM = 'MINGW64'; $env:CHERE_INVOKING = '1'
& 'C:\QMK_MSYS\usr\bin\bash.exe' -lc 'make -j 8 -r -R -f builddefs/build_keyboard.mk -s KEYBOARD=ymdk/id75_f103 KEYMAP=deepinthewoods KEYBOARD_FILESAFE=ymdk_id75_f103 TARGET=ymdk_id75_f103_deepinthewoods INTERMEDIATE_OUTPUT=.build/obj_ymdk_id75_f103_deepinthewoods VERBOSE=false COLOR=true SILENT=false QMK_BIN=qmk'
```
Output firmware file: `ymdk_id75_f103_deepinthewoods.uf2` (copied to the `qmk_firmware` root folder).

### Flashing onto the F103 ID75
1. **First flash (from stock VIA firmware):** Enter `uf2boot` by double-tapping the physical reset button on the back of the PCB (or holding the top-left key while plugging in USB). The board mounts as a USB drive named **`MT.KEY`**.
2. Drag and drop **`ymdk_id75_f103_deepinthewoods.uf2`** onto the `MT.KEY` drive — it reboots automatically into the musical controller firmware.
3. **Subsequent flashes (hands-free):** Because `RAW_ENABLE = yes` is active, you can flash hands-free via Raw HID (same `id75_tool.py flash ymdk_id75_f103_deepinthewoods.uf2` command, which auto-detects both `RPI-RP2` and `MT.KEY`).
