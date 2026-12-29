// Eight original effects and the rack that routes them.
#pragma once
#include "Fft.h"
#include "Params.h"
#include <memory>
namespace wwx
{
/// All effects process stereo in place and own their dry/wet balance.
class FxUnit
{
public:
    virtual ~FxUnit() = default;
    virtual void prepare (double sampleRate) = 0;
    virtual void reset() noexcept = 0;
    virtual void process (double* l, double* r, int n, const double* p, double bpm) noexcept = 0;
};

class MultiFilter final : public FxUnit
{ public: void prepare (double s) override { sr = s; reset(); } void reset() noexcept override; void process (double*, double*, int, const double*, double) noexcept override;
  private: double sr = 48000; Svf f[2][3]; Smooth cut, res; bool first = true; };

class Saturator final : public FxUnit
{ public: void prepare (double s) override; void reset() noexcept override; void process (double*, double*, int, const double*, double) noexcept override;
  private: double sr = 48000; Oversampler os[2]; DcBlock dc[2]; OnePole tone[2]; Smooth drive; double sag[2] {}; };

class Wavefolder final : public FxUnit
{ public: void prepare (double s) override; void reset() noexcept override; void process (double*, double*, int, const double*, double) noexcept override;
  private: double sr = 48000; Oversampler os[2]; DcBlock dc[2]; OnePole tone[2]; Smooth amt, sym; };

class Distortion final : public FxUnit
{ public: void prepare (double s) override; void reset() noexcept override; void process (double*, double*, int, const double*, double) noexcept override;
  private: double sr = 48000; Oversampler os[2]; DcBlock dc[2]; OnePole tone[2], pre[2]; Smooth drive; double held[2] {}, cnt = 0; };

class GranularDelay final : public FxUnit
{ public: void prepare (double s) override; void reset() noexcept override; void process (double*, double*, int, const double*, double) noexcept override;
  private: struct Grain { bool on = false; double pos = 0, rate = 1, t = 0, dt = 0, gl = 1, gr = 1; };
  double sr = 48000; DelayLine d[2]; std::array<Grain, 32> grains; Rng rng { 91 }; Smooth time; double next = 0; OnePole lp[2]; DcBlock dc[2]; bool first = true; };

class SpectralDelay final : public FxUnit
{ public: void prepare (double s) override; void reset() noexcept override; void process (double*, double*, int, const double*, double) noexcept override;
  private: void frame (const double* p) noexcept;
  double sr = 48000; std::unique_ptr<RealFft> fft; int size = 1024, bins = 513, hop = 256, slots = 256, w = 0, cnt = 0, head = 0;
  std::vector<double> win, in[2], out[2], buf, work, re, im; std::vector<float> ring[2]; std::vector<double> scatter; };

/// Early reflections, all-pass diffusion and an eight-line modulated feedback network (Householder matrix).
class HybridReverb final : public FxUnit
{ public: void prepare (double s) override; void reset() noexcept override; void process (double*, double*, int, const double*, double) noexcept override;
  private: double sr = 48000; DelayLine pre[2], line[8], ap[2][4]; OnePole damp[8]; DcBlock dc[8]; Smooth size, preD, frz; double ph = 0; bool first = true; };

class ExperimentalResonator final : public FxUnit
{ public: void prepare (double s) override { sr = s; reset(); } void reset() noexcept override; void process (double*, double*, int, const double*, double) noexcept override;
  private: static constexpr int kModes = 14; double sr = 48000; Svf m[2][kModes]; Smooth freq; bool first = true; };

class EffectsRack
{
public:
    EffectsRack();
    void prepare (double sampleRate);
    void reset() noexcept;
    void process (double* l, double* r, int n, const double* p, double bpm) noexcept;
private:
    std::array<std::unique_ptr<FxUnit>, 8> units; std::array<double, 8> fade {};
    double sr = 48000; DelayLine fb[2]; DcBlock fbDc[2]; OnePole fbLp[2]; double fbEnv = 0;
};
}
