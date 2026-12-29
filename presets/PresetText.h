// Compact text notation for presets, e.g.
//   "pInst=Oboe pBreath=.8 mod:lfo1>vfCut=.4/bi seq:0,3,7,-,12 lane1:0,.5,1,-.5"
#pragma once
#include "wwx/Synth.h"
#include <string>
#include <string_view>
#include <vector>
namespace wwx
{
struct PresetData { std::string name, category; std::vector<double> values; ExtraState extra; };
/// Starts from defaults and applies the recipe. Unknown ids, choices or values are reported, never skipped silently.
bool parsePreset (std::string_view recipe, PresetData& out, std::string& error);
void resetPreset (PresetData&);
}
