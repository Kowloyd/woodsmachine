#include "wwx/Sequencer.h"
namespace wwx
{
bool euclid (int i, int pulses, int len, int rot) noexcept
{ if (pulses <= 0 || len <= 0) return false; if (pulses >= len) return true; return (((i + rot) % len) * pulses) % len < pulses; }

int quantise (int note, int root, int mask) noexcept
{
    for (int d = 0; d < 12; ++d) { if (mask >> (((note - d - root) % 12 + 12) % 12) & 1) return note - d; if (mask >> (((note + d - root) % 12 + 12) % 12) & 1) return note + d; }
    return note;
}

void Sequencer::reset() noexcept
{ for (auto& e : pend) e.used = false; running = held = false; k = 0; genCycle = -1; beat = 0; laneV.fill (0); active = {}; active.lockDest = 0; playIdx = 0; }

double Sequencer::stepBeat (std::int64_t i) const noexcept { return double (i) * stepLen + ((i & 1) ? p[QSwing] * 0.66 * stepLen : 0.0); }

void Sequencer::start (double at) noexcept
{
    beat = at; running = true; genCycle = -1;
    k = std::max<std::int64_t> (0, std::int64_t (std::floor (at / stepLen)) - 1);
    while (stepBeat (k) < at - 1.0e-6) ++k;
}

void Sequencer::beginBlock (const double* params, const Transport& host, double clockBpm, bool clockRun) noexcept
{
    p = params;
    const int clock = int (p[QClock]);
    const double b = clock == 1 ? p[QBpm] : (clock == 2 ? clockBpm : (host.valid ? host.bpm : p[QBpm]));
    bpm = clamp (sanitize (b), 20.0, 999.0); beatsPerSample = bpm / (60.0 * sr);
    const double nl = divisionBeats (int (p[QDiv]));
    if (nl != stepLen) { stepLen = nl; if (running) { const double at = beat; start (at); } }

    const bool on = p[QOn] > 0.5, transportMode = p[QTrig] < 0.5;
    const bool transportRuns = clock == 1 || (clock == 0 && host.playing) || (clock == 2 && clockRun);
    const bool want = on && (transportMode ? transportRuns : held);
    if (want && ! running) start (transportMode && clock == 0 ? std::max (0.0, host.beat) : 0.0);
    else if (! want && running) { running = false; laneV.fill (0); active.lockDest = 0; }
    if (running && transportMode && clock == 0 && host.playing)
    {
        if (std::abs (host.beat - beat) > 0.02) { for (auto& e : pend) if (e.used && ! e.on) e.at = 0; else e.used = false; start (std::max (0.0, host.beat)); } // loop or locate
        else beat = host.beat;
    }
    const int seed = int (p[QGenSeed]); if (seed != seedSeen) { seedSeen = seed; genCycle = -1; }
}

void Sequencer::setHeld (bool any, int tr) noexcept { held = any; if (any) transpose = tr; }

int Sequencer::nextPending() const noexcept
{ int best = -1; for (int i = 0; i < int (pend.size()); ++i) { const auto& e = pend[size_t (i)]; if (e.used && (best < 0 || e.at < pend[size_t (best)].at || (e.at == pend[size_t (best)].at && ! e.on))) best = i; } return best; }

int Sequencer::samplesUntilEvent (int maximum) const noexcept
{
    const int i = nextPending();
    if (! running) return i >= 0 ? 0 : maximum; // stopped: flush note-offs immediately
    double t = stepBeat (k); if (i >= 0) t = std::min (t, pend[size_t (i)].at);
    const double s = (t - beat) / beatsPerSample;
    return s <= 1.0e-3 ? 0 : (s >= maximum ? maximum : int (std::ceil (s - 1.0e-3)));
}

void Sequencer::schedule (double at, bool on, int note, double vel, int id, double len) noexcept
{ for (auto& e : pend) if (! e.used) { e = { at, on, true, note, id, vel, len }; return; } }

bool Sequencer::popEvent (SeqEvent& e, const PatternData& pat) noexcept
{
    const double eps = beatsPerSample * 2.0e-3;
    for (int guard = 0; guard < 80; ++guard)
    {
        const int i = nextPending();
        if (! running)
        {
            if (i < 0) return false;
            pend[size_t (i)].used = false; if (pend[size_t (i)].on) continue;
            e = { false, pend[size_t (i)].note, 0, pend[size_t (i)].id }; return true;
        }
        if (i >= 0 && pend[size_t (i)].at <= beat + eps && pend[size_t (i)].at <= stepBeat (k) + eps)
        {
            auto q = pend[size_t (i)]; pend[size_t (i)].used = false;
            if (q.on) schedule (q.at + q.len, false, q.note, 0, q.id, 0);
            e = { q.on, q.note, q.vel, q.id }; return true;
        }
        if (stepBeat (k) <= beat + eps) { fireStep (pat); continue; }
        return false;
    }
    return false;
}

void Sequencer::generate (std::int64_t cycle, int len) noexcept
{
    // Rebuild from the seed so a position always yields the same music. Evolution folds after 64 cycles.
    const auto seed = std::uint32_t (p[QGenSeed]) + 1u;
    auto rnd = [seed] (std::int64_t a, int b) { return 0.5 + 0.5 * hashNoise (a * 4096 + b, seed); };
    for (int i = 0; i < 32; ++i) { auto& g = genes[size_t (i)]; g.pitch = rnd (0, i * 8); g.rhythm = rnd (0, i * 8 + 1); g.vel = rnd (0, i * 8 + 2); for (int l = 0; l < 4; ++l) g.lane[l] = 2.0 * rnd (0, i * 8 + 3 + l) - 1.0; }
    const double evolve = p[QGenEvo] * (1.0 - 0.85 * p[QGenRep]), size = p[QGenVar];
    for (std::int64_t c = 1; c <= cycle % 64; ++c)
        for (int i = 0; i < len; ++i)
            if (rnd (c, i * 8) < evolve)
            {
                auto& g = genes[size_t (i)];
                g.pitch = clamp (g.pitch + size * (rnd (c, i * 8 + 1) - 0.5) * 1.6, 0.0, 1.0); g.rhythm = lerp (g.rhythm, rnd (c, i * 8 + 2), size); g.vel = lerp (g.vel, rnd (c, i * 8 + 3), size);
                for (int l = 0; l < 4; ++l) g.lane[l] = lerp (g.lane[l], 2.0 * rnd (c, i * 8 + 4 + l) - 1.0, size);
            }
}

void Sequencer::fireStep (const PatternData& pat) noexcept
{
    const int len = std::clamp (int (p[QLen]), 1, 32); const std::int64_t n = k; const double at = stepBeat (k); ++k;
    const auto seed = std::uint32_t (p[QGenSeed]) + 7u;
    const std::int64_t cycle = n / len; const int pos = int (n % len);
    switch (int (p[QDir]))
    {
        case 1: playIdx = len - 1 - pos; break;
        case 2: { const int per = std::max (1, 2 * len - 2), q = int (n % per); playIdx = q < len ? q : per - q; break; }
        case 3: playIdx = std::min (len - 1, int ((0.5 + 0.5 * hashNoise (n, seed)) * len)); break;
        default: playIdx = pos; break;
    }
    Step s = pat.steps[size_t (playIdx)]; active = s;
    const bool gen = p[QGenOn] > 0.5;
    for (int l = 0; l < 4; ++l) { const int ll = std::clamp (int (p[QLane1 + l]), 1, 32); laneV[size_t (l)] = pat.steps[size_t (n % ll)].lane[size_t (l)]; }
    bool on = s.on; int note = 60 + s.note;
    if (p[QEucOn] > 0.5) on = euclid (playIdx, int (p[QEucPulse]), len, int (p[QEucRot]));
    double prob = s.prob * p[QProb];
    if (gen)
    {
        if (cycle != genCycle) { generate (cycle, len); genCycle = cycle; }
        const Gene& g = genes[size_t (playIdx)];
        // Metric weight: down-beats first at low complexity, free placement at high complexity.
        const double metric = playIdx % 8 == 0 ? 1.0 : (playIdx % 4 == 0 ? 0.8 : (playIdx % 2 == 0 ? 0.5 : 0.2));
        on = lerp (0.75 * metric + 0.25 * g.rhythm, g.rhythm, p[QGenCplx]) > 1.0 - p[QGenDens];
        const double arch = 0.5 + 0.42 * std::sin (kTwoPi * (double (playIdx) / len + 0.13 * double (cycle % 8)));
        const int lo = int (std::min (p[QGenLo], p[QGenHi])), hi = int (std::max (p[QGenLo], p[QGenHi])), mask = scaleMask (int (p[QScale])), root = int (p[QRoot]);
        note = quantise (int (std::lround (lerp (lo, hi, clamp (lerp (arch, g.pitch, p[QGenRand]), 0.0, 1.0)))), root, mask);
        while (note > hi && note - 12 >= lo) note -= 12;
        while (note < lo && note + 12 <= hi) note += 12;
        s.vel = float (0.45 + 0.55 * g.vel); s.gate = float (0.3 + 1.4 * g.rhythm * (1.0 - 0.5 * p[QGenCplx])); prob = p[QGenProb];
        s.ratchet = p[QGenCplx] > 0.55 && g.vel > 1.15 - 0.4 * p[QGenCplx] ? 2 + int (g.rhythm * 2.0) : 1;
        for (int l = 0; l < 4; ++l) laneV[size_t (l)] = clamp (laneV[size_t (l)] + g.lane[l] * (0.3 + 0.7 * p[QGenRand]), -1.0, 1.0);
    }
    else if (int (p[QScale]) > 0) note = quantise (note, int (p[QRoot]), scaleMask (int (p[QScale])));
    if (! on || 0.5 + 0.5 * hashNoise (n * 3 + 1, seed) >= prob) { if (prob < 1.0e-9 || ! on) active.lockDest = s.on || gen ? active.lockDest : 0; return; }
    note = std::clamp (note + (p[QTrig] > 0.5 ? transpose : 0), 0, 127);
    const int r = std::clamp (s.ratchet, 1, 8); const double sub = stepLen / r;
    for (int i = 0; i < r; ++i) schedule (at + i * sub, true, note, s.vel * (1.0 - 0.08 * i), nextId++, std::max (beatsPerSample * 32, sub * clamp (s.gate * p[QGate], 0.02, 8.0)));
    if (nextId > 1 << 28) nextId = 1;
}
}
