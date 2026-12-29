// Acoustic description of the sixteen modelled instruments and their steady-state spectral profiles.
#pragma once
#include "Common.h"
namespace wwx
{
enum class Excitation { AirJet, SingleReed, DoubleReed };
enum class Bore { Open, ClosedCylinder, Cone };

struct Formant { double hz, gain, q; };

struct InstrumentSpec
{
    const char* name;
    Excitation excitation;
    Bore bore;
    int lowNote, highNote;   ///< usual sounding range (MIDI)
    double boreRadius;       ///< m, mean radius at the main tone holes
    double taper;            ///< effective blowing-point ratio of the equivalent loop (see PHYSICAL_MODELING.md)
    double reedHz, reedQ;    ///< reed resonance
    double reedOffset, reedSlope; ///< reflection table at rest
    double holeCutoff;       ///< tone-hole lattice cut-off (Hz): above it the bore radiates freely
    double noise;            ///< relative breath noise
    double attack;           ///< relative speaking time
    std::array<Formant, 3> body;
    double outGain;
};

const InstrumentSpec& instrument (int index) noexcept;

/// "Natural tone" stage: a level-dependent reed/jet shaping curve and seven radiation bands, fitted offline so that the
/// waveguide's steady spectrum follows targetDb() over the whole range (see PHYSICAL_MODELING.md).
struct NaturalTone { double drive; double hz[7], db[7]; double level[7]; }; ///< level: gain at seven points from lowNote to highNote
const NaturalTone& naturalTone (int index) noexcept;
/// Typical orchestral mezzo-forte spectrum, dB relative to an arbitrary reference, harmonic h at frequency f.
double targetDb (int index, double f, int h) noexcept;

/// Relative amplitude of harmonic h (1-based) at fundamental f0 for the spectral morph system.
/// Profiles 0-15 follow the instruments, 16 is the "Experimental Resonator", 17 is "Abstract".
double profileAmplitude (int profile, int h, double f0) noexcept;
/// Frequency ratio of partial h for the same profiles (h for the instruments, inharmonic otherwise).
double profileRatio (int profile, int h) noexcept;
/// Seconds partial h needs to speak: higher partials arrive later in reeds and flutes.
double profileOnset (int profile, int h) noexcept;
}
