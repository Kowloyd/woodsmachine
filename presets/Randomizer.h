// Randomising of whole patches or single sections, checked by a silent off-line render. No JUCE.
#pragma once
#include "PresetText.h"
namespace wwx
{
enum class RandomScope { Musical, Everything, Physical, Air, Spectral, Experimental, Modulation, Sequencer, Effects };
struct Audition { double loudness = 0, peak = 0; bool finite = true; }; ///< loudest 100 ms RMS and highest peak of a held test note
Audition audition (const PresetData&);
/// Parameters a scope may change. "Everything" leaves out only technical settings (MIDI, MPE, quality, latency, clock source).
bool randomizes (RandomScope, int param) noexcept;
/// amount 0..1. Same input and seed give the same result. Silent results are redrawn; level is trimmed to a playable range.
PresetData randomized (const PresetData&, RandomScope, double amount, std::uint32_t seed);
}
