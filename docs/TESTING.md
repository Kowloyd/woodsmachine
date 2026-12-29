# Testing

`ctest` runs five groups: `dsp`, `synth`, `preset`, `stress` (executable `wwx_tests <group or test name>`) and `wwx_plugin`, which loads the processor and editor. On Linux the last one needs a display (`xvfb-run -a ctest`).

| Area | Checked |
|---|---|
| Physical models | Pitch within 4 cents and level for all 16 instruments at four pitches; registers; multiphonics; distance to target spectra; fp, sfz, crescendo and swell contours; glissandos; tremolo tuning; random parameters |
| Air, generators, spectral | Every mode sounds alone; tuning; transparency; freeze, pitch, morph; random parameters |
| Modulation, sequencer | Polarity, curves, smoothing, summing; one-sample timing; Euclid; reproducible generation |
| MIDI and voices | Offsets, overlapping notes, sustain, stealing, mono, unison, glide, MPE, MIDI clock, panic |
| Whole synth | All engine combinations in all routings; 44.1 to 192 kHz; exact latency alignment; separate outputs |
| Stress | 16 voices with everything on at 48 and 192 kHz; no allocation in the callback; random automation; a 145 s session |
| Presets | All 141 parse, sound, stay below full scale and differ audibly in spectrum from each other |
| Plugin | Buses, mono, double precision, oversized blocks, session round trip, damaged and old files, preset management, MIDI Learn, all pages |

Regression tests are marked in the source, for example duplicate destination names that sent a modulation to the wrong parameter after reload.

## Last run

Windows x64 (Visual Studio 2022, GitHub Actions): all five groups pass. Linux x64: 60 of 60 with GCC 13, 58 before the randomizer with Clang; plugin tests pass; Steinberg VST3 validator 47 of 47; sanitizers clean for `dsp`, `synth`, `preset` and two stress tests.

## Known limits

- macOS builds, AU validation and real DAWs have not been tried yet.
- Realism has been measured (pitch, spectrum, level), not judged by a listener. Expect to refine tone and presets by ear.
- 16 voices with every generator and effect at 96 kHz or more exceed one core of the test machine.
- Generators in engine D have their own level and pan but share the engine's output bus.
- A tone-hole network is approximated by one junction and a cut-off filter; see PHYSICAL_MODELING.md.
- Oversampled effects add 2 to 3 samples that are not reported to the host.
