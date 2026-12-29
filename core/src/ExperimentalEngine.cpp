#include "wwx/ExperimentalEngine.h"
namespace wwx
{
void PipeOsc::prepare (double sr) { a.allocate (int (sr / 8.0)); b.allocate (int (sr / 8.0)); dc.setCutoff (15, sr); }
void PipeOsc::reset() noexcept { a.clear(); b.clear(); la.reset(); lb.reset(); dc.reset(); env = 1; cnt = 0; }
double PipeOsc::tick (const GeneratorControls& g, const GenContext& c, Rng& r) noexcept
{
    const double f = clamp (c.hz * g.ratio * (1.0 + 0.5 * c.fm), 10.0, c.sr * 0.2), T = c.sr / f;
    const double cut = clamp (f * (2.0 + 14.0 * g.color), 200.0, c.sr * 0.45);
    if (cnt-- <= 0) { cnt = 15; la.setCutoff (cut, c.sr); lb.a = la.a; lag = la.phaseDelay (kTwoPi * f / c.sr) + 1.0; }
    const double x1 = -la.lp (a.linear (std::max (1.0, T * 0.5 - lag)));                              // stopped pipe: odd series
    const double x2 = lb.lp (b.linear (std::max (1.0, T * (1.0 + 0.012 * g.shape) - lag)));          // open pipe: full series, slightly wide
    env *= 1.0 - 1.0 / (0.02 * c.sr);
    const double drive = (r.bi() * (0.02 + 0.25 * env)) + c.ext * 0.5, k = 1.15 + 1.6 * c.reson;
    a.push (softClip (k * lerp (x1, x2, 0.12) + drive) * 0.97);
    b.push (softClip ((0.6 + 0.55 * g.shape) * x2 + 0.35 * x1 + drive * 0.5) * 0.97);
    return dc.tick (lerp (x1, x2, g.shape)) * 0.55;
}

double ReedOsc::tick (const GeneratorControls& g, const GenContext& c) noexcept
{
    const double inc = clamp (c.hz * g.ratio * (1.0 + c.fm) / c.sr, 0.0, 0.45);
    ph += inc; ph -= std::floor (ph);
    const double open = 0.12 + 0.76 * g.shape, hard = std::max (1.0 + 9.0 * g.color, 1.0);
    // Raised-cosine opening; the closing edge steepens with hardness, limited by the sample period to curb aliasing.
    const double t = ph / open; double flow = 0;
    if (t < 1.0) { const double edge = std::max (0.5 / hard, 3.0 * inc / open), up = clamp (t / 0.6, 0.0, 1.0), dn = clamp ((1.0 - t) / edge, 0.0, 1.0); flow = up * up * (3 - 2 * up) * dn * dn * (3 - 2 * dn); }
    if (cnt-- <= 0) { cnt = 15; lp.setCutoff (clamp (c.hz * g.ratio * (4.0 + 30.0 * g.color), 200.0, c.sr * 0.45), c.sr); dc.r = 0.998; }
    return dc.tick (lp.lp (flow)) * 0.9;
}

double AirOsc::tick (const GeneratorControls& g, const GenContext& c, Rng& r) noexcept
{
    double y = 0; const double f = c.hz * g.ratio * (1.0 + c.fm) / c.sr, sp = 0.35 * g.shape * g.shape;
    static constexpr double amps[4] { 1, .5, .3, .18 };
    for (size_t i = 0; i < 4; ++i)
    {
        w[i] += (r.bi() - w[i]) * 0.02;
        ph[i] += f * double (i + 1) * (1.0 + sp * w[i] * 6.0); ph[i] -= std::floor (ph[i]);
        if (f * double (i + 1) < 0.45) y += fastSin (ph[i]) * amps[i] * (i == 0 ? 1.0 : 2.0 * g.color);
    }
    return y * 0.4;
}

double FormantOsc::tick (const GeneratorControls& g, const GenContext& c) noexcept
{
    const double f0 = clamp (c.hz * g.ratio * (1.0 + 0.5 * c.fm), 5.0, c.sr * 0.3);
    ph += f0 / c.sr; if (ph >= 1.0) { ph -= std::floor (ph); decay.fill (1.0); }
    static constexpr double F[5][3] { { 320, 800, 2400 }, { 450, 1000, 2500 }, { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 } };
    if (cnt-- <= 0)
    {
        cnt = 15; const double v = g.shape * 3.999; const int i = int (v); const double fr = v - i, shift = std::exp2 (1.2 * (g.color - 0.5));
        for (size_t k = 0; k < 3; ++k) { ff[k] = lerp (F[i][k], F[i + 1][k], fr) * shift; step[k] = std::exp (-kPi * (60.0 + 0.09 * ff[k]) * (1.6 - c.reson) / c.sr); }
    }
    static constexpr double amp[3] { 1, .6, .35 };
    const double t = ph / f0, atk = std::min (1.0, ph * 12.0); double y = 0;
    for (size_t k = 0; k < 3; ++k) { decay[k] *= step[k]; if (ff[k] < c.sr * 0.45) y += amp[k] * decay[k] * fastSin (ff[k] * t); }
    return y * atk * (1.0 - ph) * 0.8; // window closes before the next grain
}

double ModalOsc::tick (const GeneratorControls& g, const GenContext& c, Rng& r) noexcept
{
    if (cnt-- <= 0)
    {
        cnt = 31;
        const double f0 = c.hz * g.ratio;
        for (size_t m = 0; m < 12; ++m)
        {
            const double h = double (m + 1), ratio = lerp (h, std::pow (h, 1.55) * (1.0 + 0.06 * hashNoise (int (m), 5)), g.shape), f = f0 * ratio;
            const double q = (20.0 + 600.0 * c.reson * c.reson) / std::sqrt (h);
            modes[m].set (f, q, c.sr); modeGain[m] = f < c.sr * 0.42 ? std::pow (h, -1.6 + 1.5 * g.color) * std::sqrt (c.sr * q / f) * 0.5 : 0.0;
        }
    }
    hit *= 1.0 - 1.0 / (0.004 * c.sr);
    const double x = r.bi() * (0.45 + 1.4 * hit) * 0.5 + c.ext * 0.05 + c.fm * 0.02;
    double y = 0; for (size_t m = 0; m < 12; ++m) y += modes[m].band (x) * modeGain[m];
    return softClip (y * 0.6);
}

double GranularOsc::tick (const GeneratorControls& g, const GenContext& c, double density, double sizeMs, Rng& r) noexcept
{
    if ((next -= 1.0) <= 0)
    {
        next = c.sr / density * (0.4 + 1.2 * r.uni());
        for (auto& q : grains) if (! q.on)
        {
            const double detune = semis ((g.shape * g.shape) * 24.0 * std::round (r.bi() * 2.0) / 2.0 + 0.15 * r.bi());
            q = { true, r.uni(), clamp (c.hz * g.ratio * detune / c.sr, 0.0, 0.4), 0, 1000.0 / (sizeMs * (0.6 + 0.8 * r.uni()) * c.sr), 0.5 + 0.5 * r.uni() }; break;
        }
    }
    double y = 0;
    for (auto& q : grains) if (q.on)
    {
        q.ph += q.inc * (1.0 + c.fm); q.ph -= std::floor (q.ph); q.t += q.dt;
        if (q.t >= 1.0) { q.on = false; continue; }
        const double w = 0.5 + 0.5 * fastSin (q.t - 0.25), s = fastSin (q.ph);
        const double third = q.inc * 3.0 < 0.45 ? fastSin (q.ph * 3.0) : 0.0, fifth = q.inc * 5.0 < 0.45 ? fastSin (q.ph * 5.0) : 0.0;
        y += w * q.amp * (s + g.color * (0.5 * third + 0.3 * fifth));
    }
    return y * 0.45 / std::sqrt (std::max (1.0, density * sizeMs * 0.001));
}

double NoiseOsc::tick (const GeneratorControls& g, const GenContext& c, Rng& r) noexcept
{
    const double f = c.hz * g.ratio * (1.0 + 0.5 * c.fm);
    ph += clamp (f * (1.0 + 30.0 * g.color) / c.sr, 0.0, 1.0); if (ph >= 1.0) { ph -= 1.0; hold = r.bi(); }
    if (cnt-- <= 0) { cnt = 15; const double q = 0.7 + 60.0 * g.shape * g.shape * (0.3 + c.reson); a.set (f, q, c.sr); b.set (f * (1.5 + g.color), q, c.sr); norm = std::sqrt (q) * 1.1; }
    return softClip ((a.band (hold) + 0.5 * b.band (hold)) * norm);
}

void FeedbackOsc::prepare (double sr) { d.allocate (int (sr / 8.0)); dc.setCutoff (20, sr); }
void FeedbackOsc::reset() noexcept { d.clear(); lp.reset(); dc.reset(); ph = y = 0; cnt = 0; }
double FeedbackOsc::tick (const GeneratorControls& g, const GenContext& c) noexcept
{
    const double f = clamp (c.hz * g.ratio * (1.0 + c.fm), 5.0, c.sr * 0.3);
    ph += f / c.sr; ph -= std::floor (ph);
    if (cnt-- <= 0) { cnt = 15; lp.setCutoff (clamp (f * (1.5 + 10.0 * g.color), 100.0, c.sr * 0.4), c.sr); }
    const double tap = d.linear (clamp (c.sr / f * (0.25 + 1.25 * g.shape), 1.0, double (d.capacity())));
    const double fbv = lp.lp (0.5 * (y + tap)) * (0.15 + 0.75 * c.feedback);
    y = softClip (dc.tick (fastSin (ph + fbv + 0.3 * c.ext)) + 0.25 * c.feedback * tap);
    d.push (y);
    return y * 0.5;
}

void MultiphonicGenerator::update (const ExperimentalControls& c, double hz, double sr) noexcept
{
    n = c.mpLevel > 0 ? std::clamp (c.mpCount, 1, 8) : 0; minc = c.mpRate / sr; depth = c.mpDepth; res = c.mpReson;
    double sum = 0.1; const double f0 = hz * semis (c.mpOffset);
    for (int i = 0; i < n; ++i)
    {
        // Spread walks from the harmonic series towards measured woodwind multiphonic interval stacks (non-octave).
        static constexpr double wide[8] { 1.0, 1.412, 2.075, 2.531, 3.236, 3.891, 4.713, 5.878 };
        const size_t k = size_t (i);
        const double f = f0 * lerp (double (i + 1), wide[k], c.mpSpread) * semis (c.partialCents[k] * 0.01);
        inc[k] = f / sr; amp[k] = f < sr * 0.45 ? c.partialLevel[k] : 0.0; sum += amp[k];
    }
    norm = 0.7 * c.mpLevel / std::sqrt (sum);
}
double MultiphonicGenerator::tick (Rng& r) noexcept
{
    if (n == 0) return 0;
    mph += minc; mph -= std::floor (mph);
    double y = 0, prev = 0;
    for (int i = 0; i < n; ++i)
    {
        const size_t k = size_t (i);
        rough[k] += (r.bi() - rough[k]) * 0.01;
        ph[k] += inc[k] * (1.0 + (1.0 - res) * rough[k] * 0.35); ph[k] -= std::floor (ph[k]);
        const double m = 1.0 - depth * (0.5 + 0.5 * fastSin (mph * double (1 + i % 3) + i * 0.37));
        const double s = fastSin (ph[k]) * amp[k] * m;
        y += s + 0.35 * res * s * prev; prev = s; // neighbouring partials intermodulate like a shared reed
    }
    return y * norm;
}

void ExperimentalEngine::prepare (double s) { sr = s; pipe.prepare (sr); fb.prepare (sr); reset (1); }
void ExperimentalEngine::reset (std::uint32_t seed) noexcept
{
    rng.seed (seed * 17u + 3u); pipe.reset(); reed.reset(); air.reset(); formant.reset(); modal.reset(); granular.reset(); noise.reset(); fb.reset(); mp.reset();
    last.fill (0); for (size_t i = 0; i < 8; ++i) gainL[i] = gainR[i] = 0;
}

void ExperimentalEngine::render (double* l, double* r, double* mono, int n, const double* fm, const double* ext) noexcept
{
    double tl[8], tr[8];
    for (size_t g = 0; g < 8; ++g)
    {
        const double a = c.gen[g].on ? c.gen[g].level : 0.0, th = (c.gen[g].pan + 1.0) * 0.25 * kPi;
        tl[g] = a * std::cos (th) * 1.41421356; tr[g] = a * std::sin (th) * 1.41421356;
    }
    const double sm = timeCoef (0.004, sr);
    for (int i = 0; i < n; ++i)
    {
        GenContext x { hz, sr, 0, ext ? ext[i] : 0.0, c.reson, c.feedback };
        const double baseFm = fm ? fm[i] : 0.0;
        double sl = 0, srr = 0;
        for (size_t g = 0; g < 8; ++g)
        {
            const auto& gc = c.gen[g];
            const bool active = gc.on && (gc.level > 0 || gainL[g] + gainR[g] > 1e-5);
            if (! active && gainL[g] + gainR[g] < 1e-5) { last[g] = 0; continue; }
            // Each generator can be frequency-modulated by its left neighbour; the ring closes through generator 8.
            x.fm = clamp (baseFm + gc.mod * 1.6 * last[(g + 7) & 7], -0.95, 2.0);
            double y = 0;
            switch (g)
            {
                case 0: y = pipe.tick (gc, x, rng); break;
                case 1: y = reed.tick (gc, x); break;
                case 2: y = air.tick (gc, x, rng); break;
                case 3: y = formant.tick (gc, x); break;
                case 4: y = modal.tick (gc, x, rng); break;
                case 5: y = granular.tick (gc, x, c.grainDensity, c.grainSize, rng); break;
                case 6: y = noise.tick (gc, x, rng); break;
                default: y = fb.tick (gc, x); break;
            }
            last[g] = sanitize (y);
            gainL[g] += (tl[g] - gainL[g]) * sm; gainR[g] += (tr[g] - gainR[g]) * sm;
            sl += last[g] * gainL[g]; srr += last[g] * gainR[g];
        }
        const double m = mp.tick (rng); sl += m; srr += m;
        l[i] = sl * 0.7; r[i] = srr * 0.7; mono[i] = 0.35 * (sl + srr);
    }
}
}
