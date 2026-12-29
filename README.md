# WOODWINDS – EXPERIMENTAL

Hybrid woodwind synthesizer: VST3, Audio Unit and Standalone for macOS (ARM64, x64), Windows x64 and Linux x64.
C++20, JUCE 8, CMake. The sound engine in `core/` is plain standard C++ and knows nothing about JUCE or the operating system.

## Quick start

```
cmake --preset linux-x64          # or windows-x64 / macos-universal
cmake --build --preset linux-x64 --parallel
ctest --preset linux-x64
```

CMake downloads JUCE 8.0.15 on first use. Details: [BUILD_INSTRUCTIONS.md](docs/BUILD_INSTRUCTIONS.md).

To get all three platforms without owning the machines, open the repository's **Actions** tab, pick Windows, macOS or Linux and press
**Run workflow**. Each run builds, tests and attaches the plugins as downloadable artifacts. Nothing builds automatically on push.

![Main page](media/gui-main.png)

Sound examples are in `media/`; a prebuilt Linux VST3 (Ubuntu 24.04 or newer) is in `dist/linux-x64/`.

## What is in it

- **A Physical**: 16 instruments with air-jet, single-reed and double-reed exciters on cylindrical and conical bores, 22 articulations.
- **B Air**: breath, turbulence, jet, reed-instability, wind and grain generators, 8 modes.
- **C Spectral**: per-voice STFT with freeze, stretch, pitch, formant, warp, partial processing, feedback and instrument morphing.
- **D Experimental**: 8 generators plus an 8-partial multiphonic generator.
- 16 voices, MPE, 5 engine routings, 32-slot modulation matrix, 4 LFOs, 4 envelopes, 32-step sequencer with Generative Wind, 8 effects, 141 factory presets.

## Status

| Item | State |
|---|---|
| Linux x64 VST3 and Standalone | Built with GCC 13; Steinberg validator 47 of 47 |
| DSP core and presets | 60 tests pass with GCC 13 and Clang; address and undefined-behaviour sanitizers clean (stress group run in part) |
| Plugin and editor | In-process tests pass; every one of the 643 parameters has a working control |
| Windows x64 VST3 and Standalone | Built with Visual Studio 2022 on GitHub Actions; all test groups pass |
| macOS (VST3, AU, Standalone) | **Configured, not yet compiled.** Run the macOS workflow to verify |
| Use inside a DAW | **Not yet tested** |

Known limits are listed in [TESTING.md](docs/TESTING.md#known-limits).

## Documents

[Build](docs/BUILD_INSTRUCTIONS.md) · [Cross-platform](docs/CROSS_PLATFORM.md) · [DSP architecture](docs/DSP_ARCHITECTURE.md) · [Physical modeling](docs/PHYSICAL_MODELING.md) ·
[Spectral engine](docs/SPECTRAL_ENGINE.md) · [Modulation](docs/MODULATION_SYSTEM.md) · [Sequencer](docs/SEQUENCER.md) · [Preset format](docs/PRESET_FORMAT.md) ·
[GUI](docs/GUI_ARCHITECTURE.md) · [Testing](docs/TESTING.md) · [Parameters](docs/PARAMETERS.md) · [Licenses](docs/THIRD_PARTY_LICENSES.md)
