# GUI

1200 x 820 canvas, scaled as a whole from 50 % to 150 % (Settings or the window corner). Nine pages, built on first use.

- `Controls.*`: `Knob`, `Bar`, `Choice`, `Toggle` are created from a registry index and attached to the host parameter. A control without a DSP parameter cannot be built, and a test checks that every parameter has a control.
- `Panel`: titled frame with automatic grid layout. `Pages.cpp` is mostly lists of parameters.
- `Displays.*`: meters, spectrogram, bore drawing, routing diagram, LFO and envelope graphs, modulation lines. They read `Telemetry` atomics or parameters.
- `PresetBrowser`, `SequencerGrid`: work through `PresetManager` and `WoodwindsProcessor::editExtra`.
- `Style.*`: colours and drawing. Everything is drawn in code; there are no image files.

The GUI never touches DSP objects. Parameters travel as atomics, patterns and curves through `RtExchange`, and page and scale are stored apart from the sound.

Gestures: right-click for MIDI Learn, reset and modulation; double-click for the default; labels show the value while a knob is touched; click the star to mark a favorite.
