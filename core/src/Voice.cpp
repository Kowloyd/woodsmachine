#include "wwx/Voice.h"
namespace wwx
{
void TickBuses::clear (int n) noexcept
{
    const size_t b = sizeof (double) * size_t (n);
    for (int c = 0; c < 2; ++c) { std::memset (dry[c], 0, b); std::memset (fx[c], 0, b); std::memset (dryC[c], 0, b); std::memset (fxC[c], 0, b); for (auto& e : engine) std::memset (e[c], 0, b); }
}

void Voice::prepare (double s, int i, const SpectralPlans* plans)
{
    sr = s; index = i;
    phys.prepare (sr, 1); air.prepare (sr); spec.prepare (sr, plans); expr.prepare (sr);
    envDelay.allocate (SpectralPlans::kMaxSize + kMaxTick + 8);
    for (auto* d : { &prevA, &prevD, &fbLine }) d->allocate (kMaxTick * 2 + 8);
    fbDc.setCutoff (25, sr); declickC = std::exp (-1.0 / (0.0015 * sr));
    kill();
}

void Voice::kill() noexcept
{ state = State::Free; keyDown = sustained = false; for (auto& e : envs) e.reset(); follower = 0; declick[0] = declick[1] = lastOut[0] = lastOut[1] = 0; }

void Voice::start (const NoteStart& n, const TickContext& ctx) noexcept
{
    if (active()) for (int c = 0; c < 2; ++c) declick[c] += lastOut[c]; // the stolen voice's last value decays under the new attack
    ns = n; state = State::Playing; keyDown = true; sustained = false; polyPressure = 0;
    phys.setOversample (ctx.params[OsPhys] > 0.5 ? 2 : 1);
    phys.reset (n.seed); air.reset (n.seed); spec.reset (index, n.seed); expr.reset (n.seed);
    envDelay.clear(); prevA.clear(); prevD.clear(); fbLine.clear(); fbLp.reset(); fbDc.reset(); for (auto& a : vf) for (auto& f : a) f.reset();
    matrix.reset(); for (auto& e : envs) { e.reset(); e.trigger (false); }
    lfoPh.fill (0); for (size_t i = 0; i < 4; ++i) rndPh[i] = 0; shCnt.fill (0); shV.fill (0);
    age = tail = 0; ampA = ampB = 0; follower = 0.05; gainsFresh = true; physOn = airOn = specOn = exprOn = false;
    glide = n.glideFrom >= 0 ? n.glideFrom - n.note : 0.0;
    phys.noteOn (n.velocity, false); air.noteOn (n.velocity, false);
}

void Voice::changeNote (const NoteStart& n, bool retrigger) noexcept
{
    const double from = ns.note + glide; ns = n; state = State::Playing; keyDown = true; sustained = false;
    glide = n.glideFrom >= 0 ? from - n.note : 0.0;
    if (retrigger) { for (auto& e : envs) e.trigger (true); age = 0; }
    phys.noteOn (n.velocity, true); air.noteOn (n.velocity, ! retrigger);
}

void Voice::release() noexcept
{
    if (state != State::Playing) return;
    state = State::Released; keyDown = sustained = false; for (auto& e : envs) e.release(); phys.noteOff(); air.noteOff();
}

void Voice::updateModulation (const TickContext& x, const ChannelState& ch, double dt) noexcept
{
    const double* p = x.params; age += dt;
    src = x.global;
    const double rel = ns.velocity; src[srcVelocity] = rel; src[srcKey] = clamp ((ns.note - 60) / 48.0, -1.0, 1.0);
    src[srcAftertouch] = std::max (x.master.pressure, polyPressure);
    src[srcMpePress] = x.mpe ? std::max (ch.pressure, polyPressure) : src[srcAftertouch]; src[srcMpeSlide] = ch.slide; src[srcMpePitch] = clamp (ch.bend, -1.0, 1.0);
    const auto vseed = ns.seed;
    for (int i = 0; i < kNumLfo; ++i)
    {
        const double* l = p + lfo (i, lWave); const size_t k = size_t (i);
        // LFO rate/phase/depth modulation uses last tick's frame, which avoids a circular dependency.
        const double* fr = age <= dt ? l : frame.data() + lfo (i, lWave);
        const double rate = l[lSync] > 0.5 ? x.bpm / 60.0 / divisionBeats (int (l[lDiv])) : fr[lRate];
        if (l[lRetrig] > 0.5) lfoPh[k] += age <= dt ? 0.0 : rate * dt;
        const double base = l[lRetrig] > 0.5 ? lfoPh[k] : x.lfoPhase[k];
        const double start = l[lDelay], fade = age < start ? 0.0 : (l[lFade] > 0.001 ? clamp ((age - start) / l[lFade], 0.0, 1.0) : 1.0), amp = fr[lDepth] * fade;
        const std::uint32_t sd = l[lRetrig] > 0.5 ? vseed + std::uint32_t (i) * 101u : std::uint32_t (i) * 101u + 9u;
        src[size_t (srcLfo1 + i)] = amp * lfoWave (int (l[lWave]), base + fr[lPhase], fr[lPulse], (*x.curves)[k], sd);
        src[size_t (srcLfo1R + i)] = amp * lfoWave (int (l[lWave]), base + fr[lPhase] + l[lStereo], fr[lPulse], (*x.curves)[k], sd);
    }
    for (int i = 0; i < kNumEnv; ++i)
    {
        const double* e = p + env (i, eA); const double* fr = age <= dt ? e : frame.data() + env (i, eA);
        Envelope::Settings s { fr[eA] * .001, fr[eH] * .001, fr[eD] * .001, fr[eS], fr[eR] * .001, e[eAC], e[eDC], e[eRC], e[eLoop] > 0.5 };
        if (e[eSync] > 0.5) { s.a = snapToDivision (s.a, x.bpm); s.h = snapToDivision (s.h, x.bpm); s.d = snapToDivision (s.d, x.bpm); s.r = snapToDivision (s.r, x.bpm); }
        const double v = envs[size_t (i)].advance (dt, s) * (1.0 - e[eVel] * (1.0 - rel));
        src[size_t (srcEnv1 + i)] = v;
    }
    const double rr[2] { p[Rnd1Rate], p[Rnd2Rate] }, rs[2] { p[Rnd1Smooth], p[Rnd2Smooth] };
    for (int i = 0; i < 2; ++i)
    {
        double& ph = rndPh[size_t (i)]; ph += rr[i] * dt; const auto k = std::int64_t (ph); const double f = ph - double (k), a = hashNoise (k, vseed + 501u + std::uint32_t (i)), b = hashNoise (k + 1, vseed + 501u + std::uint32_t (i));
        const double edge = std::max (0.02, rs[i]); src[size_t (srcRnd1 + i)] = lerp (a, b, smooth (clamp ((f - (1.0 - edge)) / edge, 0.0, 1.0)));
    }
    const double sr2[2] { p[Sh1Rate], p[Sh2Rate] }; const int ss[2] { int (p[Sh1Src]), int (p[Sh2Src]) };
    for (int i = 0; i < 2; ++i)
    {
        const size_t k = size_t (i); if ((shCnt[k] -= dt * sr2[i]) <= 0) { shCnt[k] += 1.0; shCnt[k] = std::max (shCnt[k], 0.0); shV[2 + k] += 1.0; shV[k] = ss[i] == 0 ? hashNoise (std::int64_t (shV[2 + k]), vseed + 777u + std::uint32_t (i)) : (ss[i] == 3 ? 2.0 * src[srcFollower] - 1.0 : src[size_t (srcLfo1 + ss[i] - 1)]); }
        src[size_t (srcSh1 + i)] = shV[k];
    }
    std::memcpy (frame.data(), p, sizeof (double) * size_t (kMat0));
    if (x.lock != nullptr)
    {
        static const auto& table = ParamTable::get(); const auto& d = table.destinations();
        if (x.lock->lockDest < int (d.size())) { const int t = d[size_t (x.lock->lockDest)]; if (table[t].scope == ModScope::Voice) frame[size_t (t)] = table[t].fromNorm (x.lock->lockValue); }
    }
    matrix.apply (p, src, frame.data(), ModScope::Voice, dt);
}

void Voice::updateEngines (const TickContext& x) noexcept
{
    const double* f = frame.data();
    {
        PhysicalControls c; c.instrument = int (f[PInst]); c.boreLen = f[PBoreLen]; c.boreDia = f[PBoreDia]; c.taper = f[PTaper]; c.reedStiff = f[PReedStiff]; c.reedOpen = f[PReedOpen]; c.reedPress = f[PReedPress];
        c.emb = f[PEmb]; c.jetPos = f[PJetPos]; c.jetVel = f[PJetVel]; c.breath = f[PBreath]; c.toneHole = f[PToneHole]; c.reson = f[PReson]; c.damp = f[PDamp]; c.rad = f[PRad]; c.body = f[PBody]; c.noise = f[PNoise];
        c.intonation = f[PInton]; c.vibRate = f[PVibRate]; c.vibDepth = f[PVibDepth]; c.vibDelay = f[PVibDelay]; c.art = Articulation (x.articulation); c.artAmt = f[PArtAmt]; c.glissRange = f[PGlissRange]; c.glissTime = f[PGlissTime];
        c.flutRate = f[PFlutRate]; c.keyClick = f[PKeyClick]; c.attack = f[PAttack]; c.release = f[PRelease]; c.reg = int (f[PRegister]); c.mpVent = f[PMpVent];
        c.glissDelay = f[PGlissDelay]; c.dynLow = f[PDynLow]; c.dynTime = f[PDynTime]; c.natural = f[PNatural]; c.human = f[PHuman]; c.wild = f[PWild];
        c.fpLevel = f[PFpLevel]; c.fpTime = f[PFpTime]; c.fpCresc = f[PFpCresc]; c.fpSwell = f[PFpSwell]; c.tremInterval = int (f[PTremInt]);
        c.tremRate = f[PTremSync] > 0.5 ? x.bpm / 60.0 / (2.0 * divisionBeats (int (f[PTremDiv]))) : f[PTremRate]; // two notes per alternation
        if (physOn) phys.setControls (c, noteHz);
    }
    if (airOn)
    {
        AirControls c; c.mode = int (f[AMode]); c.press = f[APress]; c.dens = f[ADens]; c.turb = f[ATurb]; c.inten = f[AInten]; c.color = f[AColor]; c.band = f[ABand]; c.jet = f[AJet]; c.jetAmt = f[AJetAmt]; c.reson = f[AReson];
        c.mod = f[AMod]; c.modRate = f[AModRate]; c.instab = f[AInstab]; c.reed = f[AReed]; c.wind = f[AWind]; c.organic = f[AOrganic]; c.key = f[AKey]; c.width = f[AWidth]; c.atk = f[AAtk]; c.rel = f[ARel];
        air.setControls (c, noteHz);
    }
    if (specOn)
    {
        SpectralControls c; c.fftOrderIndex = int (f[SFft]); c.overlapIndex = f[Quality] < 0.5 ? 0 : (f[Quality] > 1.5 ? 1 : int (f[SOver])); c.freeze = f[SFreeze]; c.pos = f[SPos]; c.stretch = f[SStretch]; c.pitch = f[SPitch]; c.formant = f[SFormant];
        c.harm = f[SHarm]; c.inharm = f[SInharm]; c.blur = f[SBlur]; c.smear = f[SSmear]; c.partials = f[SPartials]; c.gate = f[SGate]; c.feedback = f[SFb]; c.warp = f[SWarp]; c.morph = f[SMorph]; c.morphA = int (f[SMorphA]); c.morphB = int (f[SMorphB]);
        spec.setControls (c, noteHz);
    }
    if (exprOn)
    {
        ExperimentalControls c;
        for (int i = 0; i < kNumOsc; ++i) { const double* o = f + osc (i, oOn); c.gen[size_t (i)] = { o[oOn] > 0.5, o[oLevel], semis (o[oPitch]), o[oShape], o[oColor], o[oMod], o[oPan] }; }
        c.reson = f[EReson]; c.feedback = f[EFb]; c.grainDensity = f[EGrDens]; c.grainSize = f[EGrSize]; c.mpLevel = f[MLevel]; c.mpSpread = f[MSpread]; c.mpReson = f[MReson]; c.mpOffset = f[MOffset]; c.mpRate = f[MModRate]; c.mpDepth = f[MModDepth]; c.mpCount = int (f[MCount]);
        for (int i = 0; i < kNumMp; ++i) { c.partialLevel[size_t (i)] = f[mp (i, mpLevel)]; c.partialCents[size_t (i)] = f[mp (i, mpOffset)]; }
        expr.setControls (c, noteHz);
    }
}

void Voice::applyFilter (double* x, int ch, int n) noexcept
{
    auto& f = vf[size_t (ch)];
    for (int i = 0; i < n; ++i)
    {
        f[0].tick (x[i]);
        switch (vfType) { case 1: x[i] = f[0].lp; break; case 2: f[1].tick (f[0].lp); x[i] = f[1].lp; break; case 3: x[i] = f[0].hp; break; case 4: x[i] = f[0].bp * f[0].k; break; default: x[i] = f[0].lp + f[0].hp; break; }
    }
}

void Voice::render (const TickContext& x, const ChannelState& ch, TickBuses& out, int n) noexcept
{
    const double dt = n / sr;
    updateModulation (x, ch, dt);
    const double* f = frame.data();

    // Pitch: tuning table + glide + bends + modulation
    const double gt = std::max (0.001, f[GlideTime] * 0.001 * 0.2); glide *= std::exp (-dt / gt); if (std::abs (glide) < 0.002) glide = 0;
    double bendSt = x.master.bend * f[PbRange]; if (x.mpe && ns.channel > 0) bendSt += ch.bend * f[MpeRange];
    const double pitch = f[VoicePitch] + f[Tune] * 0.01 + ns.detune * f[UniDetune] * 0.01 + bendSt + glide;
    noteHz = clamp (noteFrequency (*x.tuning, ns.note) * semis (pitch), 8.0, sr * 0.45);

    const auto starts = [&] (int param, bool& on) { const bool want = x.params[param] > 0.5, fresh = want && ! on; on = want; return fresh; };
    // Engines switched on mid-note join with a fresh state.
    if (starts (EngAOn, physOn) && age > dt * 1.5) { phys.reset (ns.seed); phys.noteOn (ns.velocity, false); }
    if (starts (EngBOn, airOn) && age > dt * 1.5) { air.reset (ns.seed); air.noteOn (ns.velocity, false); }
    if (starts (EngCOn, specOn)) spec.reset (index, ns.seed);
    if (starts (EngDOn, exprOn) && age > dt * 1.5) expr.reset (ns.seed);
    updateEngines (x);

    const int routing = int (f[Routing]); const bool serial = routing == 1, split = routing == 2, hybrid = routing >= 3, feedback = routing == 4;
    double a[kMaxTick] {}, bL[kMaxTick] {}, bR[kMaxTick] {}, bM[kMaxTick] {}, dL[kMaxTick] {}, dR[kMaxTick] {}, dM[kMaxTick] {}, cIn[kMaxTick] {}, cOut[kMaxTick] {}, t1[kMaxTick], t2[kMaxTick], fbS[kMaxTick] {};
    const int loop = kMaxTick; // inter-engine feedback runs one maximum tick behind
    if (feedback) for (int i = 0; i < n; ++i) fbS[i] = fbLine.at (loop - 1 - i);

    if (airOn)
    {
        const double am = f[XAB]; if (am > 0) for (int i = 0; i < n; ++i) t1[i] = prevA.at (loop - 1 - i) * am * 3.0;
        air.render (bL, bR, bM, n, am > 0 ? t1 : nullptr);
    }
    if (physOn)
    {
        const double ba = airOn ? f[XBA] : 0.0, da = exprOn ? f[XDA] : 0.0; const bool bm = ba > 0 || da > 0;
        if (bm) for (int i = 0; i < n; ++i) t1[i] = ba * 2.5 * bM[i] + da * 2.0 * prevD.at (loop - 1 - i);
        const bool ext = (airOn && (serial || hybrid)) || feedback; const double eg = serial ? 0.9 : 0.35;
        if (ext) for (int i = 0; i < n; ++i) t2[i] = (airOn ? eg * bM[i] : 0.0) + 0.6 * fbS[i];
        phys.render (a, n, bm ? t1 : nullptr, ext ? t2 : nullptr);
    }
    if (exprOn)
    {
        const double fm = physOn ? f[XAD] : 0.0; if (fm > 0) for (int i = 0; i < n; ++i) t1[i] = fm * 3.0 * a[i];
        const bool ext = serial || hybrid || (split && airOn);
        if (ext) for (int i = 0; i < n; ++i) t2[i] = (split ? 2.0 * bM[i] : (serial ? 2.0 : 0.8) * (physOn ? a[i] : bM[i])) + 0.8 * fbS[i];
        expr.render (dL, dR, dM, n, fm > 0 ? t1 : nullptr, ext ? t2 : nullptr);
    }
    if (specOn)
    {
        const double ia = f[SInA], ib = f[SInB], id = f[SInD];
        if (serial) { const double* s = exprOn ? dM : (physOn ? a : bM); std::copy (s, s + n, cIn); }
        else if (split) { if (physOn) for (int i = 0; i < n; ++i) cIn[i] = ia * a[i]; }
        else for (int i = 0; i < n; ++i) cIn[i] = ia * a[i] + ib * bM[i] + id * dM[i] + (feedback ? 0.3 * fbS[i] : 0.0);
        spec.render (cIn, cOut, n);
    }
    for (int i = 0; i < n; ++i) { prevA.push (a[i]); prevD.push (dM[i]); }
    if (feedback)
    {
        // Loop: DC block -> tone low-pass -> saturation -> gain below unity.
        fbLp.setCutoff (f[FbTone], sr); const double g = f[EngFb];
        for (int i = 0; i < n; ++i) { const double s = specOn ? cOut[i] : (exprOn ? dM[i] + 0.4 * a[i] : a[i] + bM[i]); fbLine.push (g * softClip (1.6 * fbLp.lp (fbDc.tick (s)))); }
    }

    // Which engines are heard
    bool hear[4] { physOn, airOn, specOn, exprOn };
    if (serial) { const int lastE = specOn ? 2 : (exprOn ? 3 : (physOn ? 0 : 1)); for (int e = 0; e < 4; ++e) hear[e] = hear[e] && e == lastE; }
    if (split) { if (specOn) hear[0] = false; if (exprOn) hear[1] = false; }

    // Amplitude: envelope 1, velocity, voice level; linear inside the tick
    const double velG = 1.0 - f[VelSens] * (1.0 - ns.velocity * ns.velocity); ampA = ampB; ampB = envs[0].value() * (1.0 - x.params[env (0, eVel)] * (1.0 - ns.velocity)) * velG * f[VoiceLevel];
    const bool aligned = specOn && f[SLatComp] > 0.5; const int lat = spec.latency();
    double ampNow[kMaxTick], ampSpec[kMaxTick];
    for (int i = 0; i < n; ++i) { ampNow[i] = lerp (ampA, ampB, double (i + 1) / n); envDelay.push (ampNow[i]); ampSpec[i] = specOn ? envDelay.at (lat) : 0.0; }
    (void) aligned; // the synth delays the fast buses; the spectral envelope is always aligned with its own audio

    const double vpan = f[VoicePan] + ns.uniPan * f[UniSpread] + f[PanSpread] * (index & 1 ? 1.0 : -1.0) * ((index >> 1) + 1) / 8.0, vsend = f[VoiceSend];
    static constexpr int lev[4] { EngALevel, EngBLevel, EngCLevel, EngDLevel };
    double mainS[2][kMaxTick] {}, fxS[2][kMaxTick] {}, specS[kMaxTick] {}; const double fade = gainsFresh ? 1.0 : std::min (1.0, n / (0.006 * sr));
    double specG0[4] {}, specG1[4] {};
    for (int e = 0; e < 4; ++e)
    {
        const double* b = f + lev[e]; const double g = hear[e] ? b[0] * b[0] * 0.8 : 0.0, pan = clamp (b[1] + vpan, -1.0, 1.0), sd = b[2] * vsend;
        const double gl = g * std::cos ((pan + 1) * kPi / 4) * 1.41421356, gr = g * std::sin ((pan + 1) * kPi / 4) * 1.41421356;
        const double tgt[4] { gl * (1 - sd), gr * (1 - sd), gl * sd, gr * sd }; double g0[4], g1[4];
        for (size_t k = 0; k < 4; ++k) { double& c = gains[size_t (e)][k]; if (gainsFresh) c = tgt[k]; g0[k] = c; c += (tgt[k] - c) * fade; g1[k] = c; }
        if (g0[0] + g0[1] + g0[2] + g0[3] + g1[0] + g1[1] + g1[2] + g1[3] < 1.0e-7) continue;
        if (e == 2) { std::copy (g0, g0 + 4, specG0); std::copy (g1, g1 + 4, specG1); for (int i = 0; i < n; ++i) specS[i] = cOut[i] * ampSpec[i]; continue; }
        const double* sl = e == 0 ? a : (e == 1 ? bL : dL); const double* srr = e == 0 ? a : (e == 1 ? bR : dR);
        for (int i = 0; i < n; ++i)
        {
            const double t = double (i + 1) / n, l = sl[i] * ampNow[i], r = srr[i] * ampNow[i];
            const double ml = l * lerp (g0[0], g1[0], t), mr = r * lerp (g0[1], g1[1], t), fl = l * lerp (g0[2], g1[2], t), fr = r * lerp (g0[3], g1[3], t);
            mainS[0][i] += ml; mainS[1][i] += mr; fxS[0][i] += fl; fxS[1][i] += fr; out.engine[e][0][i] += ml + fl; out.engine[e][1][i] += mr + fr;
        }
    }
    gainsFresh = false;

    vfType = int (f[VfType]);
    if (vfType > 0)
    {
        const double cut = clamp (f[VfCut] * std::exp2 (f[VfKey] * (ns.note + pitch - 60.0) / 12.0 + 6.0 * f[VfEnv] * src[srcEnv2]), 20.0, sr * 0.45), q = 0.6 * std::pow (22.0, f[VfRes]);
        for (auto& c : vf) { c[0].set (cut, vfType == 2 ? std::sqrt (q * 0.75) : q, sr); c[1].set (cut, std::sqrt (q * 0.75), sr); }
        applyFilter (mainS[0], 0, n); applyFilter (mainS[1], 1, n); applyFilter (fxS[0], 2, n); applyFilter (fxS[1], 3, n); if (specOn) applyFilter (specS, 4, n);
    }

    double peak = 0;
    for (int i = 0; i < n; ++i)
    {
        const double t = double (i + 1) / n;
        for (int c = 0; c < 2; ++c)
        {
            declick[c] *= declickC;
            out.dry[c][i] += mainS[c][i] + declick[c]; out.fx[c][i] += fxS[c][i];
            const double cd = specS[i] * lerp (specG0[c], specG1[c], t), cf = specS[i] * lerp (specG0[c + 2], specG1[c + 2], t);
            out.dryC[c][i] += cd; out.fxC[c][i] += cf; out.engine[2][c][i] += cd + cf;
            peak = std::max (peak, std::abs (mainS[c][i] + fxS[c][i] + cd + cf));
        }
    }
    for (int c = 0; c < 2; ++c) lastOut[c] = mainS[c][n - 1] + fxS[c][n - 1] + declick[c];
    follower += (peak - follower) * (peak > follower ? 0.5 : 1.0 - std::exp (-dt / 0.08));

    if (! envs[0].active())
    {
        tail += n; if (! specOn || tail > lat + kMaxTick) kill(); // wait until the delayed spectral envelope has closed
    }
    else tail = 0;
}
}
