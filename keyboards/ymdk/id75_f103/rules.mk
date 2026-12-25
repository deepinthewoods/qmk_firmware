# Configure for 128 KB Flash (STM32F103CBT6 / APM32F103CBT6) with 16 KB uf2boot -> 112 KB usable
MCU_LDSCRIPT = STM32F103xB

# Wildcard to allow APM32F103CBT6 clone MCU
DFU_SUFFIX_ARGS = -p FFFF -v FFFF

# Core features for musical controller (other features configured in keyboard.json)
MIDI_ENABLE = yes
MIDI_ADVANCED = yes
LTO_ENABLE = yes
