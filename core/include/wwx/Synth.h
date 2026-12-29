// The complete instrument: voice manager, sequencer, global modulation, effects and output stage.
// No JUCE, no OS calls, no allocation after prepare().
#pragma once
#include "Effects.h"
#include "RtExchange.h"
#include "Voice.h"
namespace wwx
{
enum class MidiType { NoteOn, NoteOff, PitchBend, ChannelPressure, PolyPressure, Controller, Clock, Start, Continue, Stop, AllNotesOff };
/// channel 0-15; data1 = note / controller number; value normalised (0..1, pitch bend -1..1).
struct MidiEvent { int offset = 0; MidiType type = MidiType::NoteOn; int channel = 0, data1 = 0; double value = 0; };

/// Non-parameter state shared with the GUI; copied whole through RtExchange.
struct ExtraState { PatternData pattern; std::array<LfoCurve, kNumLfo> curves {}; TuningTable customTuning = builtInTuning (0); };

/// Written by the audio thread, read by the GUI.
struct Telemetry
{
    std::atomic<int> voices { 0 }, step { -1 }; std::atomic<float> peakL { 0 }, peakR { 0 }, enginePeak[4] {}, tempo { 120 }; SpectrumTap spectrum;
    std::array<std::atomic<float>, kNumSources> source {};
};

struct AudioIO { double* main[2] {}; double* engine[4][2] {}; int samples = 0; }; ///< engine pointers may be null

class Synth
{
public:
    Synth();
    void prepare (double sampleRate);
    void reset() noexcept;
    void setParam (int index, double value) noexcept { params[size_t (index)] = value; }
    double param (int index) const noexcept { return params[size_t (index)]; }
    void process (const AudioIO&, const MidiEvent* events, int numEvents, const Transport&) noexcept;
    RtExchange<ExtraState>& extra() noexcept { return exchange; }
    Telemetry& telemetry() noexcept { return tele; }
    static int latencyFor (double spectralOn, double latComp, double fftIndex) noexcept { return spectralOn > 0.5 && latComp > 0.5 ? SpectralEngine::latencyFor (int (fftIndex)) : 0; }
    int latency() const noexcept { return latencyFor (params[EngCOn], params[SLatComp], params[SFft]); }
    int activeVoices() const noexcept;
    double sampleRate() const noexcept { return sr; }
private:
    struct Held { int note, channel; double vel; std::uint64_t order; };
    void handle (const MidiEvent&) noexcept;
    void noteOn (int note, int ch, double vel, bool seq, int id) noexcept;
    void noteOff (int note, int ch, bool seq, int id) noexcept;
    void triggerPoly (int note, int ch, double vel, bool seq, int id, double detune, double pan) noexcept;
    void playMono (int note, int ch, double vel, bool seq, int id, bool overlapping) noexcept;
    Voice& allocate() noexcept;
    void releaseAll (bool hard) noexcept;
    void renderTick (const AudioIO&, int pos, int n) noexcept;
    void refreshTuning() noexcept;
    bool isGateHeld() const noexcept { return heldCount > 0 || (sustain && lastHeld >= 0 && seqLatched); }

    double sr = 48000; int tick = 32; std::vector<double> params, frame;
    SpectralPlans plans; std::array<Voice, kMaxVoices> voices; Sequencer seq; EffectsRack fx; ModMatrix globalMatrix; RtExchange<ExtraState> exchange; Telemetry tele;
    TuningTable tuning {}; int tuningSeen = -1; TickContext ctx; SourceValues globalSrc {}, lastSrc {}; TickBuses buses;
    std::array<ChannelState, 16> channels; std::array<double, 128> cc {}; std::array<Held, 128> held {}; int heldCount = 0, lastHeld = -1, articulationOverride = -1; bool sustain = false, seqLatched = false;
    std::uint64_t counter = 0; std::uint32_t seedCounter = 1; double lastPitch = -1, follower = 0, volSm = 0.5; int voiceModeSeen = 0;
    DelayLine align[4], alignEng[4][2]; int alignNow = 0; DcBlock outDc[2]; Rng rng;
    double clockBpm = 120, clockSamples = 0; int clockTicks = 0; bool clockRunning = false;
};
}
