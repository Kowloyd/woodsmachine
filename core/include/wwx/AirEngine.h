// Engine B - breath, turbulence and unstable airflow. Needs no pitched oscillator to sound.
#pragma once
#include "Common.h"
namespace wwx
{
struct AirControls
{
    int mode = 0;
    double press = .7, dens = .5, turb = .4, inten = .8, color = 0, band = .5, jet = 1, jetAmt = .3, reson = .5, mod = .3, modRate = .4,
           instab = .2, reed = 0, wind = 0, organic = 0, key = .8, width = .6, atk = 40, rel = 200;
};

/// White noise shaped by a colour tilt (-1 brown .. 0 pink .. +1 bright) and a band-pass of variable width.
class BreathNoise
{
public:
    void reset() noexcept { for (auto& p : pk) p = 0; band.reset(); lp.reset(); }
    void set (double color, double centre, double bandwidth, double sr) noexcept
    { col = color; wide = bandwidth; band.set (centre, 0.5 + 9.0 * (1.0 - bandwidth) * (1.0 - bandwidth), sr); lp.setCutoff (500.0 + 0.5 * centre, sr); }
    double tick (double w) noexcept;
private:
    double pk[3] {}; Svf band; OnePole lp; double col = 0, wide = .5;
};

/// Intermittent turbulence: noise whose envelope is itself a chaotic low-frequency cascade.
class Turbulence
{
public:
    void reset() noexcept { a = b = c = 0; }
    void prepare (double sr) noexcept { k1 = timeCoef (0.12, sr); k2 = timeCoef (0.018, sr); k3 = timeCoef (0.003, sr); }
    double tick (double amount, Rng& r) noexcept
    { a += (r.bi() * 9.0 - a) * k1; b += (r.bi() * 5.0 - b) * k2; c += (r.bi() * 2.2 - c) * k3; const double e = 1.0 + amount * (1.6 * a + 1.2 * b + 0.8 * c); return e > 0 ? e : 0; }
private:
    double a = 0, b = 0, c = 0, k1 = 0, k2 = 0, k3 = 0;
};

class AirEngine
{
public:
    void prepare (double sampleRate);
    void reset (std::uint32_t seed) noexcept;
    void noteOn (double velocity, bool legato) noexcept { vel = velocity; gate = true; if (! legato) burst = 1.0; }
    void noteOff() noexcept { gate = false; }
    void setControls (const AirControls&, double noteHz) noexcept;
    /// am: optional audio-rate amplitude modulation from Engine A. mono: pre-width sum for other engines.
    void render (double* l, double* r, double* mono, int n, const double* am) noexcept;
    double level() const noexcept { return env; }
private:
    static constexpr int kRes = 6;
    double sr = 48000; AirControls c; Rng rng;
    BreathNoise breath; Turbulence turb;
    std::array<Svf, kRes> res; std::array<double, kRes> resG {};
    Svf windF, windF2, grainF; DelayLine jet, wide; OnePole jetLp; DcBlock dc;
    double env = 0, atkC = 0, relC = 0, vel = 1, burst = 0, modPh = 0, hz = 220;
    double jetLen = 100, sJetLen = 100, jetFb = 0, reedX = 0.4, reedHold = 0, reedCnt = 0, reedPer = 100, windPh = 0, wander = 0, wanderT = 0, wanderCnt = 0;
    double grainEnv = 0, grainDecay = 0, mixDirect = 1, mixRes = 1, mixJet = 0, mixReed = 0, mixWind = 0, mixOrg = 0, drone = 0, outG = 1;
    std::uint32_t seedV = 1; bool gate = false;
};
}
