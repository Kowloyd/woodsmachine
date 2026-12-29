# Cross-platform notes

| Platform | Toolchain | Formats | SDKs |
|---|---|---|---|
| Windows x64 | Visual Studio 2022 | VST3, Standalone | Windows 10/11 SDK |
| macOS ARM64, x64, Universal | Xcode 15+, deployment target 11.0 | VST3, AU, Standalone | macOS SDK (contains AudioUnit) |
| Linux x64 | GCC 12+ or Clang 15+ | VST3, Standalone | ALSA, X11, FreeType development packages |

The VST3 SDK ships inside JUCE; nothing has to be downloaded separately.

Each system builds its own binaries. AU needs Apple's SDK, and a Linux or Windows machine cannot produce it; this is why CI uses three runners.

## Where platform code lives

- `core/include/wwx/Platform.h` is the only DSP file with CPU-specific code: flush-to-zero on x86 (SSE) and ARM64, a no-op elsewhere.
- Everything else in `core/` and `presets/` uses the C++20 standard library only.
- `plugin/` goes through JUCE. It contains no `#ifdef` for an operating system.

`-ffast-math` is deliberately not used: the NaN/Inf guards depend on IEEE rules, and the same patch should render alike on every platform. Small last-digit differences between maths libraries remain possible.
