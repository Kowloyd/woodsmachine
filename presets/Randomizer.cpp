#include "Randomizer.h"
#include <initializer_list>
namespace wwx
{
namespace
{
bool any (int p, std::initializer_list<int> l) noexcept { for (int x : l) if (x == p) return true; return false; }
bool within (int p, int a, int b) noexcept { return p >= a && p <= b; }
bool technical (int p) noexcept { return any (p, { MasterVol, Tune, Polyphony, PbRange, MpeOn, MpeRange, Quality, OsPhys, OsFx, KeySwitch, SLatComp, CcA, CcB, QClock, QTrig, QBpm }); }

void drawMatrix (PresetData& d, double amount, Rng& r)
{
    const int sources = kNumSources - 1, dests = int (ParamTable::get().destinations().size()) - 1, wanted = 3 + int (r.uni() * (3 + 9 * amount));
    for (int i = 0; i < kNumMatrix; ++i)
    {
        double* m = &d.values[size_t (mat (i, xOn))]; m[xOn] = 1; m[xSrc] = m[xDst] = m[xAmt] = 0; if (i >= wanted) continue;
        // Half of the connections use sources that move by themselves, so the result is alive without a controller.
        m[xSrc] = r.uni() < 0.5 ? srcLfo1 + int (r.uni() * 16) : 1 + int (r.uni() * sources); m[xDst] = 1 + int (r.uni() * dests);
        m[xAmt] = r.bi() * (0.15 + 0.55 * amount); m[xPol] = int (r.uni() * 3); m[xCurve] = int (r.uni() * 5); m[xSmooth] = r.uni() * 0.6;
    }
    for (auto& c : d.extra.curves) { double v = r.bi(); for (auto& x : c) { if (r.uni() < 0.35) v = r.bi(); x = float (v); } }
}

void drawPattern (PresetData& d, double amount, bool locks, Rng& r)
{
    const int dests = int (ParamTable::get().destinations().size()) - 1;
    for (auto& s : d.extra.pattern.steps)
    {
        if (r.uni() > 0.25 + 0.75 * amount) continue;
        s.on = r.uni() < 0.72; s.note = quantise (60 + int (r.uni() * 25) - 12, int (d.values[QRoot]), scaleMask (int (d.values[QScale]))) - 60; s.vel = float (0.45 + 0.55 * r.uni()); s.gate = float (0.2 + 0.9 * r.uni());
        s.prob = r.uni() < 0.7 ? 1.0f : float (0.4 + 0.5 * r.uni()); s.ratchet = r.uni() < 0.85 ? 1 : 2 + int (r.uni() * 4); for (auto& l : s.lane) l = float (r.bi());
        s.lockDest = locks && r.uni() < 0.12 * amount ? 1 + int (r.uni() * dests) : 0; s.lockValue = float (r.uni());
    }
}

PresetData draw (const PresetData& in, RandomScope scope, double amount, Rng& r)
{
    const auto& t = ParamTable::get(); PresetData d = in; const bool all = scope == RandomScope::Everything, musical = scope == RandomScope::Musical;
    for (int i = 0; i < kMat0; ++i)
    {
        if (! randomizes (scope, i)) continue; const auto& p = t[i]; double& v = d.values[size_t (i)];
        if (p.kind == ParamKind::Linear || p.kind == ParamKind::Log)
        {
            const double n = p.toNorm (v); v = p.fromNorm (musical ? clamp (n + amount * 0.5 * (r.uni() + r.uni() - 1.0), 0.0, 1.0) : lerp (n, r.uni(), amount));
        }
        else if (r.uni() < (musical ? amount * 0.35 : 0.25 + 0.75 * amount)) v = p.min + std::floor (r.uni() * (p.max - p.min + 1));
    }
    if (all || scope == RandomScope::Modulation) drawMatrix (d, amount, r);
    if (all || musical || scope == RandomScope::Sequencer) drawPattern (d, amount, all || scope == RandomScope::Sequencer, r);

    // Guard rails: keep notes on the keyboard's side of audible and let every note start within reach.
    auto& v = d.values; const auto e = [] (EnvField f) { return size_t (env (0, f)); };
    if (all) { v[VoicePitch] = std::round (clamp (v[VoicePitch], -12.0, 12.0)); v[Transpose] = clamp (v[Transpose], -12.0, 12.0); v[VoiceLevel] = std::max (v[VoiceLevel], 0.6); }
    if (all || musical || scope == RandomScope::Modulation) { v[e (eA)] = std::min (v[e (eA)], 1500.0); v[e (eS)] = std::max (v[e (eS)], 0.25); v[e (eR)] = std::min (v[e (eR)], 8000.0); }
    switch (scope)
    {
        case RandomScope::Physical: v[EngAOn] = 1; break;
        case RandomScope::Air: v[EngBOn] = 1; break;
        case RandomScope::Spectral: v[EngCOn] = 1; break;
        case RandomScope::Experimental: v[EngDOn] = 1; break;
        case RandomScope::Sequencer: v[QOn] = 1; break;
        case RandomScope::Effects: break;
        default: if (v[EngAOn] + v[EngBOn] + v[EngDOn] < 0.5) v[r.uni() < 0.5 ? EngAOn : EngDOn] = 1; break;
    }
    if (musical) { for (int on : { int (GdlOn), int (SdlOn), int (DstOn), int (FldOn) }) if (r.uni() < 0.5) v[size_t (on)] = 0; if (v[EngAOn] > 0.5) v[EngALevel] = std::max (v[EngALevel], 0.4); }
    return d;
}
}

bool randomizes (RandomScope s, int p) noexcept
{
    if (p < 0 || p >= kNumParams || technical (p)) return false;
    switch (s)
    {
        case RandomScope::Everything: return true;
        case RandomScope::Musical: return p < kMat0 && ! any (p, { Transpose, Tuning, VoicePitch, VoiceLevel, VoicePan, Steal, SFft, SOver, RevFreeze, SFreeze, FxFb, EngFb, VelSens, GlideTime, GlideMode, VoiceMode, Unison });
        case RandomScope::Physical: return within (p, PInst, PMpVent) || any (p, { XDA, XBA });
        case RandomScope::Air: return within (p, AMode, ARel) || p == XAB;
        case RandomScope::Spectral: return within (p, SInA, SMorph);
        case RandomScope::Experimental: return within (p, EReson, MModDepth) || within (p, kOsc0, kFxSlot0 - 1) || p == XAD;
        case RandomScope::Modulation: return within (p, Rnd1Rate, EfRel) || p >= kLfo0;
        case RandomScope::Sequencer: return within (p, QOn, QGenSeed);
        case RandomScope::Effects: return within (p, FxRouting, ResMix) || within (p, kFxSlot0, kLfo0 - 1);
    }
    return false;
}

Audition audition (const PresetData& d)
{
    constexpr double sr = 44100; auto synth = std::make_unique<Synth>(); synth->prepare (sr); for (int i = 0; i < kNumParams; ++i) synth->setParam (i, d.values[size_t (i)]); synth->setParam (Quality, 0); synth->extra().publish (d.extra);
    std::vector<double> l (441), r (441); Audition a; AudioIO io; io.main[0] = l.data(); io.main[1] = r.data(); io.samples = 441; Transport t { 120, 0, true, true }; double sum = 0; const MidiEvent on { 0, MidiType::NoteOn, 0, 60, 0.8 };
    for (int b = 0; b < 220; ++b)
    {
        synth->process (io, &on, b == 0 ? 1 : 0, t); t.beat += 0.02;
        for (size_t i = 0; i < 441; ++i) { if (! std::isfinite (l[i]) || ! std::isfinite (r[i])) a.finite = false; sum += 0.5 * (l[i] * l[i] + r[i] * r[i]); a.peak = std::max ({ a.peak, std::abs (l[i]), std::abs (r[i]) }); }
        if (b % 10 == 9) { a.loudness = std::max (a.loudness, std::sqrt (sum / 4410.0)); sum = 0; }
    }
    return a;
}

PresetData randomized (const PresetData& in, RandomScope scope, double amount, std::uint32_t seed)
{
    amount = clamp (amount, 0.0, 1.0); PresetData best = in; double bestLoudness = -1;
    for (std::uint32_t attempt = 0; attempt < 8; ++attempt)
    {
        Rng r (seed * 97u + attempt * 7919u + 13u); auto d = draw (in, scope, amount, r); auto& vol = d.values[MasterVol];
        // Trim twice: the output knee compresses, so one step cannot reach the target from a hot patch.
        Audition a; for (int pass = 0; pass < 2; ++pass)
        {
            a = audition (d); if (! a.finite || a.loudness < 1.0e-5) break;
            double gain = 0; if (a.loudness > 0.16 || a.peak > 0.8) gain = std::min (20 * std::log10 (0.11 / a.loudness), 20 * std::log10 (0.7 / a.peak)); else if (a.loudness < 0.05) gain = 20 * std::log10 (0.09 / a.loudness);
            if (std::abs (gain) < 0.5) break; vol = clamp (vol + gain, -40.0, 6.0);
        }
        if (! a.finite) continue;
        if (a.loudness > bestLoudness) { best = d; bestLoudness = a.loudness; }
        if (audition (d).loudness > 0.012) return d;
    }
    return best;
}
}
