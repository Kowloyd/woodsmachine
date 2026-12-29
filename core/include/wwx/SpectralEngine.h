// Engine C - per-voice STFT analysis, transformation and phase-coherent resynthesis.
#pragma once
#include "Fft.h"
#include "Instruments.h"
#include <atomic>
#include <memory>
namespace wwx
{
struct SpectralControls
{
    int fftOrderIndex = 1, overlapIndex = 0;       ///< 512..4096, 4x or 8x
    double freeze = 0, pos = 0, stretch = 0, pitch = 0, formant = 0, harm = 0, inharm = 0, blur = 0, smear = 0, partials = 0, gate = 0, feedback = 0, warp = 0, morph = 0;
    int morphA = 0, morphB = 2;                    ///< 0 = live input, 1..16 instruments, 17 experimental resonator, 18 abstract
};

/// Immutable FFT plans and windows, shared by every voice.
struct SpectralPlans
{
    SpectralPlans();
    static constexpr int kSizes = 4, kMinSize = 512, kMaxSize = 4096, kMaxBins = kMaxSize / 2 + 1;
    std::array<std::unique_ptr<RealFft>, kSizes> fft;
    std::array<std::vector<double>, kSizes> window;
};

/// Lock-free picture of the newest spectrum for the GUI (single writer, any reader; values may tear between bins, never within one).
struct SpectrumTap
{
    static constexpr int kBands = 256;
    std::array<std::atomic<float>, kBands> db {};
    std::atomic<std::uint32_t> frame { 0 };
};

class SpectralEngine
{
public:
    void prepare (double sampleRate, const SpectralPlans* plans); ///< allocates every buffer for the largest FFT
    void reset (int voiceIndex, std::uint32_t seed) noexcept;
    void setControls (const SpectralControls&, double noteHz) noexcept;
    void render (const double* in, double* out, int n) noexcept;
    int latency() const noexcept { return size; }
    static int latencyFor (int fftIndex) noexcept { return SpectralPlans::kMinSize << std::clamp (fftIndex, 0, 3); }
    void setTap (SpectrumTap* t) noexcept { tap = t; }
private:
    void frame() noexcept;
    void analyse() noexcept;
    void readHistory() noexcept;
    void sustain() noexcept;       // freeze, blur, smear, gate, partial extraction
    void morphSpectrum() noexcept;
    void remap() noexcept;         // pitch, formants, harmonic / inharmonic resynthesis, warp
    void resynthesise (bool vocoder) noexcept;
    void smoothEnvelope (const double* mag, double* env, int radius) noexcept;
    void publish() noexcept;

    static constexpr int kHistory = 64;
    const SpectralPlans* plans = nullptr; SpectrumTap* tap = nullptr;
    double sr = 48000, hz = 220; SpectralControls c; Rng rng;
    int idx = 1, size = 1024, bins = 513, hop = 256, w = 0, count = 0, framesSeen = 0, histW = 0;
    double readAge = 0; bool wasVocoder = false;
    std::vector<double> inRing, outRing, buf, work, re, im, mag, frq, pha, lastPha, hold, holdF, out, outF, outP, env, env2, prefix, synPha, fbMag, fbF;
    std::vector<float> histM, histF; std::vector<int> peaks;
};
}
