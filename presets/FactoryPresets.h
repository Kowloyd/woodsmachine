#pragma once
#include "PresetText.h"
namespace wwx
{
struct FactoryPreset { const char* name; const char* category; const char* recipe; };
const std::vector<FactoryPreset>& factoryPresets();
/// The browser categories: nine general ones and three for extreme sounds, in display order.
const std::vector<std::string>& presetCategories();
PresetData loadFactoryPreset (size_t index);
}
