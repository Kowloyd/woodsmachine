#pragma once
#include "PresetText.h"
namespace wwx
{
struct FactoryPreset { const char* name; const char* category; const char* recipe; };
const std::vector<FactoryPreset>& factoryPresets();
/// The nine browser categories, in display order.
const std::vector<std::string>& presetCategories();
PresetData loadFactoryPreset (size_t index);
}
