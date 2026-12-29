// Versioned JSON serialisation shared by presets and host sessions.
#pragma once
#include "PresetText.h"
#include <juce_core/juce_core.h>
namespace wwx::io
{
inline constexpr int kFormatVersion = 2; ///< see docs/PRESET_FORMAT.md for the change list
juce::var toVar (const PresetData&);
/// Accepts every older version. Missing parameters keep their defaults; unknown ones are ignored so newer files still open.
bool fromVar (const juce::var&, PresetData&, juce::String& error);
}
