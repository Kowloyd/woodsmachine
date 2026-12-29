#pragma once
#include "Common.h"
#include <string>
#include <string_view>
namespace wwx
{
using TuningTable = std::array<double, 128>; ///< Hz per MIDI note
/// Built-in systems, in the order of the "Tuning System" parameter (index 10 = custom, handled by the caller).
TuningTable builtInTuning (int system) noexcept;
/// Parses Scala .scl (and optionally .kbm) text. Returns false and fills `error` on malformed input.
bool parseScala (std::string_view scl, std::string_view kbm, TuningTable& out, std::string& error);
/// Frequency at a fractional note number (geometric interpolation between table entries).
double noteFrequency (const TuningTable& t, double note) noexcept;
}
