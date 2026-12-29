#include "wwx/Modulation.h"
namespace wwx
{
double lfoWave (int wave, double c, double pw, const LfoCurve& curve, std::uint32_t seed) noexcept
{
    const double i = std::floor (c), p = c - i; const auto k = static_cast<std::int64_t> (i);
    switch (wave)
    {
        case 0: return std::sin (kTwoPi * p);
        case 1: return p < 0.25 ? 4 * p : (p < 0.75 ? 2 - 4 * p : 4 * p - 4);
        case 2: return 2 * p - 1;
        case 3: return 1 - 2 * p;
        case 4: return p < 0.5 ? 1 : -1;
        case 5: return p < pw ? 1 : -1;
        case 6: return lerp (hashNoise (k, seed), hashNoise (k + 1, seed), p);
        case 7: return hashNoise (k, seed);
        case 8: return lerp (hashNoise (k, seed), hashNoise (k + 1, seed), smooth (p));
        default: { const double x = p * kCurvePoints; const int a = int (x) % kCurvePoints; return lerp (curve[size_t (a)], curve[size_t ((a + 1) % kCurvePoints)], x - std::floor (x)); }
    }
}

namespace
{
double bend (double t, double c) noexcept
{
    if (std::abs (c) < 0.01) return t;
    const double k = c * 6.0; return (std::exp (k * t) - 1.0) / (std::exp (k) - 1.0);
}
}

double Envelope::advance (double dt, const Settings& s) noexcept
{
    // Several short stages may complete inside one tick; each pass consumes time, so the loop is bounded.
    for (int guard = 0; guard < 6; ++guard)
    {
        auto run = [&] (double len, double to, double curve, Stage next)
        {
            const double left = std::max (0.0, len - t);
            if (dt < left) { t += dt; dt = 0; v = from + (to - from) * bend (t / len, curve); return false; }
            dt -= left; v = to; stage = next; t = 0; from = v; return true;
        };
        bool more = false;
        switch (stage)
        {
            case Stage::Idle: v = 0; return 0;
            case Stage::Attack: more = run (s.a, 1.0, s.ac, Stage::Hold); break;
            case Stage::Hold: more = run (s.h, 1.0, 0, Stage::Decay); break;
            case Stage::Decay: more = run (s.d, s.s, s.dc, s.loop ? Stage::Attack : Stage::Sustain); break;
            case Stage::Sustain: v += (s.s - v) * (1.0 - std::exp (-dt / 0.01)); return v;
            case Stage::Release: more = run (s.r, 0.0, s.rc, Stage::Idle); break;
        }
        if (! more || dt <= 0) break;
    }
    return v;
}

double snapToDivision (double sec, double bpm) noexcept
{
    const double beats = std::max (1.0e-4, sec * bpm / 60.0); double best = 0.125, d = 1e9;
    for (int i = 0; i < 12; ++i) { const double e = std::abs (std::log (beats / divisionBeats (i))); if (e < d) { d = e; best = divisionBeats (i); } }
    return beats < 0.05 ? sec : best * 60.0 / bpm; // very short times stay free: a synced 1 ms attack makes no sense
}

bool sourceIsBipolar (int s) noexcept { return (s >= srcLfo1 && s <= srcLfo4R) || (s >= srcRnd1 && s <= srcSh2) || (s >= srcSeq1 && s <= srcSeq4) || s == srcMpePitch || s == srcKey; }

double shapeModulation (double v, int source, int polarity, int curve) noexcept
{
    double u = sourceIsBipolar (source) ? 0.5 + 0.5 * v : v; // 0..1
    u = clamp (u, 0.0, 1.0);
    switch (curve)
    {
        case 1: u = u * u * u; break;
        case 2: u = 1.0 - (1.0 - u) * (1.0 - u) * (1.0 - u); break;
        case 3: u = smooth (smooth (u)); break;
        case 4: u = std::floor (u * 7.999) / 7.0; break;
        default: break;
    }
    return polarity == 1 ? 2.0 * u - 1.0 : (polarity == 2 ? 1.0 - u : u);
}

void ModMatrix::apply (const double* base, const SourceValues& src, double* frame, ModScope scope, double dt) noexcept
{
    static const auto& table = ParamTable::get(); static const auto& dests = table.destinations();
    std::array<int, kNumMatrix> touched; std::array<double, kNumMatrix> sum; int n = 0;
    for (int i = 0; i < kNumMatrix; ++i)
    {
        const double* m = base + mat (i, xOn);
        const int s = int (m[xSrc]), d = int (m[xDst]);
        if (s <= 0 || d <= 0 || m[xOn] < 0.5 || d >= int (dests.size())) { state[size_t (i)] = 0; continue; }
        const int p = dests[size_t (d)];
        if (table[p].scope != scope) continue;
        const double target = shapeModulation (src[size_t (s)], s, int (m[xPol]), int (m[xCurve])) * m[xAmt];
        const double tau = 0.001 + 0.4 * m[xSmooth] * m[xSmooth];
        double& st = state[size_t (i)];
        st = fresh ? target : st + (target - st) * (1.0 - std::exp (-dt / tau));
        int j = 0; while (j < n && touched[size_t (j)] != p) ++j;
        if (j == n) { touched[size_t (n)] = p; sum[size_t (n++)] = 0; }
        sum[size_t (j)] += st;
    }
    for (int j = 0; j < n; ++j) { const auto& info = table[touched[size_t (j)]]; double& v = frame[touched[size_t (j)]]; v = info.fromNorm (info.toNorm (v) + sum[size_t (j)]); }
    fresh = false;
}
}
