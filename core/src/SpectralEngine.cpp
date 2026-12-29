#include "wwx/SpectralEngine.h"
namespace wwx
{
namespace { inline double wrapPhase (double p) noexcept { return p - kTwoPi * std::round (p / kTwoPi); } }

SpectralPlans::SpectralPlans()
{
    for (size_t i = 0; i < kSizes; ++i)
    {
        const int n = kMinSize << i;
        fft[i] = std::make_unique<RealFft> (n);
        window[i].resize (size_t (n));
        for (int k = 0; k < n; ++k) window[i][size_t (k)] = 0.5 - 0.5 * std::cos (kTwoPi * k / n);
    }
}

void SpectralEngine::prepare (double s, const SpectralPlans* p)
{
    sr = s; plans = p;
    const auto n = size_t (SpectralPlans::kMaxSize), b = size_t (SpectralPlans::kMaxBins);
    for (auto* v : { &inRing, &outRing, &buf, &work }) v->assign (n, 0.0);
    for (auto* v : { &re, &im, &mag, &frq, &pha, &lastPha, &hold, &holdF, &out, &outF, &outP, &env, &env2, &synPha, &fbMag, &fbF }) v->assign (b, 0.0);
    prefix.assign (b + 1, 0.0); peaks.assign (b, 0);
    histM.assign (b * kHistory, 0.0f); histF.assign (b * kHistory, 0.0f);
    reset (0, 1);
}

void SpectralEngine::reset (int voice, std::uint32_t seed) noexcept
{
    rng.seed (seed);
    for (auto* v : { &inRing, &outRing, &lastPha, &hold, &holdF, &synPha, &fbMag, &fbF }) std::fill (v->begin(), v->end(), 0.0);
    w = 0; framesSeen = 0; histW = 0; readAge = 0; wasVocoder = false;
    count = (voice * hop) / kMaxVoices; // stagger the FFT load of simultaneous voices
}

void SpectralEngine::setControls (const SpectralControls& nc, double noteHz) noexcept
{
    const bool resize = nc.fftOrderIndex != idx || (SpectralPlans::kMinSize << std::clamp (nc.fftOrderIndex, 0, 3)) != size;
    c = nc; hz = noteHz;
    if (resize)
    {
        idx = std::clamp (nc.fftOrderIndex, 0, 3); size = SpectralPlans::kMinSize << idx; bins = size / 2 + 1;
        for (auto* v : { &inRing, &outRing, &lastPha, &hold, &holdF, &synPha, &fbMag, &fbF }) std::fill (v->begin(), v->end(), 0.0);
        w = 0; framesSeen = 0; histW = 0; readAge = 0;
    }
    hop = size / (c.overlapIndex == 1 ? 8 : 4);
}

void SpectralEngine::render (const double* in, double* o, int n) noexcept
{
    const int mask = size - 1;
    for (int i = 0; i < n; ++i)
    {
        inRing[size_t (w)] = in[i];
        o[i] = outRing[size_t (w)]; outRing[size_t (w)] = 0;
        w = (w + 1) & mask;
        if (++count >= hop) { count = 0; frame(); }
    }
}

void SpectralEngine::analyse() noexcept
{
    const auto& win = plans->window[size_t (idx)]; const int mask = size - 1;
    for (int k = 0; k < size; ++k) buf[size_t (k)] = inRing[size_t ((w + k) & mask)] * win[size_t (k)];
    plans->fft[size_t (idx)]->forward (buf.data(), re.data(), im.data(), work.data());
    const double expect = kTwoPi * hop / size, inv = size / (kTwoPi * hop);
    for (int k = 0; k < bins; ++k)
    {
        const size_t i = size_t (k);
        mag[i] = std::sqrt (re[i] * re[i] + im[i] * im[i]);
        if (mag[i] > 1.0e-9) { pha[i] = std::atan2 (im[i], re[i]); frq[i] = k + wrapPhase (pha[i] - lastPha[i] - expect * k) * inv; }
        else { pha[i] = 0; frq[i] = k; }
        lastPha[i] = pha[i];
    }
}

void SpectralEngine::readHistory() noexcept
{
    float* m = &histM[size_t (histW * SpectralPlans::kMaxBins)]; float* f = &histF[size_t (histW * SpectralPlans::kMaxBins)];
    for (int k = 0; k < bins; ++k) { m[k] = float (mag[size_t (k)]); f[k] = float (frq[size_t (k)]); }
    const int newest = histW; histW = (histW + 1) % kHistory; framesSeen = std::min (framesSeen + 1, 1 << 20);

    // Time stretch reads the past more slowly than it was written; the read head jumps back to "now" when history runs out.
    readAge = c.stretch > 0.001 ? readAge + c.stretch : readAge * 0.7;
    const double avail = std::min (framesSeen - 1, kHistory - 2);
    if (readAge > avail) readAge = c.stretch > 0.001 ? avail * 0.15 : avail;
    const double age = clamp (readAge + c.pos * avail, 0.0, std::max (0.0, avail));
    if (age < 0.01) return;
    const int a = int (age); const double fr = age - a;
    const float* m0 = &histM[size_t (((newest - a + kHistory) % kHistory) * SpectralPlans::kMaxBins)]; const float* f0 = &histF[size_t (((newest - a + kHistory) % kHistory) * SpectralPlans::kMaxBins)];
    const float* m1 = &histM[size_t (((newest - a - 1 + 2 * kHistory) % kHistory) * SpectralPlans::kMaxBins)];
    for (int k = 0; k < bins; ++k) { mag[size_t (k)] = lerp (m0[k], m1[k], fr); frq[size_t (k)] = f0[k]; }
}

void SpectralEngine::smoothEnvelope (const double* m, double* e, int radius) noexcept
{
    prefix[0] = 0; for (int k = 0; k < bins; ++k) prefix[size_t (k + 1)] = prefix[size_t (k)] + m[k];
    for (int k = 0; k < bins; ++k) { const int a = std::max (0, k - radius), b = std::min (bins, k + radius + 1); e[k] = (prefix[size_t (b)] - prefix[size_t (a)]) / (b - a) + 1.0e-12; }
}

void SpectralEngine::sustain() noexcept
{
    // Blur and freeze share one leaky integrator; freeze closes its input completely.
    const double frameSec = hop / sr, blurT = c.blur * c.blur * 6.0;
    double keep = c.blur > 0.001 ? std::exp (-frameSec / (0.01 + blurT)) : 0.0;
    const bool settled = framesSeen * frameSec > 0.18; // let the attack in before a note can freeze
    if (settled && c.freeze > 0) keep = lerp (keep, 1.0, smooth (c.freeze));
    if (framesSeen < 2) keep = 0;
    if (keep > 0.0 || c.feedback > 0.001)
    {
        const double fb = c.feedback, comp = 1.0 - 0.65 * fb;
        for (int k = 0; k < bins; ++k)
        {
            const size_t i = size_t (k);
            double m = mag[i], f = frq[i];
            if (fb > 0.001) { const double g = fb * fbMag[i]; if (g > m) f = fbF[i]; m = (m + g) * comp; }
            if (m > hold[i] * 0.5 && keep < 0.9999) holdF[i] = f;
            hold[i] = hold[i] * keep + m * (1.0 - keep);
            mag[i] = hold[i]; frq[i] = holdF[i];
        }
    }
    else for (int k = 0; k < bins; ++k) { hold[size_t (k)] = mag[size_t (k)]; holdF[size_t (k)] = frq[size_t (k)]; }

    if (c.smear > 0.001)
    {
        const int rad = 1 + int (c.smear * c.smear * bins * 0.05);
        smoothEnvelope (mag.data(), env.data(), rad);
        const double dry = 1.0 - c.smear;
        for (int k = 0; k < bins; ++k) { const size_t i = size_t (k); mag[i] = mag[i] * dry + env[i] * c.smear * 1.6; frq[i] += c.smear * rng.bi() * 0.7; }
    }
    double top = 0; for (int k = 0; k < bins; ++k) top = std::max (top, mag[size_t (k)]);
    if (c.gate > 0.001)
    {
        const double thr = top * dbToGain (-72.0 + 66.0 * c.gate);
        for (int k = 0; k < bins; ++k) { double& m = mag[size_t (k)]; const double r = m / (thr + 1.0e-12); if (r < 1.0) m *= r * r * r; }
    }
    if (c.partials > 0.001)
    {
        int n = 0;
        for (int k = 2; k < bins - 2; ++k) { const double m = mag[size_t (k)]; if (m > top * 1.0e-4 && m >= mag[size_t (k - 1)] && m > mag[size_t (k + 1)] && m > mag[size_t (k - 2)] && m > mag[size_t (k + 2)]) peaks[size_t (n++)] = k; }
        const int keepN = std::max (1, int (std::round (48.0 * std::pow (1.0 / 48.0, c.partials))));
        if (n > keepN) std::nth_element (peaks.begin(), peaks.begin() + keepN, peaks.begin() + n, [this] (int a, int b) { return mag[size_t (a)] > mag[size_t (b)]; });
        std::fill (env.begin(), env.begin() + bins, 0.0);
        for (int p = 0; p < std::min (n, keepN); ++p) for (int d = -2; d <= 2; ++d) env[size_t (peaks[size_t (p)] + d)] = 1.0;
        const double leak = std::max (0.0, 1.0 - c.partials * 6.0);
        for (int k = 0; k < bins; ++k) mag[size_t (k)] *= std::max (env[size_t (k)], leak);
    }
}

void SpectralEngine::morphSpectrum() noexcept
{
    if (c.morphA == 0 && c.morph < 0.001) return;
    // Both ends are partial structures on the note's fundamental. Amplitudes interpolate logarithmically,
    // partial frequencies linearly and onsets per partial, so spectra glide instead of cross-fading.
    const double binHz = sr / size, t = framesSeen * hop / sr, f0 = std::max (hz, 20.0);
    double energy = 0; for (int k = 1; k < bins; ++k) energy += mag[size_t (k)] * mag[size_t (k)];
    const double loud = std::sqrt (energy);
    const int rad = std::max (2, int (f0 / binHz * 0.5));
    std::fill (out.begin(), out.begin() + bins, 0.0); std::copy (frq.begin(), frq.begin() + bins, outF.begin());
    std::array<double, 64> a, fr; int n = 0; double sum = 0;
    static const double lobe[5] { 0.18, 0.72, 1.0, 0.72, 0.18 };
    for (int h = 1; h <= 64; ++h)
    {
        auto side = [&] (int src, double& amp, double& ratio)
        {
            if (src > 0) { amp = profileAmplitude (src - 1, h, f0) * (1.0 - std::exp (-t / profileOnset (src - 1, h))); ratio = profileRatio (src - 1, h); return; }
            const int k0 = int (h * f0 / binHz + 0.5); double p = 0; int at = k0;
            for (int k = std::max (1, k0 - std::min (rad, 4)); k <= std::min (bins - 1, k0 + std::min (rad, 4)); ++k) if (mag[size_t (k)] > p) { p = mag[size_t (k)]; at = k; }
            amp = loud > 1.0e-9 ? p / loud : 0.0; ratio = p > 0 ? clamp (frq[size_t (at)] * binHz / f0, h - 0.5, h + 0.5) : h;
        };
        double aa, ra, ab, rb; side (c.morphA, aa, ra); side (c.morphB, ab, rb);
        const double ratio = lerp (ra, rb, c.morph), f = ratio * f0 / binHz;
        if (f > bins - 4) break;
        a[size_t (n)] = std::exp (lerp (std::log (aa + 1.0e-4), std::log (ab + 1.0e-4), c.morph)); fr[size_t (n)] = f; sum += a[size_t (n)] * a[size_t (n)]; ++n;
    }
    const double g = loud / std::sqrt (sum * 2.1 + 1.0e-12);
    // With a live source the input's non-harmonic residue (breath, attacks) stays and fades with the morph.
    const double residue = c.morphA == 0 ? 1.0 - c.morph : 0.12;
    for (int k = 0; k < bins; ++k) out[size_t (k)] = mag[size_t (k)] * residue;
    const double tone = c.morphA == 0 ? smooth (clamp (c.morph * 3.0, 0.0, 1.0)) : 1.0;
    for (int i = 0; i < n; ++i)
    {
        const int k0 = int (fr[size_t (i)] + 0.5);
        for (int d = -2; d <= 2; ++d)
        {
            const int k = k0 + d; if (k < 1 || k >= bins) continue;
            const double m = a[size_t (i)] * g * lobe[d + 2] * tone;
            if (m > out[size_t (k)]) outF[size_t (k)] = fr[size_t (i)];
            out[size_t (k)] = std::max (out[size_t (k)], m);
        }
    }
    std::copy (out.begin(), out.begin() + bins, mag.begin()); std::copy (outF.begin(), outF.begin() + bins, frq.begin());
}

void SpectralEngine::remap() noexcept
{
    const double ratio = semis (c.pitch), nyq = bins - 1, f0 = std::max (hz, 20.0) * size / sr;
    const bool formant = std::abs (c.formant) > 0.01, warp = std::abs (c.warp) > 0.001, series = c.harm > 0.001 || c.inharm > 0.001;
    if (formant)
    {
        smoothEnvelope (mag.data(), env.data(), std::max (3, int (f0)));
        const double r = semis (-c.formant);
        for (int k = 0; k < bins; ++k) { const double x = k * r; const int j = int (x); const double e = j < bins - 1 ? lerp (env[size_t (j)], env[size_t (j + 1)], x - j) : 1.0e-9; env2[size_t (k)] = e; }
        for (int k = 0; k < bins; ++k) mag[size_t (k)] *= std::min (40.0, env2[size_t (k)] / env[size_t (k)]);
    }
    std::fill (out.begin(), out.begin() + bins, 0.0); std::fill (outP.begin(), outP.begin() + bins, 0.0);
    for (int k = 0; k < bins; ++k) outF[size_t (k)] = k;
    const double warpExp = std::exp2 (-c.warp);
    for (int k = 1; k < bins; ++k)
    {
        const double m = mag[size_t (k)]; if (m < 1.0e-9) continue;
        double f = frq[size_t (k)], g = f;
        if (series && f > 0.3 * f0)
        {
            const double h = std::max (1.0, std::round (f / f0));
            g = lerp (g, h * f0, c.harm);
            g = lerp (g, f0 * std::pow (h, 1.0 + 0.45 * c.inharm) * (1.0 + 0.04 * c.inharm * hashNoise (std::int64_t (h), 99)), c.inharm > 0.001 ? smooth (c.inharm) : 0.0);
        }
        g *= ratio;
        if (warp && g > 0) g = nyq * std::pow (g / nyq, warpExp);
        const int nb = int (std::lround (k + (g - f)));
        if (nb < 1 || nb >= bins) continue;
        const size_t j = size_t (nb);
        if (m > out[j]) { outF[j] = g; outP[j] = pha[size_t (k)]; }
        out[j] = std::sqrt (out[j] * out[j] + m * m);
    }
}

void SpectralEngine::resynthesise (bool vocoder) noexcept
{
    if (vocoder)
    {
        const double adv = kTwoPi * hop / size;
        if (! wasVocoder) for (int k = 0; k < bins; ++k) synPha[size_t (k)] = outP[size_t (k)] - adv * outF[size_t (k)];
        for (int k = 0; k < bins; ++k) synPha[size_t (k)] = wrapPhase (synPha[size_t (k)] + adv * outF[size_t (k)]);
        // Identity phase locking: bins around each peak keep their analysed phase relation to it.
        if (c.smear < 0.3 && c.freeze < 0.3 && c.stretch < 0.01 && c.pos < 0.01 && c.morph < 0.01 && c.morphA == 0)
            for (int k = 2; k < bins - 2; ++k)
            {
                const double m = out[size_t (k)];
                if (m > 1.0e-7 && m >= out[size_t (k - 1)] && m > out[size_t (k + 1)])
                    for (int d : { -2, -1, 1, 2 }) { const size_t j = size_t (k + d); if (out[j] < m) synPha[j] = synPha[size_t (k)] + outP[j] - outP[size_t (k)]; }
            }
        else if (c.morphA > 0 || c.morph > 0.01 || c.freeze >= 0.3 || c.stretch >= 0.01)
            for (int k = 2; k < bins - 2; ++k)
            {
                const double m = out[size_t (k)];
                if (m > 1.0e-7 && m >= out[size_t (k - 1)] && m > out[size_t (k + 1)])
                    for (int d : { -1, 1 }) { const size_t j = size_t (k + d); if (out[j] < m) synPha[j] = synPha[size_t (k)] + kPi; } // main-lobe sign alternation of a Hann window
            }
        for (int k = 0; k < bins; ++k) { re[size_t (k)] = out[size_t (k)] * std::cos (synPha[size_t (k)]); im[size_t (k)] = out[size_t (k)] * std::sin (synPha[size_t (k)]); }
    }
    im[0] = im[size_t (bins - 1)] = 0;
    std::copy (out.begin(), out.begin() + bins, fbMag.begin()); std::copy (outF.begin(), outF.begin() + bins, fbF.begin());
    plans->fft[size_t (idx)]->inverse (re.data(), im.data(), buf.data(), work.data());
    const auto& win = plans->window[size_t (idx)]; const int mask = size - 1; const double g = hop / (size * 0.375); // sum of squared Hann windows
    for (int k = 0; k < size; ++k) outRing[size_t ((w + k) & mask)] += sanitize (buf[size_t (k)]) * win[size_t (k)] * g;
}

void SpectralEngine::frame() noexcept
{
    analyse();
    const bool active = c.freeze > 0.001 || c.pos > 0.001 || c.stretch > 0.001 || std::abs (c.pitch) > 0.01 || std::abs (c.formant) > 0.01 || c.harm > 0.001 || c.inharm > 0.001
        || c.blur > 0.001 || c.smear > 0.001 || c.partials > 0.001 || c.gate > 0.001 || c.feedback > 0.001 || std::abs (c.warp) > 0.001 || c.morph > 0.001 || c.morphA > 0;
    readHistory(); sustain();
    if (active) { morphSpectrum(); remap(); }
    else { std::copy (mag.begin(), mag.begin() + bins, out.begin()); std::copy (frq.begin(), frq.begin() + bins, outF.begin()); std::copy (pha.begin(), pha.begin() + bins, synPha.begin()); }
    resynthesise (active); // when neutral, re/im still hold the untouched transform: bit-transparent apart from latency
    wasVocoder = true;
    if (tap != nullptr) publish();
}

void SpectralEngine::publish() noexcept
{
    const double norm = 4.0 / size, lo = 30.0, hi = std::min (20000.0, sr * 0.5), span = std::log (hi / lo);
    for (int b = 0; b < SpectrumTap::kBands; ++b)
    {
        const double f0 = lo * std::exp (span * b / SpectrumTap::kBands) * size / sr, f1 = lo * std::exp (span * (b + 1) / SpectrumTap::kBands) * size / sr;
        double m = 0; for (int k = int (f0); k <= std::min (bins - 1, int (f1)); ++k) m = std::max (m, out[size_t (k)]);
        tap->db[size_t (b)].store (float (20.0 * std::log10 (m * norm + 1.0e-7)), std::memory_order_relaxed);
    }
    tap->frame.fetch_add (1, std::memory_order_release);
}
}
