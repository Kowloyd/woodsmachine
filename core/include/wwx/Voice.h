// One voice: four engine instances, routing, envelopes, modulation, pitch and MPE expression.
#pragma once
#include "AirEngine.h"
#include "ExperimentalEngine.h"
#include "Modulation.h"
#include "PhysicalEngine.h"
#include "Sequencer.h"
#include "SpectralEngine.h"
#include "Tuning.h"
namespace wwx
{
struct ChannelState { double bend = 0, pressure = 0, slide = 0.5; };

/// Read-only context the synth prepares before each control tick.
struct TickContext
{
    const double* params = nullptr; const TuningTable* tuning = nullptr; const std::array<LfoCurve, kNumLfo>* curves = nullptr;
    SourceValues global {};                    ///< controllers, sequencer lanes, follower
    std::array<double, kNumLfo> lfoPhase {};   ///< free-running LFO phases (cycles)
    double bpm = 120, beat = 0; bool transportLocked = false;
    const Step* lock = nullptr; int articulation = 0; ChannelState master; bool mpe = false;
};

/// Per-tick accumulation buses. "Fast" buses may be delayed by the synth to align with the spectral path.
struct TickBuses
{
    double dry[2][kMaxTick], fx[2][kMaxTick], dryC[2][kMaxTick], fxC[2][kMaxTick], engine[4][2][kMaxTick];
    void clear (int n) noexcept;
};

struct NoteStart { int note = 60, channel = 0, id = 0; double velocity = 1, detune = 0, uniPan = 0, glideFrom = -1; bool fromSequencer = false; std::uint32_t seed = 1; };

class Voice
{
public:
    void prepare (double sampleRate, int index, const SpectralPlans*);
    void start (const NoteStart&, const TickContext&) noexcept;       ///< retriggers everything, declicking a stolen voice
    void changeNote (const NoteStart&, bool retrigger) noexcept;      ///< mono/legato: keeps the air column vibrating
    void release() noexcept;
    void kill() noexcept;
    void render (const TickContext&, const ChannelState&, TickBuses&, int n) noexcept;

    bool active() const noexcept { return state != State::Free; }
    bool releasing() const noexcept { return state == State::Released; }
    double loudness() const noexcept { return follower; }
    const NoteStart& info() const noexcept { return ns; }
    std::uint64_t order = 0; bool sustained = false, keyDown = false; double polyPressure = 0;
    SpectralEngine& spectral() noexcept { return spec; }
    const double* frameValues() const noexcept { return frame.data(); }
    const SourceValues& sources() const noexcept { return src; }
private:
    enum class State { Free, Playing, Released } state = State::Free;
    void updateModulation (const TickContext&, const ChannelState&, double dt) noexcept;
    void updateEngines (const TickContext&) noexcept;
    void applyFilter (double* x, int ch, int n) noexcept;

    double sr = 48000; int index = 0; NoteStart ns;
    PhysicalEngine phys; AirEngine air; SpectralEngine spec; ExperimentalEngine expr;
    std::array<double, kMat0> frame {}; SourceValues src {}; ModMatrix matrix;
    std::array<Envelope, kNumEnv> envs; std::array<double, kNumLfo> lfoPh {}; std::array<double, 4> rndPh {}, shV {}; std::array<double, 2> shCnt {};
    double age = 0, glide = 0, noteHz = 440, ampA = 0, ampB = 0, follower = 0, tail = 0; bool physOn = false, airOn = false, specOn = false, exprOn = false;
    DelayLine envDelay, prevA, prevD, fbLine; OnePole fbLp; DcBlock fbDc; Svf vf[5][2]; int vfType = 0;
    std::array<std::array<double, 4>, 4> gains {}; bool gainsFresh = true; ///< per engine: dry L/R, fx L/R
    double lastOut[2] {}, declick[2] {}, declickC = 0.99;
};
}
