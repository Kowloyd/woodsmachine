#include "wwx/Synth.h"
#include "wwx/Platform.h"
namespace wwx
{
Synth::Synth() : params (size_t (kNumParams)), frame (size_t (kNumParams))
{
    const auto& t = ParamTable::get(); for (int i = 0; i < kNumParams; ++i) params[size_t (i)] = t[i].def;
    frame = params;
}

void Synth::prepare (double s)
{
    sr = clamp (s, 8000.0, 384000.0);
    for (int i = 0; i < kMaxVoices; ++i) voices[size_t (i)].prepare (sr, i, &plans);
    seq.prepare (sr); fx.prepare (sr);
    for (auto& a : align) a.allocate (SpectralPlans::kMaxSize + 16);
    for (auto& e : alignEng) for (auto& a : e) a.allocate (SpectralPlans::kMaxSize + 16);
    for (auto& d : outDc) d.setCutoff (5, sr);
    reset();
}

void Synth::reset() noexcept
{
    for (auto& v : voices) v.kill();
    seq.reset(); fx.reset(); globalMatrix.reset();
    for (auto& a : align) a.clear(); for (auto& e : alignEng) for (auto& a : e) a.clear(); for (auto& d : outDc) d.reset();
    channels.fill ({}); cc.fill (0); cc[11] = 1.0; heldCount = 0; lastHeld = -1; articulationOverride = -1; sustain = seqLatched = false; lastPitch = -1; follower = 0; lastSrc.fill (0); seedCounter = 1; counter = 0; tuningSeen = -1;
    ctx.lfoPhase.fill (0); clockTicks = 0; clockRunning = false; volSm = dbToGain (params[MasterVol]);
}

int Synth::activeVoices() const noexcept { int n = 0; for (const auto& v : voices) n += v.active(); return n; }
void Synth::refreshTuning() noexcept { const int t = int (params[Tuning]); if (t == tuningSeen) return; tuningSeen = t; tuning = t == 10 ? exchange.read().customTuning : builtInTuning (t); }

// ---------------------------------------------------------------- voice manager
Voice& Synth::allocate() noexcept
{
    const int limit = std::clamp (int (params[Polyphony]), 1, kMaxVoices); int inUse = 0; Voice* freeV = nullptr;
    for (auto& v : voices) { if (v.active()) ++inUse; else if (freeV == nullptr) freeV = &v; }
    if (freeV != nullptr && inUse < limit) return *freeV;
    // Deterministic choice: released voices first (quietest), then by the selected priority, ties by age.
    Voice* best = nullptr; double bestScore = 1e300; const int mode = int (params[Steal]);
    for (auto& v : voices)
    {
        if (! v.active()) continue; double s;
        if (v.releasing()) s = -1.0e9 + v.loudness();
        else switch (mode) { case 1: s = v.loudness(); break; case 2: s = v.info().note; break; case 3: s = -v.info().note; break; default: s = double (v.order); break; }
        if (best == nullptr || s < bestScore || (s == bestScore && v.order < best->order)) { best = &v; bestScore = s; }
    }
    return best != nullptr ? *best : voices[0];
}

void Synth::triggerPoly (int note, int ch, double vel, bool isSeq, int id, double detune, double pan) noexcept
{
    const int gm = int (params[GlideMode]); const bool glide = lastPitch >= 0 && (gm == 2 || (gm == 1 && heldCount > 1));
    Voice& v = allocate(); NoteStart n; n.note = note; n.channel = ch; n.id = id; n.velocity = vel; n.detune = detune; n.uniPan = pan; n.fromSequencer = isSeq; n.glideFrom = glide ? lastPitch : -1; n.seed = ++seedCounter;
    v.order = ++counter; v.start (n, ctx);
}

void Synth::playMono (int note, int ch, double vel, bool isSeq, int id, bool overlapping) noexcept
{
    const int mode = int (params[VoiceMode]), gm = int (params[GlideMode]); const bool glide = lastPitch >= 0 && (gm == 2 || (gm == 1 && overlapping));
    const int count = mode == 3 ? std::min (int (params[Unison]), int (params[Polyphony])) : 1;
    // Reuse the sounding group when it has the right size; otherwise start a new one.
    Voice* group[kMaxVoices]; int g = 0; for (auto& v : voices) if (v.active() && ! v.releasing()) group[g++] = &v;
    const bool keep = g == count && overlapping;
    if (! keep) for (int i = 0; i < g; ++i) group[i]->release();
    for (int i = 0; i < count; ++i)
    {
        const double spread = count > 1 ? 2.0 * i / (count - 1) - 1.0 : 0.0;
        NoteStart n; n.note = note; n.channel = ch; n.id = id; n.velocity = vel; n.detune = spread; n.uniPan = count > 1 ? (i & 1 ? 1.0 : -1.0) * (0.3 + 0.7 * std::abs (spread)) : 0.0; n.fromSequencer = isSeq; n.glideFrom = glide ? lastPitch : -1; n.seed = ++seedCounter;
        Voice& v = keep ? *group[i] : allocate(); v.order = ++counter;
        if (keep) v.changeNote (n, mode != 2); else v.start (n, ctx);
    }
}

void Synth::noteOn (int note, int ch, double vel, bool isSeq, int id) noexcept
{
    note = std::clamp (note + int (params[Transpose]), 0, 127);
    if (int (params[VoiceMode]) == 0) triggerPoly (note, ch, vel, isSeq, id, 0, 0);
    else
    {
        bool over = false; for (auto& v : voices) over = over || (v.active() && ! v.releasing() && v.keyDown);
        playMono (note, ch, vel, isSeq, id, over);
    }
    lastPitch = note;
}

void Synth::noteOff (int note, int ch, bool isSeq, int id) noexcept
{
    note = std::clamp (note + int (params[Transpose]), 0, 127);
    if (int (params[VoiceMode]) != 0 && ! isSeq && heldCount > 0)
    {
        // Mono modes fall back to the most recent key still held.
        bool sounding = false; for (auto& v : voices) sounding = sounding || (v.active() && ! v.releasing() && v.info().note == note && ! v.info().fromSequencer);
        if (sounding) { const Held h = held[size_t (heldCount - 1)]; const int n = std::clamp (h.note + int (params[Transpose]), 0, 127); playMono (n, h.channel, h.vel, false, 0, true); lastPitch = n; }
        return;
    }
    // Overlapping equal notes: each note-off ends the oldest matching key. Unison groups share one order run.
    Voice* target = nullptr;
    for (auto& v : voices)
        if (v.active() && ! v.releasing() && v.keyDown && v.info().note == note && v.info().fromSequencer == isSeq && (isSeq ? v.info().id == id : v.info().channel == ch))
        {
            if (int (params[VoiceMode]) != 0) { if (sustain && ! isSeq) { v.keyDown = false; v.sustained = true; } else v.release(); continue; }
            if (target == nullptr || v.order < target->order) target = &v;
        }
    if (target != nullptr) { if (sustain && ! isSeq) { target->keyDown = false; target->sustained = true; } else target->release(); }
}

void Synth::releaseAll (bool hard) noexcept { for (auto& v : voices) if (v.active()) { if (hard) v.kill(); else v.release(); } heldCount = 0; seqLatched = false; seq.setHeld (false, 0); }

void Synth::handle (const MidiEvent& e) noexcept
{
    const bool mpe = params[MpeOn] > 0.5; const int ch = std::clamp (e.channel, 0, 15), d = std::clamp (e.data1, 0, 127);
    auto& state = channels[size_t (mpe ? ch : 0)];
    switch (e.type)
    {
        case MidiType::NoteOn:
        {
            if (e.value <= 0.0) { MidiEvent off = e; off.type = MidiType::NoteOff; handle (off); return; }
            if (params[KeySwitch] > 0.5 && d >= 12 && d < 12 + kNumArticulations) { articulationOverride = d - 12; return; } // one key per articulation from MIDI 12
            if (heldCount < 128) held[size_t (heldCount++)] = { d, ch, e.value, ++counter };
            lastHeld = d; seqLatched = true;
            const bool seqEats = params[QOn] > 0.5 && params[QTrig] > 0.5;
            if (seqEats) seq.setHeld (true, d - 60); else noteOn (d, ch, e.value, false, 0);
            break;
        }
        case MidiType::NoteOff:
        {
            for (int i = 0; i < heldCount; ++i) if (held[size_t (i)].note == d && held[size_t (i)].channel == ch) { for (int j = i; j + 1 < heldCount; ++j) held[size_t (j)] = held[size_t (j + 1)]; --heldCount; break; }
            if (! sustain && heldCount == 0) seqLatched = false;
            seq.setHeld (isGateHeld(), heldCount > 0 ? held[size_t (heldCount - 1)].note - 60 : lastHeld - 60);
            noteOff (d, ch, false, 0);
            break;
        }
        case MidiType::PitchBend: state.bend = clamp (e.value, -1.0, 1.0); break;
        case MidiType::ChannelPressure: state.pressure = e.value; break;
        case MidiType::PolyPressure: for (auto& v : voices) if (v.active() && v.info().note == std::clamp (d + int (params[Transpose]), 0, 127) && v.info().channel == ch) v.polyPressure = e.value; break;
        case MidiType::Controller:
            if (d == 74) state.slide = e.value;
            if (d == 64)
            {
                const bool down = e.value >= 0.5;
                if (sustain && ! down) { for (auto& v : voices) if (v.active() && v.sustained) v.release(); sustain = false; if (heldCount == 0) { seqLatched = false; seq.setHeld (false, 0); } }
                sustain = down;
            }
            if (d == 120) { releaseAll (true); break; }
            if (d == 121) { cc.fill (0); cc[11] = 1.0; channels.fill ({}); sustain = false; for (auto& v : voices) if (v.active() && v.sustained) v.release(); break; }
            if (d >= 123) { releaseAll (false); break; }
            cc[size_t (d)] = e.value; break;
        case MidiType::Clock:
            if (++clockTicks > 1 && clockSamples > 0) { const double b = 60.0 * sr / (clockSamples * 24.0); if (b > 15 && b < 600) clockBpm += (b - clockBpm) * (clockTicks < 8 ? 0.6 : 0.08); }
            clockSamples = 0; break;
        case MidiType::Start: clockRunning = true; clockTicks = 0; clockSamples = 0; break;
        case MidiType::Continue: clockRunning = true; break;
        case MidiType::Stop: clockRunning = false; break;
        case MidiType::AllNotesOff: releaseAll (false); break;
    }
}

// ---------------------------------------------------------------- render
void Synth::process (const AudioIO& io, const MidiEvent* ev, int numEv, const Transport& host) noexcept
{
    ScopedNoDenormals noDenormals;
    if (exchange.refresh() && int (params[Tuning]) == 10) tuningSeen = -1;
    refreshTuning();
    const auto& extra = exchange.read();
    const double q = params[Quality] < 0.5 ? 64 : (params[Quality] > 1.5 ? 16 : 32);
    tick = std::clamp (int (q * sr / 48000.0 + 0.5), 8, kMaxTick);
    const int mode = int (params[VoiceMode]); if (mode != voiceModeSeen) { voiceModeSeen = mode; for (auto& v : voices) if (v.active()) v.release(); }

    std::memcpy (frame.data(), params.data(), sizeof (double) * size_t (kNumParams));
    globalMatrix.apply (params.data(), lastSrc, frame.data(), ModScope::Global, 0.0); // zero time: reuse the smoothed modulation
    seq.beginBlock (frame.data(), host, clockBpm, clockRunning);
    ctx.params = params.data(); ctx.tuning = &tuning; ctx.curves = &extra.curves; ctx.bpm = seq.tempo();

    int pos = 0, e = 0;
    while (pos < io.samples)
    {
        while (e < numEv && ev[e].offset <= pos) handle (ev[e++]);
        int len = std::min (tick, io.samples - pos);
        if (e < numEv) len = std::min (len, std::max (1, ev[e].offset - pos));
        int until = seq.samplesUntilEvent (len);
        for (int guard = 0; until == 0 && guard < 128; ++guard)
        {
            SeqEvent s; if (seq.popEvent (s, extra.pattern)) { if (s.on) noteOn (s.note, 0, s.vel, true, s.id); else noteOff (s.note, 0, true, s.id); }
            until = seq.samplesUntilEvent (len);
        }
        len = std::max (1, std::min (len, until));
        renderTick (io, pos, len);
        seq.advance (len); clockSamples += len; pos += len;
    }
    while (e < numEv) handle (ev[e++]);
    tele.voices.store (activeVoices(), std::memory_order_relaxed); tele.step.store (seq.currentStep(), std::memory_order_relaxed); tele.tempo.store (float (seq.tempo()), std::memory_order_relaxed);
}

void Synth::renderTick (const AudioIO& io, int pos, int n) noexcept
{
    const double dt = n / sr; const double* p = params.data();
    // Global sources
    auto& g = globalSrc; g.fill (0);
    g[srcModWheel] = cc[1]; g[srcBreath] = cc[2]; g[srcExpression] = cc[11]; g[srcCcA] = cc[size_t (p[CcA])]; g[srcCcB] = cc[size_t (p[CcB])]; g[srcFollower] = clamp (follower * 2.0, 0.0, 1.0);
    g[srcAftertouch] = g[srcMpePress] = channels[0].pressure; g[srcMpeSlide] = channels[0].slide; g[srcMpePitch] = channels[0].bend;
    for (int i = 0; i < 4; ++i) g[size_t (srcSeq1 + i)] = seq.lane (i);
    ctx.global = g; ctx.master = channels[0]; ctx.mpe = p[MpeOn] > 0.5; ctx.lock = seq.lockedStep(); ctx.articulation = articulationOverride >= 0 && p[KeySwitch] > 0.5 ? articulationOverride : int (p[PArtic]);
    for (int i = 0; i < kNumLfo; ++i) ctx.lfoPhase[size_t (i)] += dt * (p[lfo (i, lSync)] > 0.5 ? ctx.bpm / 60.0 / divisionBeats (int (p[lfo (i, lDiv)])) : p[lfo (i, lRate)]);

    buses.clear (n); Voice* newest = nullptr;
    for (auto& v : voices) if (v.active() && (newest == nullptr || v.order > newest->order)) newest = &v;
    for (auto& v : voices) if (v.active())
    {
        v.spectral().setTap (&v == newest ? &tele.spectrum : nullptr);
        v.render (ctx, channels[size_t (ctx.mpe ? std::clamp (v.info().channel, 0, 15) : 0)], buses, n);
    }

    // Global destinations follow the newest voice's modulators; with no voice sounding, free LFOs keep running.
    SourceValues gs = g;
    if (newest != nullptr) gs = newest->sources();
    else for (int i = 0; i < kNumLfo; ++i) { const double* l = p + lfo (i, lWave); const auto k = size_t (i); gs[size_t (srcLfo1 + i)] = l[lDepth] * lfoWave (int (l[lWave]), ctx.lfoPhase[k] + l[lPhase], l[lPulse], (*ctx.curves)[k], std::uint32_t (i) * 101u + 9u); gs[size_t (srcLfo1R + i)] = l[lDepth] * lfoWave (int (l[lWave]), ctx.lfoPhase[k] + l[lPhase] + l[lStereo], l[lPulse], (*ctx.curves)[k], std::uint32_t (i) * 101u + 9u); }
    std::memcpy (frame.data(), p, sizeof (double) * size_t (kNumParams));
    if (ctx.lock != nullptr) { const auto& t = ParamTable::get(); const auto& d = t.destinations(); if (ctx.lock->lockDest < int (d.size())) { const int x = d[size_t (ctx.lock->lockDest)]; if (t[x].scope == ModScope::Global) frame[size_t (x)] = t[x].fromNorm (ctx.lock->lockValue); } }
    globalMatrix.apply (p, gs, frame.data(), ModScope::Global, dt);
    lastSrc = gs;
    for (int i = 0; i < kNumSources; ++i) tele.source[size_t (i)].store (float (gs[size_t (i)]), std::memory_order_relaxed);

    // Align the zero-latency engines with the spectral path so a chord stays one chord.
    const int lat = latency(); if (lat != alignNow) { alignNow = lat; for (auto& a : align) a.clear(); for (auto& e : alignEng) for (auto& a : e) a.clear(); }
    double outL[kMaxTick], outR[kMaxTick], fxL[kMaxTick], fxR[kMaxTick];
    if (lat > 0)
    {
        double* q[4] { buses.dry[0], buses.dry[1], buses.fx[0], buses.fx[1] };
        for (int c = 0; c < 4; ++c) for (int i = 0; i < n; ++i) { align[c].push (q[c][i]); q[c][i] = align[c].at (lat); }
    }
    for (int i = 0; i < n; ++i) { outL[i] = buses.dry[0][i] + buses.dryC[0][i]; outR[i] = buses.dry[1][i] + buses.dryC[1][i]; fxL[i] = buses.fx[0][i] + buses.fxC[0][i]; fxR[i] = buses.fx[1][i] + buses.fxC[1][i]; }
    fx.process (fxL, fxR, n, frame.data(), ctx.bpm);

    const double vol = dbToGain (frame[size_t (MasterVol)]) * (p[MasterVol] <= -59.9 ? 0.0 : 1.0) * 2.4, vc = timeCoef (0.01, sr), ea = timeCoef (p[EfAtk] * 0.001, sr), er = timeCoef (p[EfRel] * 0.001, sr);
    double pk[2] { 0, 0 };
    for (int i = 0; i < n; ++i)
    {
        volSm += (vol - volSm) * vc; double s[2] { outL[i] + fxL[i], outR[i] + fxR[i] }; const double lv = std::max (std::abs (s[0]), std::abs (s[1])); follower += (lv - follower) * (lv > follower ? ea : er);
        for (int c = 0; c < 2; ++c)
        {
            double y = outDc[c].tick (sanitize (s[c])) * volSm;
            // Transparent below -1.9 dBFS, then a smooth knee that can never exceed full scale.
            const double m = std::abs (y); if (m > 0.8) y = std::copysign (0.8 + 0.2 * softClip ((m - 0.8) / 0.2), y);
            pk[c] = std::max (pk[c], std::abs (y)); io.main[c][pos + i] = y;
        }
    }
    follower = sanitize (follower);
    for (int e = 0; e < 4; ++e)
    {
        double ep = 0; for (int i = 0; i < n; ++i) ep = std::max (ep, std::abs (buses.engine[e][0][i]) + std::abs (buses.engine[e][1][i]));
        auto& t = tele.enginePeak[e]; t.store (float (std::max (ep * 0.5, double (t.load (std::memory_order_relaxed)) * std::exp (-dt * 6.0))), std::memory_order_relaxed);
        if (io.engine[e][0] == nullptr || io.engine[e][1] == nullptr) continue;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i)
        { double y = buses.engine[e][c][i]; if (lat > 0 && e != 2) { alignEng[e][c].push (y); y = alignEng[e][c].at (lat); } io.engine[e][c][pos + i] = sanitize (y) * volSm; }
    }
    const double fall = std::exp (-dt * 8.0);
    tele.peakL.store (float (std::max (pk[0], double (tele.peakL.load (std::memory_order_relaxed)) * fall)), std::memory_order_relaxed);
    tele.peakR.store (float (std::max (pk[1], double (tele.peakR.load (std::memory_order_relaxed)) * fall)), std::memory_order_relaxed);
}
}
