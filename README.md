![MIDI-MON FIELD](assets/banner.png)

# MIDI-MON FIELD v1.0

A silent MIDI note monitor and chord reference synth engine for the Teenage Engineering OP-1 Field, using [open-field](https://github.com/LaP0573/open-field). Based on development version 0.10 SCORE. Firmware profile: OP-1 Field 1.7.3. Pack name `midimon`, internal version 11, level 9.

## Features

- Keyboard view with 25, 49, 61 or 88 keys; yellow white-key highlights and red black-key highlights.
- Score view with treble and bass staves (pitch display, not rhythmic notation).
- Note-event monitor with pitch, velocity and timestamps.
- 54 chord types across 12 roots (648 root/type combinations), with inversions and a chord reference library. Ambiguous pitch-class sets can have more than one valid chord name; bass-root matches have priority.
- Optional `midimon-poly` sequencer for pre-voice note capture while the MIDI-MON engine page is visible.
- Silent engine: no sound generation, raw MIDI CC monitor, BLE bridge or global MIDI routing.

## Controls

Select `midi mon` in the synth engine list. The second encoder selects KEYBOARD / SCORE / MON. T1 opens keyboard, T2 opens monitor. First encoder selects keyboard zoom; third selects octave; fourth selects live/library. In keyboard live mode, SHIFT + first encoder scrolls smaller keyboard views. In library mode SHIFT + first/second/third encoder selects root/type/inversion. To capture notes before the synth voice allocation, select `midimon-poly` in the synth sequencer list and activate the sequencer.

## Build and install

Requires the open-field checkout, Python and the compatible Blackfin toolchain configured for `profiles/op1f-1.7.3.json`.

From the open-field directory in PowerShell, with this repository cloned alongside it or inside it:

```powershell
powershell -ExecutionPolicy Bypass -File .\midimon-field\build.ps1 -OpenField .
```

Adjust the script path to match the clone location. The script copies source/recipe to `examples/midimon`, generates the card, runs `build3` and checks `out/midimon-v1.0.pack`. Install the checked pack using the open-field installer. The test header under `tests/` is never copied into the target build.

## Host tests

```sh
g++ -std=c++11 -O2 -Wall -Werror -Wno-unused-variable -Itests tests/test.cpp -o test
./test
```

These host tests use SDK test doubles and are not a Blackfin build or hardware validation. Source release preparation passed host tests; target validation requires the actual open-field toolchain.
