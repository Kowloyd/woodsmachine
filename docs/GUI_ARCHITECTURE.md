# GUI

1200 x 820 canvas, scaled as a whole from 50 % to 150 % (Settings or the window corner). Nine pages, built on first use.

- `Controls.*`: `Knob`, `Bar`, `Choice`, `Toggle` are created from a registry index and attached to the host parameter. A control without a DSP parameter cannot be built, and a test checks that every parameter has a control.
- `Panel`: titled frame with automatic grid layout. `Pages.cpp` is mostly lists of parameters.
- `Displays.*`: meters, spectrogram, bore drawing, routing diagram, LFO and envelope graphs, modulation lines. They read `Telemetry` atomics or parameters.
- `PresetBrowser`, `SequencerGrid`: work through `PresetManager` and `WoodwindsProcessor::editExtra`.
- `Style.*`: colours and drawing. Everything is drawn in code; there are no image files.

The GUI never touches DSP objects. Parameters travel as atomics, patterns and curves through `RtExchange`, and page and scale are stored apart from the sound.

## Randomize

*Randomize* varies the sound within musical limits. *Random All* changes everything, including modulation, tuning and voice mode; only technical settings (MIDI, MPE, quality, latency, clock) stay. The header button randomizes just the open page. *Amount* sets how far values move. *Undo* steps back through the last 30 results.
Each result is rendered silently first (`presets/Randomizer.cpp`): silent ones are redrawn and the master volume is trimmed.

Gestures: right-click for MIDI Learn, reset and modulation; double-click for the default; labels show the value while a knob is touched; click the star to mark a favorite.
