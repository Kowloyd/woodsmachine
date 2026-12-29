# Third-party licenses

| Component | Use | License |
|---|---|---|
| JUCE 8.0.15 | Plugin wrapper and GUI, downloaded at build time | AGPLv3 or commercial JUCE license |
| VST3 SDK (inside JUCE) | VST3 format | MIT |
| AudioUnitSDK (inside JUCE) | AU format | Apache 2.0 |

JUCE contains further components; see `LICENSE.md` in its repository.

**Before you distribute the plugin**, choose one: release it under AGPLv3 with source code, or obtain a commercial JUCE license. Check the current terms at juce.com. This is not legal advice.

The DSP core, presets, artwork and tests are original to this project and have no dependencies. The pink-noise filter coefficients follow Paul Kellet's widely published economy filter; the reed and flute structures follow the published waveguide literature (Smith, Cook, Verge, Scavone).

VST is a trademark of Steinberg Media Technologies GmbH.
