// WOODWINDS - EXPERIMENTAL : shared DSP primitives. Pure C++20, no framework or OS dependency.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace wwx
{
inline constexpr double kPi = 3.14159265358979323846;
inline constexpr double kTwoPi = 2.0 * kPi;
inline constexpr int kMaxVoices = 16;
inline constexpr int kMaxTick = 128; ///< largest internal sub-block (samples)

inline double clamp (double x, double lo, double hi) noexcept { return x < lo ? lo : (x > hi ? hi : x); }
inline double lerp (double a, double b, double t) noexcept { return a + (b - a) * t; }
inline double dbToGain (double db) noexcept { return std::pow (10.0, db * 0.05); }
inline double semis (double s) noexcept { return std::exp2 (s / 12.0); }
inline double sanitize (double x) noexcept { return std::isfinite (x) ? x : 0.0; }
/// One-pole coefficient reaching 63% in `seconds`.
inline double timeCoef (double seconds, double sr) noexcept { return seconds <= 0.0 ? 1.0 : 1.0 - std::exp (-1.0 / (seconds * sr)); }

inline double smooth (double x) noexcept { return x * x * (3.0 - 2.0 * x); }

/// Rational tanh approximation, exact slope at 0, saturates at +-1.
inline double softClip (double x) noexcept
{
    if (x > 3.0) return 1.0;
    if (x < -3.0) return -1.0;
    const double x2 = x * x;
    return x * (27.0 + x2) / (27.0 + 9.0 * x2);
}

/// Parabolic-corrected sine of a phase in cycles (error < 0.0011). Cheap enough for modal banks.
inline double fastSin (double cycles) noexcept
{
    double t = cycles - std::floor (cycles + 0.5);
    const double y = t * (8.0 - 16.0 * std::abs (t));
    return y * (0.775 + 0.225 * std::abs (y));
}

/// Stateless hash noise in [-1, 1): same (index, seed) always gives the same value.
inline double hashNoise (std::int64_t i, std::uint32_t seed) noexcept
{
    std::uint64_t h = static_cast<std::uint64_t> (i) * 0x9E3779B97F4A7C15ull ^ (static_cast<std::uint64_t> (seed) << 32 | seed);
    h ^= h >> 30; h *= 0xBF58476D1CE4E5B9ull; h ^= h >> 27; h *= 0x94D049BB133111EBull; h ^= h >> 31;
    return static_cast<double> (h >> 11) * (1.0 / 4503599627370496.0) - 1.0;
}

/// Small deterministic generator (xorshift32).
class Rng
{
public:
    explicit Rng (std::uint32_t s = 1) noexcept { seed (s); }
    void seed (std::uint32_t s) noexcept { state = s * 2654435761u ^ 0x5bd1e995u; if (state == 0) state = 1; }
    std::uint32_t next() noexcept { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return state; }
    double uni() noexcept { return next() * (1.0 / 4294967296.0); }        ///< [0,1)
    double bi() noexcept { return next() * (2.0 / 4294967296.0) - 1.0; }  ///< [-1,1)
private:
    std::uint32_t state = 1;
};

/// Exponential parameter smoother.
struct Smooth
{
    double v = 0, target = 0, c = 1;
    void setTime (double seconds, double sr) noexcept { c = timeCoef (seconds, sr); }
    void reset (double x) noexcept { v = target = x; }
    double tick() noexcept { return v += (target - v) * c; }
};

/// y = (1-a) x + a y1
struct OnePole
{
    double a = 0, z = 0;
    void setCutoff (double hz, double sr) noexcept { a = std::exp (-kTwoPi * std::min (hz, sr * 0.49) / sr); }
    double lp (double x) noexcept { return z = x + a * (z - x); }
    double hp (double x) noexcept { return x - lp (x); }
    void reset() noexcept { z = 0; }
    /// Phase delay in samples at normalised angular frequency w.
    double phaseDelay (double w) const noexcept { return std::atan2 (a * std::sin (w), 1.0 - a * std::cos (w)) / w; }
    double gain (double w) const noexcept { return (1.0 - a) / std::sqrt (1.0 + a * a - 2.0 * a * std::cos (w)); }
};

struct DcBlock
{
    double r = 0.9995, x1 = 0, y1 = 0;
    void setCutoff (double hz, double sr) noexcept { r = std::exp (-kTwoPi * hz / sr); }
    double tick (double x) noexcept { const double y = x - x1 + r * y1; x1 = x; return y1 = y; }
    void reset() noexcept { x1 = y1 = 0; }
    double phaseDelay (double w) const noexcept
    {
        const double num = std::atan2 (std::sin (w), 1.0 - std::cos (w)), den = std::atan2 (r * std::sin (w), 1.0 - r * std::cos (w));
        return -(num - den) / w; // negative: a phase lead
    }
};

/// Zero-delay-feedback state-variable filter (trapezoidal integration): stable under fast modulation.
struct Svf
{
    double g = 0.1, k = 1, a1 = 0, a2 = 0, a3 = 0, s1 = 0, s2 = 0, lp = 0, bp = 0, hp = 0;
    void set (double hz, double q, double sr) noexcept
    {
        g = std::tan (kPi * clamp (hz, 5.0, sr * 0.48) / sr);
        k = 1.0 / std::max (q, 0.05);
        a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void tick (double x) noexcept
    {
        const double v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
        s1 = 2.0 * v1 - s1; s2 = 2.0 * v2 - s2;
        lp = v2; bp = v1; hp = x - k * v1 - v2;
    }
    double band (double x) noexcept { tick (x); return bp * k; } ///< unity gain at centre
    void reset() noexcept { s1 = s2 = lp = bp = hp = 0; }
};

/// Power-of-two circular delay. Memory is allocated only in allocate().
class DelayLine
{
public:
    void allocate (int minSamples)
    {
        int n = 16;
        while (n < minSamples + 8) n <<= 1;
        buf.assign (static_cast<size_t> (n), 0.0);
        mask = n - 1; w = 0;
    }
    void clear() noexcept { std::fill (buf.begin(), buf.end(), 0.0); }
    /// Clears only the most recent samples; enough when nothing older will be read.
    void clearRecent (int n) noexcept { n = std::min (n, mask + 1); for (int i = 0; i < n; ++i) buf[static_cast<size_t> ((w - i) & mask)] = 0.0; }
    void push (double x) noexcept { w = (w + 1) & mask; buf[static_cast<size_t> (w)] = x; }
    /// Delay 0 returns the most recently pushed sample.
    double at (int d) const noexcept { return buf[static_cast<size_t> ((w - d) & mask)]; }
    void addAt (int d, double x) noexcept { buf[static_cast<size_t> ((w - d) & mask)] += x; }
    double linear (double d) const noexcept { const int i = static_cast<int> (d); const double f = d - i; return at (i) * (1.0 - f) + at (i + 1) * f; }
    /// Third-order Lagrange interpolation; valid for d >= 1.
    double cubic (double d) const noexcept
    {
        d = clamp (d, 1.0, static_cast<double> (mask - 4));
        const int i = static_cast<int> (d); const double f = d - i;
        const double y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
        const double fm1 = f - 1.0, fm2 = f - 2.0, fp1 = f + 1.0;
        return -f * fm1 * fm2 / 6.0 * y0 + fp1 * fm1 * fm2 * 0.5 * y1 - fp1 * f * fm2 * 0.5 * y2 + fp1 * f * fm1 / 6.0 * y3;
    }
    int capacity() const noexcept { return mask - 4; }
private:
    std::vector<double> buf { 0.0, 0.0, 0.0, 0.0 };
    int mask = 3, w = 0;
};

/// Two-path polyphase IIR half-band filter (8 all-pass sections) for 2x up/down sampling.
class HalfBand
{
public:
    void reset() noexcept { za.fill (0); zb.fill (0); prev = 0; }
    /// Two samples at the high rate -> one at the low rate.
    double down (double x0, double x1) noexcept
    {
        const double y = 0.5 * (path (kA, za, x1) + path (kB, zb, x0));
        return y;
    }
    /// One sample at the low rate -> two at the high rate.
    void up (double x, double& y0, double& y1) noexcept { y0 = path (kA, za, x); y1 = path (kB, zb, x); }
private:
    static constexpr std::array<double, 4> kA { 0.07711507983241622, 0.4820706250610472, 0.7968204713315797, 0.9412514277740471 };
    static constexpr std::array<double, 4> kB { 0.2659685265210946, 0.6651041532634957, 0.8841015085506159, 0.9820054141886075 };
    static double path (const std::array<double, 4>& c, std::array<double, 8>& z, double x) noexcept
    {
        for (size_t i = 0; i < 4; ++i)
        {
            const double y = c[i] * (x - z[2 * i + 1]) + z[2 * i];
            z[2 * i] = x; z[2 * i + 1] = y; x = y;
        }
        return x;
    }
    std::array<double, 8> za {}, zb {};
    double prev = 0;
};

/// Runs a per-sample nonlinear callback at 1x, 2x or 4x.
class Oversampler
{
public:
    void reset() noexcept { for (auto& h : hb) h.reset(); }
    template <typename F> double process (double x, int stages, F&& f) noexcept
    {
        if (stages <= 0) return f (x);
        double a, b; hb[0].up (x, a, b);
        if (stages == 1) { a = f (a); b = f (b); }
        else
        {
            double c, d; 
            hb[1].up (a, c, d); c = f (c); d = f (d); a = hb[2].down (c, d);
            hb[1].up (b, c, d); c = f (c); d = f (d); b = hb[2].down (c, d);
        }
        return hb[3].down (a, b);
    }
private:
    std::array<HalfBand, 4> hb;
};
} // namespace wwx
