# Preset format

User presets are UTF-8 JSON files with the extension `.wwxpreset`, stored in the user application-data folder under `Woodwinds Experimental/Presets`. Host sessions use the same structure plus `midiLearn` and `gui`.

```json
{
  "format": "woodwinds-experimental-preset",
  "version": 2,
  "name": "French Oboe", "category": "Traditional",
  "params": { "pInst": "Oboe", "pBreath": 0.64, "mm1Dst": "pBody" },
  "steps": [ { "on": true, "note": 0, "vel": 0.8, "gate": 0.6, "prob": 1, "ratchet": 1, "lanes": [0,0,0,0], "lock": "vfCut", "lockValue": 0.5 } ],
  "lfoCurves": [ [ "32 values" ], "4 curves" ],
  "customTuning": [ "128 frequencies in Hz" ]
}
```

Values are in natural units (Hz, ms, dB). Choices are stored by name, and modulation destinations and locks by parameter ID, so lists may be reordered or extended.

## Compatibility rules

- Missing parameters take their default. Unknown ones are ignored. Out-of-range values are clamped.
- Version 1 stored choices as indices; these files still load.
- A damaged session state is ignored and the current sound stays.
- Never rename or reuse a parameter ID. Raise `kFormatVersion` in `StateIO.h` when the meaning of a stored value changes, and convert it in `fromVar`.

## Factory presets

123 recipes in `presets/FactoryPresets.cpp`, written in a compact notation (`PresetText.h`):

`pInst=Oboe pBreath=.8 mod:lfo1>vfCut=.4/bi/smooth.2 seq:0,3,-,7 lane1:-1,1 lock:vfCut@.9,-`

`wwx_balance` prints a level trim for each preset.
