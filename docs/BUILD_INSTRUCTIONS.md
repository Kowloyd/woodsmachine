# Build instructions

Requirements everywhere: CMake 3.22 or newer, Git, and an internet connection on the first configure (JUCE 8.0.15 is downloaded).
To build offline, pass `-DWWX_JUCE_PATH=/path/to/JUCE`.

## Windows (Visual Studio 2022)

Install the "Desktop development with C++" workload, then in a terminal:

```
cmake --preset windows-x64
cmake --build --preset windows-x64 --parallel
```

Or open `build/windows-x64/WoodwindsExperimental.sln` after the first command. The C++ runtime is linked statically, so users need no redistributable.
Copy `Woodwinds Experimental.vst3` to `C:\Program Files\Common Files\VST3`.

## macOS (Xcode 15 or newer)

```
cmake --preset macos-universal     # or macos-arm64 / macos-x64
cmake --build --preset macos-universal --parallel
```

Xcode project: `build/macos-universal/WoodwindsExperimental.xcodeproj`. Install to `~/Library/Audio/Plug-Ins/VST3` and `~/Library/Audio/Plug-Ins/Components`.
Check the Audio Unit with `auval -v aumu Wdx1 Wwxp`. For distribution, sign with a Developer ID and notarize; local builds are only ad-hoc signed.

## Linux (Ubuntu 24.04 shown)

```
sudo apt install build-essential ninja-build libasound2-dev libfreetype-dev libfontconfig1-dev libx11-dev \
  libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev
cmake --preset linux-x64
cmake --build --preset linux-x64 --parallel
```

Install the `.vst3` folder to `~/.vst3`.

## Results and options

Artifacts are under `build/<preset>/plugin/WoodwindsExperimental_artefacts/Release` (`VST3`, `AU`, `Standalone`).

| Option | Default | Meaning |
|---|---|---|
| `WWX_BUILD_PLUGIN` | ON | OFF builds only the DSP core and its tests, without JUCE |
| `WWX_BUILD_TESTS` | ON | Tests, benchmark and offline renderer |
| `WWX_COPY_PLUGIN` | OFF | Installs into your user plugin folder after building |
| `WWX_SANITIZE` | OFF | Address and undefined-behaviour sanitizers |
| `WWX_MINIMAL_X11` | OFF | Linux containers without optional X11/ALSA headers. The Standalone then has no ALSA output |

## GitHub Actions

`windows.yml`, `macos.yml` and `linux.yml` are started by hand from the Actions tab (Run workflow); pushing does not start a build. Each builds, runs the tests and uploads the plugins; macOS also runs `auval`.

## Offline tools

`build/<preset>/tests/wwx_render "French Oboe" out.wav 8 60 67` renders a preset; run it with no arguments for the preset list. `wwx_bench` prints the CPU profile.
