#include "wwx/Effects.h"
namespace wwx
{
// ---------------------------------------------------------------- filter
void MultiFilter::reset() noexcept { for (auto& c : f) for (auto& s : c) s.reset(); first = true; }
void MultiFilter::process (double* l, double* r, int n, const double* p, double) noexcept
{
    const int type = int (p[FltType]); const double ct = std::log (p[FltCut]);
    if (first) { cut.reset (ct); res.reset (p[FltRes]); first = false; }
    cut.target = ct; res.target = p[FltRes]; cut.c = res.c = timeCoef (0.004, sr / 8);
    const double drv = 1.0 + 7.0 * p[FltDrive] * p[FltDrive], comp = 1.0 / std::sqrt (drv), mix = p[FltMix]; double* x[2] { l, r };
    for (int i = 0; i < n; i += 8)
    {
        const double fc = std::exp (cut.tick()), q = 0.55 * std::pow (28.0, res.tick());
        for (auto& c : f)
        {
            if (type == 5) { static constexpr double F[3] { 1.0, 2.1, 4.3 }; for (int k = 0; k < 3; ++k) c[k].set (fc * F[k], 4.0 + q, sr); }
            else { c[0].set (fc, type == 1 ? std::sqrt (q * 0.8) : q, sr); c[1].set (fc, std::sqrt (q * 0.8), sr); }
        }
        for (int j = i; j < std::min (n, i + 8); ++j) for (int c = 0; c < 2; ++c)
        {
            const double d = x[c][j], in = p[FltDrive] > 0.001 ? softClip (d * drv) * comp : d; double y; auto& s = f[c];
            switch (type)
            {
                case 0: s[0].tick (in); y = s[0].lp; break;
                case 1: s[0].tick (in); s[1].tick (s[0].lp); y = s[1].lp; break;
                case 2: s[0].tick (in); y = s[0].hp; break;
                case 3: y = s[0].band (in); break;
                case 4: s[0].tick (in); y = s[0].lp + s[0].hp; break;
                default: y = 1.4 * (s[0].band (in) + 0.7 * s[1].band (in) + 0.45 * s[2].band (in)); break;
            }
            x[c][j] = lerp (d, y, mix);
        }
    }
}

// ---------------------------------------------------------------- saturation
void Saturator::prepare (double s) { sr = s; for (auto& d : dc) d.setCutoff (8, sr); drive.setTime (0.01, sr); drive.reset (0); reset(); }
void Saturator::reset() noexcept { for (int c = 0; c < 2; ++c) { os[c].reset(); dc[c].reset(); tone[c].reset(); sag[c] = 0; } }
void Saturator::process (double* l, double* r, int n, const double* p, double) noexcept
{
    const int st = int (p[OsFx]); double* x[2] { l, r }; const double bias = 0.45 * p[SatBias], mix = p[SatMix];
    for (auto& t : tone) t.setCutoff (1200.0 * std::pow (16.0, p[SatTone]), sr);
    drive.target = p[SatDrive]; const double sagC = timeCoef (0.03, sr);
    for (int i = 0; i < n; ++i)
    {
        const double d = drive.tick(), k = std::pow (10.0, d * 1.7), g = 1.0 / std::pow (k, 0.62);
        for (int c = 0; c < 2; ++c)
        {
            const double in = x[c][i]; sag[c] += (std::abs (in) - sag[c]) * sagC;
            const double b = bias * (1.0 + 0.8 * sag[c]), b0 = softClip (b); // grid bias shifts with programme level like a sagging stage
            // Dry is mixed inside the oversampled section so both paths share its phase response.
            x[c][i] = os[c].process (in, st, [&] (double v) { const double y = softClip (k * v + b) - b0; return lerp (v, y * g * 1.15, mix); });
            x[c][i] = dc[c].tick (x[c][i]); const double lo = tone[c].lp (x[c][i]); x[c][i] = lerp (x[c][i], lo, mix * (1.0 - p[SatTone]));
        }
    }
}

// ---------------------------------------------------------------- wavefolder
void Wavefolder::prepare (double s) { sr = s; for (auto& d : dc) d.setCutoff (8, sr); amt.setTime (0.01, sr); sym.setTime (0.01, sr); reset(); }
void Wavefolder::reset() noexcept { for (int c = 0; c < 2; ++c) { os[c].reset(); dc[c].reset(); tone[c].reset(); } }
void Wavefolder::process (double* l, double* r, int n, const double* p, double) noexcept
{
    const int st = int (p[OsFx]); double* x[2] { l, r }; const double mix = p[FldMix];
    for (auto& t : tone) t.setCutoff (1500.0 * std::pow (13.0, p[FldTone]), sr);
    amt.target = p[FldAmt]; sym.target = p[FldSym];
    for (int i = 0; i < n; ++i)
    {
        const double k = 1.0 + 11.0 * amt.tick(), s = 0.5 * sym.tick();
        for (int c = 0; c < 2; ++c)
        {
            const double y = os[c].process (x[c][i], st, [&] (double v) { return lerp (v, 0.42 * fastSin (0.25 * (k * v + s)) * (1.0 + 1.0 / k), mix); });
            const double z = dc[c].tick (y); x[c][i] = lerp (z, tone[c].lp (z), mix);
        }
    }
}

// ---------------------------------------------------------------- distortion
void Distortion::prepare (double s) { sr = s; for (auto& d : dc) d.setCutoff (15, sr); drive.setTime (0.01, sr); reset(); }
void Distortion::reset() noexcept { for (int c = 0; c < 2; ++c) { os[c].reset(); dc[c].reset(); tone[c].reset(); pre[c].reset(); held[c] = 0; } cnt = 0; }
void Distortion::process (double* l, double* r, int n, const double* p, double) noexcept
{
    const int type = int (p[DstType]), st = type == 2 ? 0 : int (p[OsFx]); double* x[2] { l, r }; const double mix = p[DstMix];
    for (int c = 0; c < 2; ++c) { tone[c].setCutoff (700.0 * std::pow (24.0, p[DstTone]), sr); pre[c].setCutoff (120, sr); }
    drive.target = p[DstDrive];
    for (int i = 0; i < n; ++i)
    {
        const double d = drive.tick(), k = std::pow (10.0, d * 2.2), g = 0.5 / std::pow (k, 0.25);
        bool sample = true; if (type == 2) { cnt += 1.0; const double per = 1.0 + d * d * 30.0 * sr / 48000.0; sample = cnt >= per; if (sample) cnt -= per; }
        for (int c = 0; c < 2; ++c)
        {
            const double in = x[c][i];
            const double y = os[c].process (in, st, [&] (double v)
            {
                double o;
                switch (type)
                {
                    case 0: o = clamp (v * k, -1.0, 1.0) * g; break;
                    case 1: { const double z = v * k * 1.6; o = (z > 0 ? 1.0 - std::exp (-z) : -0.7 * (1.0 - std::exp (z * 1.6))) * g; break; }
                    case 2: { if (sample) { const double q = std::exp2 (14.0 - 11.5 * d); held[c] = std::round (clamp (v, -2.0, 2.0) * q) / q; } o = held[c]; break; }
                    default: o = lerp (v, 1.6 * std::abs (v) - 0.3 * std::abs (softClip (v * 3.0)), d) * 1.2; break;
                }
                return lerp (v, o, mix);
            });
            const double z = dc[c].tick (y); x[c][i] = lerp (z, tone[c].lp (z), mix);
        }
    }
}

// ---------------------------------------------------------------- granular delay
void GranularDelay::prepare (double s) { sr = s; for (auto& q : d) q.allocate (int (sr * 6.0)); time.setTime (0.15, sr); for (auto& q : dc) q.setCutoff (25, sr); reset(); }
void GranularDelay::reset() noexcept { for (int c = 0; c < 2; ++c) { d[c].clear(); lp[c].reset(); dc[c].reset(); } for (auto& g : grains) g.on = false; next = 0; first = true; }
void GranularDelay::process (double* l, double* r, int n, const double* p, double bpm) noexcept
{
    double t = p[GdlTime] * 0.001; if (p[GdlSync] > 0.5) t = std::min (2.0, divisionBeats (int (p[GdlDiv])) * 60.0 / bpm);
    if (first) { time.reset (t * sr); first = false; } time.target = t * sr;
    const double len = p[GdlSize] * 0.001 * sr, overlap = 1.0 + 7.0 * p[GdlDens], norm = 1.0 / std::sqrt (std::max (1.0, overlap * 0.5)), fb = p[GdlFb], mix = p[GdlMix], sp = p[GdlSpread];
    for (auto& q : lp) q.setCutoff (7500, sr);
    for (int i = 0; i < n; ++i)
    {
        const double base = time.tick();
        if ((next -= 1.0) <= 0)
        {
            next = len / overlap * (1.0 + sp * 0.8 * rng.bi());
            for (auto& g : grains) if (! g.on)
            {
                const double rate = semis (p[GdlPitch] + sp * 0.12 * rng.bi()), pan = sp * rng.bi() * 0.9, need = std::max (0.0, (rate - 1.0) * len); // room so an up-shifted grain never overtakes the write head
                g = { true, clamp (base * (1.0 + 0.25 * sp * rng.bi()) + need + 2.0, 2.0, double (d[0].capacity()) - len - 8.0), rate, 0, 1.0 / len, std::cos ((pan + 1) * kPi / 4) * 1.414, std::sin ((pan + 1) * kPi / 4) * 1.414 }; break;
            }
        }
        double wl = 0, wr = 0;
        for (auto& g : grains) if (g.on)
        {
            const double win = 0.5 + 0.5 * fastSin (g.t - 0.25), pos = std::max (1.0, g.pos);
            wl += d[0].linear (pos) * win * g.gl; wr += d[1].linear (pos) * win * g.gr;
            g.pos += 1.0 - g.rate; g.t += g.dt; if (g.t >= 1.0) g.on = false;
        }
        wl *= norm; wr *= norm;
        d[0].push (sanitize (l[i] + softClip (dc[0].tick (lp[0].lp (lerp (wl, wr, 0.3))) * fb))); d[1].push (sanitize (r[i] + softClip (dc[1].tick (lp[1].lp (lerp (wr, wl, 0.3))) * fb)));
        l[i] += mix * (wl - 0.4 * l[i]); r[i] += mix * (wr - 0.4 * r[i]);
    }
}

// ---------------------------------------------------------------- spectral delay
void SpectralDelay::prepare (double s)
{
    sr = s; size = sr > 120000 ? 4096 : (sr > 60000 ? 2048 : 1024); bins = size / 2 + 1; hop = size / 4; fft = std::make_unique<RealFft> (size);
    slots = int (std::ceil (2.2 * sr / hop)) * 2; const auto n = size_t (size), b = size_t (bins);
    win.resize (n); for (size_t i = 0; i < n; ++i) win[i] = 0.5 - 0.5 * std::cos (kTwoPi * double (i) / size);
    for (auto* v : { &in[0], &in[1], &out[0], &out[1], &buf, &work }) v->assign (n, 0.0);
    re.assign (b, 0); im.assign (b, 0); scatter.resize (b); for (size_t i = 0; i < b; ++i) scatter[i] = hashNoise (std::int64_t (i / 3), 1234);
    for (auto& q : ring) q.assign (b * 2 * size_t (slots), 0.0f);
    reset();
}
void SpectralDelay::reset() noexcept { for (int c = 0; c < 2; ++c) { std::fill (in[c].begin(), in[c].end(), 0.0); std::fill (out[c].begin(), out[c].end(), 0.0); std::fill (ring[c].begin(), ring[c].end(), 0.0f); } w = cnt = head = 0; }
void SpectralDelay::frame (const double* p) noexcept
{
    const double frameSec = hop / sr, t0 = p[SdlTime] * 0.001 / frameSec, fb = p[SdlFb]; const int mask = size - 1;
    head = (head + 1) % slots;
    for (int c = 0; c < 2; ++c)
    {
        for (int i = 0; i < size; ++i) buf[size_t (i)] = in[c][size_t ((w + i) & mask)] * win[size_t (i)];
        fft->forward (buf.data(), re.data(), im.data(), work.data());
        float* now = &ring[c][size_t (head) * size_t (bins) * 2];
        for (int k = 0; k < bins; ++k)
        {
            // Tilt delays highs (positive) or lows (negative) longer; scatter randomises neighbouring band groups.
            const double x = double (k) / bins, bend = p[SdlTilt] >= 0 ? std::sqrt (x) : 1.0 - std::sqrt (x);
            const double t = t0 * (1.0 + std::abs (p[SdlTilt]) * 1.5 * bend) * (1.0 + 0.7 * p[SdlScat] * scatter[size_t (k)]) - 4.0; // minus the STFT's own four hops
            const int dl = std::clamp (int (t + 0.5), 1, slots - 2); const float* old = &ring[c][size_t ((head - dl + slots) % slots) * size_t (bins) * 2];
            // A delay by whole hops needs no phase correction: the frame is replayed as recorded.
            const double a = old[2 * k], b = old[2 * k + 1];
            now[2 * k] = float (re[size_t (k)] + fb * a); now[2 * k + 1] = float (im[size_t (k)] + fb * b);
            re[size_t (k)] = a; im[size_t (k)] = b;
        }
        im[0] = im[size_t (bins - 1)] = 0; fft->inverse (re.data(), im.data(), buf.data(), work.data());
        for (int i = 0; i < size; ++i) out[c][size_t ((w + i) & mask)] += buf[size_t (i)] * win[size_t (i)] * (2.0 / 3.0);
    }
}
void SpectralDelay::process (double* l, double* r, int n, const double* p, double) noexcept
{
    const double mix = p[SdlMix]; const int mask = size - 1;
    for (int i = 0; i < n; ++i)
    {
        const auto j = size_t (w); in[0][j] = l[i]; in[1][j] = r[i]; const double a = sanitize (out[0][j]), b = sanitize (out[1][j]); out[0][j] = out[1][j] = 0;
        w = (w + 1) & mask; if (++cnt >= hop) { cnt = 0; frame (p); }
        l[i] += mix * (a - 0.4 * l[i]); r[i] += mix * (b - 0.4 * r[i]);
    }
}

// ---------------------------------------------------------------- reverb
namespace { constexpr double kLines[8] { 0.0297, 0.0371, 0.0411, 0.0437, 0.0533, 0.0617, 0.0683, 0.0797 }; constexpr double kAp[4] { 0.0047, 0.0036, 0.0127, 0.0093 };
constexpr double kEarly[6][2] { { .0043, .84 }, { .0215, -.50 }, { .0225, .49 }, { .0268, -.38 }, { .0338, .27 }, { .0471, -.24 } }; }
void HybridReverb::prepare (double s)
{
    sr = s; for (auto& q : pre) q.allocate (int (sr * 0.4)); for (int i = 0; i < 8; ++i) { line[i].allocate (int (sr * kLines[i] * 2.7 + 64)); dc[i].setCutoff (4, sr); }
    for (auto& c : ap) for (int i = 0; i < 4; ++i) c[i].allocate (int (sr * kAp[i] * 1.2) + 8);
    size.setTime (0.2, sr); preD.setTime (0.1, sr); frz.setTime (0.05, sr); reset();
}
void HybridReverb::reset() noexcept { for (auto& q : pre) q.clear(); for (int i = 0; i < 8; ++i) { line[i].clear(); damp[i].reset(); dc[i].reset(); } for (auto& c : ap) for (auto& q : c) q.clear(); ph = 0; first = true; }
void HybridReverb::process (double* l, double* r, int n, const double* p, double) noexcept
{
    size.target = 0.35 + 2.1 * p[RevSize] * p[RevSize] + 0.2 * p[RevSize]; preD.target = std::max (1.0, p[RevPre] * 0.001 * sr); frz.target = p[RevFreeze];
    if (first) { size.reset (size.target); preD.reset (preD.target); frz.reset (frz.target); first = false; }
    double g[8]; for (int i = 0; i < 8; ++i) { g[i] = std::pow (10.0, -3.0 * kLines[i] * size.target / p[RevDecay]); damp[i].setCutoff (18000.0 * std::pow (0.05, p[RevDamp]), sr); }
    const double mix = p[RevMix], early = p[RevEarly], late = p[RevLate], diff = 0.75 * p[RevDiff], width = p[RevWidth], modD = p[RevMod] * 0.0011 * sr;
    for (int i = 0; i < n; ++i)
    {
        const double sz = size.tick(), fz = frz.tick(); pre[0].push (l[i]); pre[1].push (r[i]);
        const double pd = preD.tick(); double in[2] { pre[0].linear (pd), pre[1].linear (pd) }, er[2] { 0, 0 };
        for (int e = 0; e < 6; ++e) { const double t = kEarly[e][0] * (0.5 + 0.6 * sz) * sr; er[0] += kEarly[e][1] * pre[e & 1].linear (pd + t); er[1] += kEarly[e][1] * pre[(e + 1) & 1].linear (pd + t * 1.083); }
        for (int c = 0; c < 2; ++c) for (int k = 0; k < 4; ++k) { const double dl = ap[c][k].at (int (kAp[k] * sr * (c ? 1.07 : 1.0))), v = in[c] + diff * dl; in[c] = dl - diff * v; ap[c][k].push (v); }
        ph += 0.43 / sr; ph -= std::floor (ph);
        double o[8], sum = 0;
        for (int k = 0; k < 8; ++k) { const double t = kLines[k] * sz * sr + modD * (1.0 + fastSin (ph * (1 + k % 3) + k * 0.125)); o[k] = line[k].cubic (std::max (4.0, t)); sum += o[k]; }
        sum *= 0.25;
        for (int k = 0; k < 8; ++k)
        {
            // Freeze removes loss and damping and closes the input; the matrix is orthogonal so energy is held, not grown.
            const double v = o[k] - sum, d = dc[k].tick (damp[k].lp (v)) * g[k];
            line[k].push (sanitize (lerp (d, v * 0.99995, fz) + in[k & 1] * 0.42 * (1.0 - fz)));
        }
        double wl = late * 0.62 * (o[0] - o[2] + o[4] - o[6]) + early * er[0], wr = late * 0.62 * (o[1] - o[3] + o[5] - o[7]) + early * er[1];
        const double m = 0.5 * (wl + wr), s = 0.5 * (wl - wr) * width; wl = m + s; wr = m - s;
        const double dry = 1.0 - 0.75 * mix * mix; l[i] = l[i] * dry + wl * mix; r[i] = r[i] * dry + wr * mix;
    }
}

// ---------------------------------------------------------------- resonator
void ExperimentalResonator::reset() noexcept { for (auto& c : m) for (auto& q : c) q.reset(); first = true; }
void ExperimentalResonator::process (double* l, double* r, int n, const double* p, double) noexcept
{
    if (first) { freq.reset (std::log (p[ResFreq])); first = false; } freq.target = std::log (p[ResFreq]); freq.c = timeCoef (0.03, sr / 32.0);
    double* x[2] { l, r }; double g[2][kModes];
    for (int i = 0; i < n; i += 32)
    {
        const double f0 = std::exp (freq.tick());
        for (int c = 0; c < 2; ++c) for (int k = 0; k < kModes; ++k)
        {
            // Structure morphs pipe (odd) -> string (harmonic) -> plate-like stretched partials; channels are slightly detuned.
            const double h = k + 1, st = p[ResStruct], ratio = st < 0.5 ? lerp (2.0 * h - 1.0, h, st * 2.0) : lerp (h, std::pow (h, 1.5), st * 2.0 - 1.0);
            const double f = f0 * ratio * (1.0 + (c ? 0.0015 : -0.0015) * h), decay = p[ResDecay] / (1.0 + 0.35 * k * (1.2 - p[ResBright])), q = clamp (kPi * f * decay / 6.91 * 2.0, 0.7, 4000.0);
            m[c][k].set (f, q, sr); g[c][k] = f < sr * 0.42 ? std::pow (h, -1.4 + 1.3 * p[ResBright]) * std::min (6.0, std::pow (q, 0.3)) * 0.5 : 0.0;
        }
        for (int j = i; j < std::min (n, i + 32); ++j) for (int c = 0; c < 2; ++c)
        { double y = 0; for (int k = 0; k < kModes; ++k) y += m[c][k].band (x[c][j]) * g[c][k]; x[c][j] = lerp (x[c][j], 1.4 * softClip (y / 1.4), p[ResMix]); }
    }
}

// ---------------------------------------------------------------- rack
EffectsRack::EffectsRack()
{
    units[0] = std::make_unique<MultiFilter>(); units[1] = std::make_unique<Saturator>(); units[2] = std::make_unique<Wavefolder>(); units[3] = std::make_unique<Distortion>();
    units[4] = std::make_unique<GranularDelay>(); units[5] = std::make_unique<SpectralDelay>(); units[6] = std::make_unique<HybridReverb>(); units[7] = std::make_unique<ExperimentalResonator>();
}
void EffectsRack::prepare (double s) { sr = s; for (auto& u : units) u->prepare (s); for (auto& f : fb) f.allocate (int (sr * 0.05)); for (auto& d : fbDc) d.setCutoff (30, sr); reset(); }
void EffectsRack::reset() noexcept { for (auto& u : units) u->reset(); for (int c = 0; c < 2; ++c) { fb[c].clear(); fbDc[c].reset(); fbLp[c].reset(); } fade.fill (0); fbEnv = 0; }

void EffectsRack::process (double* l, double* r, int n, const double* p, double bpm) noexcept
{
    static constexpr int onParam[8] { FltOn, SatOn, FldOn, DstOn, GdlOn, SdlOn, RevOn, ResOn };
    double dl[kMaxTick], dr[kMaxTick], tl[kMaxTick], tr[kMaxTick], sl[kMaxTick], srr[kMaxTick];
    const size_t bytes = sizeof (double) * size_t (n);
    std::memcpy (dl, l, bytes); std::memcpy (dr, r, bytes);
    const double fbAmt = p[FxFb]; const int fbDelay = kMaxTick + int (0.011 * sr);
    if (fbAmt > 0.0001) for (int i = 0; i < n; ++i) { l[i] += fbAmt * fb[0].at (fbDelay - i - 1); r[i] += fbAmt * fb[1].at (fbDelay - i - 1); }

    int order[8], count = 0; bool used[8] {};
    for (int s = 0; s < 8; ++s) { const int u = std::clamp (int (p[kFxSlot0 + s]), 0, 7); if (! used[u]) { used[u] = true; order[count++] = u; } } // a unit owns state, so duplicates collapse to the first slot

    const double fadeStep = n / (0.015 * sr);
    auto run = [&] (int u, double* x, double* y) -> bool
    {
        const bool on = p[onParam[u]] > 0.5 && used[u]; double& f = fade[size_t (u)];
        if (! on && f <= 0.0) return false;
        if (on && f <= 0.0) units[size_t (u)]->reset();
        const double f0 = f; f = clamp (f + (on ? fadeStep : -fadeStep), 0.0, 1.0);
        if (f0 >= 1.0 && f >= 1.0) { units[size_t (u)]->process (x, y, n, p, bpm); return true; }
        double cx[kMaxTick], cy[kMaxTick]; std::memcpy (cx, x, bytes); std::memcpy (cy, y, bytes);
        units[size_t (u)]->process (x, y, n, p, bpm);
        for (int i = 0; i < n; ++i) { const double g = lerp (f0, f, double (i + 1) / n); x[i] = lerp (cx[i], x[i], g); y[i] = lerp (cy[i], y[i], g); }
        return true;
    };

    const int routing = int (p[FxRouting]);
    if (routing == 0) for (int i = 0; i < count; ++i) run (order[i], l, r);
    else
    {
        // Parallel: every active unit hears the input; Split Pairs: slots 1+2, 3+4, 5+6, 7+8 form serial pairs in parallel.
        const int group = routing == 1 ? 1 : 2; int active = 0;
        std::memset (sl, 0, sizeof sl); std::memset (srr, 0, sizeof srr);
        for (int i = 0; i < count; i += group)
        {
            std::memcpy (tl, l, bytes); std::memcpy (tr, r, bytes); bool any = false;
            for (int j = i; j < std::min (count, i + group); ++j) any = run (order[j], tl, tr) || any;
            if (any) { ++active; for (int k = 0; k < n; ++k) { sl[k] += tl[k]; srr[k] += tr[k]; } }
        }
        if (active > 0) { const double g = 1.0 / std::sqrt (double (active)); for (int k = 0; k < n; ++k) { l[k] = sl[k] * g; r[k] = srr[k] * g; } }
    }

    // Feedback safeguard: band-limited, DC-free, level-tracked and saturated, so the loop cannot run away.
    fbLp[0].setCutoff (6000, sr); fbLp[1].a = fbLp[0].a; const double ec = timeCoef (0.05, sr);
    for (int i = 0; i < n; ++i)
    {
        l[i] = sanitize (l[i]); r[i] = sanitize (r[i]);
        fbEnv += (std::max (std::abs (l[i]), std::abs (r[i])) - fbEnv) * ec; const double g = 1.0 / (1.0 + std::max (0.0, fbEnv - 0.35) * 4.0);
        fb[0].push (0.8 * softClip (fbDc[0].tick (fbLp[0].lp (r[i])) * g)); fb[1].push (0.8 * softClip (fbDc[1].tick (fbLp[1].lp (l[i])) * g)); // cross-fed for width
        const double m = p[FxMix]; l[i] = lerp (dl[i], l[i], m); r[i] = lerp (dr[i], r[i], m);
    }
}
}
