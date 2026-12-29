// LFOs, envelopes, random sources and the 32-slot modulation matrix.
#pragma once
#include "Params.h"
namespace wwx
{
inline constexpr int kCurvePoints = 32;
using LfoCurve = std::array<float, kCurvePoints>; ///< user-drawn waveform, -1..1

/// Stateless waveform lookup: `cycles` is the running phase, so random shapes are reproducible.
double lfoWave (int wave, double cycles, double pulseWidth, const LfoCurve& curve, std::uint32_t seed) noexcept;

/// Curved ADSR with hold and loop. Advanced once per control tick; the caller interpolates.
class Envelope
{
public:
    struct Settings { double a, h, d, s, r, ac, dc, rc; bool loop; }; ///< seconds, curves -1..1
    void reset() noexcept { stage = Stage::Idle; v = 0; t = 0; }
    void trigger (bool fromCurrent) noexcept { stage = Stage::Attack; t = 0; from = fromCurrent ? v : 0.0; if (! fromCurrent) v = 0; }
    void release() noexcept { if (stage != Stage::Idle) { stage = Stage::Release; t = 0; from = v; } }
    double advance (double seconds, const Settings&) noexcept;
    bool active() const noexcept { return stage != Stage::Idle; }
    double value() const noexcept { return v; }
private:
    enum class Stage { Idle, Attack, Hold, Decay, Sustain, Release } stage = Stage::Idle;
    double v = 0, t = 0, from = 0;
};

/// Snaps a time in seconds to the nearest musical division.
double snapToDivision (double seconds, double bpm) noexcept;

using SourceValues = std::array<double, kNumSources>;
bool sourceIsBipolar (int source) noexcept;

/// Applies matrix slots to a parameter frame. One instance per voice plus one for global destinations.
class ModMatrix
{
public:
    void reset() noexcept { fresh = true; }
    /// Reads slot settings from `base`, sources from `src`, and writes modulated values into `frame`.
    void apply (const double* base, const SourceValues& src, double* frame, ModScope scope, double dtSeconds) noexcept;
private:
    std::array<double, kNumMatrix> state {};
    bool fresh = true;
};
double shapeModulation (double v, int source, int polarity, int curve) noexcept;
}
