// Engine D - eight independent generators derived from pipes, reeds and air columns, plus the multiphonic generator.
#pragma once
#include "Common.h"
namespace wwx
{
struct GeneratorControls { bool on = false; double level = 0, ratio = 1, shape = .5, color = .5, mod = 0, pan = 0; };
struct ExperimentalControls
{
    std::array<GeneratorControls, 8> gen;
    double reson = .5, feedback = .3, grainDensity = 25, grainSize = 60;
    double mpLevel = 0, mpSpread = .4, mpReson = .6, mpOffset = 0, mpRate = 1.2, mpDepth = .25; int mpCount = 5;
    std::array<double, 8> partialLevel {}, partialCents {};
};

/// Audio-rate context shared by all generators for one sample.
struct GenContext { double hz, sr, fm, ext, reson, feedback; };

class PipeOsc      ///< two coupled waveguides (stopped + open pipe) with nonlinear drive
{ public: void prepare (double sr); void reset() noexcept; double tick (const GeneratorControls&, const GenContext&, Rng&) noexcept;
  private: DelayLine a, b; OnePole la, lb; DcBlock dc; double env = 0, lag = 1; int cnt = 0; };
class ReedOsc      ///< beating-reed flow pulse with variable opening and hardness, band-limited by smoothed corners
{ public: void reset() noexcept { ph = 0; cnt = 0; lp.reset(); dc.reset(); } double tick (const GeneratorControls&, const GenContext&) noexcept; private: double ph = 0; int cnt = 0; OnePole lp; DcBlock dc; };
class AirOsc       ///< phase-diffused sine cluster: pitch emerges from noise
{ public: void reset() noexcept { ph.fill (0); w.fill (0); } double tick (const GeneratorControls&, const GenContext&, Rng&) noexcept; private: std::array<double, 4> ph {}, w {}; };
class FormantOsc   ///< three pitch-synchronous damped formant grains (FOF)
{ public: void reset() noexcept { ph = 0; cnt = 0; decay.fill (1.0); } double tick (const GeneratorControls&, const GenContext&) noexcept; private: double ph = 0; int cnt = 0; std::array<double, 3> ff {}, step {}, decay { 1, 1, 1 }; };
class ModalOsc     ///< twelve tuned modes excited by breath and note onset
{ public: void reset() noexcept { for (auto& m : modes) m.reset(); hit = 1; cnt = 0; } double tick (const GeneratorControls&, const GenContext&, Rng&) noexcept;
  private: std::array<Svf, 12> modes; std::array<double, 12> modeGain {}; double hit = 1; int cnt = 0; };
class GranularOsc  ///< asynchronous grains of windowed pipe waveforms
{ public: void reset() noexcept { for (auto& g : grains) g.on = false; next = 0; } double tick (const GeneratorControls&, const GenContext&, double density, double sizeMs, Rng&) noexcept;
  private: struct Grain { bool on = false; double ph = 0, inc = 0, t = 0, dt = 0, amp = 0; }; std::array<Grain, 16> grains; double next = 0; };
class NoiseOsc     ///< clocked chaotic noise through a tracking resonator pair
{ public: void reset() noexcept { a.reset(); b.reset(); ph = hold = 0; } double tick (const GeneratorControls&, const GenContext&, Rng&) noexcept; private: Svf a, b; double ph = 0, hold = 0, norm = 1; int cnt = 0; };
class FeedbackOsc  ///< delayed self-phase-modulation loop with filter, DC block and saturation
{ public: void prepare (double sr); void reset() noexcept; double tick (const GeneratorControls&, const GenContext&) noexcept; private: DelayLine d; OnePole lp; DcBlock dc; double ph = 0, y = 0; int cnt = 0; };

/// Eight partials with free levels and offsets, each a driven resonator pair; not restricted to harmonic ratios.
class MultiphonicGenerator
{
public:
    void reset() noexcept { for (auto& p : ph) p = 0; mph = 0; }
    void update (const ExperimentalControls&, double hz, double sr) noexcept;
    double tick (Rng&) noexcept;
private:
    std::array<double, 8> ph {}, inc {}, amp {}, rough {}; double mph = 0, minc = 0, depth = 0, norm = 1, res = .5; int n = 0;
};

class ExperimentalEngine
{
public:
    void prepare (double sampleRate);
    void reset (std::uint32_t seed) noexcept;
    void setControls (const ExperimentalControls& nc, double noteHz) noexcept { c = nc; hz = noteHz; mp.update (c, hz, sr); }
    /// fm: audio-rate frequency modulation (-1..1); ext: audio injected into the resonant generators. Either may be null.
    void render (double* l, double* r, double* mono, int n, const double* fm, const double* ext) noexcept;
    /// Most recent sample of generator i (independent output, used for metering and cross-modulation).
    double generatorOutput (int i) const noexcept { return last[static_cast<size_t> (i)]; }
private:
    double sr = 48000, hz = 220; ExperimentalControls c; Rng rng;
    PipeOsc pipe; ReedOsc reed; AirOsc air; FormantOsc formant; ModalOsc modal; GranularOsc granular; NoiseOsc noise; FeedbackOsc fb; MultiphonicGenerator mp;
    std::array<double, 8> last {}; std::array<double, 8> gainL {}, gainR {};
};
}
