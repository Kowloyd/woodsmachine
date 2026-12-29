// 32-step sequencer with four polyrhythmic lanes, Euclidean rhythms, parameter locks and Generative Wind.
#pragma once
#include "Params.h"
namespace wwx
{
struct Step
{
    bool on = true; int note = 0; float vel = .8f, gate = .6f, prob = 1; int ratchet = 1;
    std::array<float, 4> lane {};           ///< -1..1
    int lockDest = 0; float lockValue = .5f; ///< modulation-destination index (0 = none) and normalised value
};
struct PatternData { std::array<Step, 32> steps; };

struct Transport { double bpm = 120, beat = 0; bool playing = false, valid = false; };
struct SeqEvent { bool on; int note; double vel; int id; };

class Sequencer
{
public:
    void prepare (double sampleRate) noexcept { sr = sampleRate; reset(); }
    void reset() noexcept;
    /// Once per host block, before any stepping.
    void beginBlock (const double* params, const Transport& host, double midiClockBpm, bool midiClockRunning) noexcept;
    void setHeld (bool anyKey, int transpose) noexcept;
    /// Samples until something happens; 0 means popEvent() should be called now.
    int samplesUntilEvent (int maximum) const noexcept;
    bool popEvent (SeqEvent& e, const PatternData& pattern) noexcept;
    void advance (int samples) noexcept { if (running) beat += samples * beatsPerSample; }
    double lane (int i) const noexcept { return laneV[size_t (i)]; }
    int currentStep() const noexcept { return running ? playIdx : -1; }
    bool isRunning() const noexcept { return running; }
    const Step* lockedStep() const noexcept { return running && active.lockDest > 0 ? &active : nullptr; }
    double tempo() const noexcept { return bpm; }
private:
    struct Pending { double at = 0; bool on = false, used = false; int note = 0, id = 0; double vel = 0, len = 0; };
    void start (double atBeat) noexcept;
    void fireStep (const PatternData&) noexcept;
    void generate (std::int64_t cycle, int length) noexcept;
    double stepBeat (std::int64_t k) const noexcept;
    void schedule (double at, bool on, int note, double vel, int id, double len) noexcept;
    int nextPending() const noexcept;

    struct Gene { double pitch = .5, rhythm = .5, vel = .7, lane[4] {}; };
    double sr = 48000, bpm = 120, beat = 0, beatsPerSample = 0, stepLen = .5;
    const double* p = nullptr;
    std::int64_t k = 0, genCycle = -1; int playIdx = 0, transpose = 0, nextId = 1, seedSeen = -1; bool running = false, held = false;
    std::array<Pending, 64> pend; std::array<double, 4> laneV {}; std::array<Gene, 32> genes; Step active;
};
/// Bjorklund-equivalent Euclidean test.
bool euclid (int step, int pulses, int length, int rotation) noexcept;
/// Nearest note of the scale at or below/above `note`.
int quantise (int note, int root, int mask) noexcept;
}
