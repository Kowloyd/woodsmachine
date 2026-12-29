#include "wwx/PhysicalEngine.h"
namespace wwx
{
void PhysicalEngine::prepare (double sampleRate, int oversample)
{
    baseSr = sampleRate;
    const int n = static_cast<int> (baseSr * 2.0 / 9.0); // lowest supported loop, about 9 Hz, at the highest internal rate
    boreA.allocate (n); boreB.allocate (n); boreM.allocate (n); jet.allocate (n);
    spec = &instrument (1);
    setOversample (oversample);
}

void PhysicalEngine::setOversample (int oversample) noexcept
{
    os = std::clamp (oversample, 1, 2); sr = baseSr * os;
    outDc.setCutoff (12.0, sr);
    reset (1);
}

void PhysicalEngine::reset (std::uint32_t seed) noexcept
{
    rng.seed (seed);
    boreA.clear(); boreM.clear(); mpLp.reset(); mpLast = 0; boreB.clear(); jet.clear();
    loss.reset(); reed.reset(); dec.reset(); radLp.reset(); noiseLp.reset(); outDc.reset(); trackBp.reset(); clickF.reset(); holeF.reset(); chiff.reset();
    for (auto& b : bodyF) b.reset(); for (auto& b : nat) b.reset();
    drift = drift2 = driftT = driftT2 = driftCnt = slur = scoop = vibNow = lastY = 0; for (auto& r : noteRnd) r = 0;
    env = age = vibPh = artPh = growlPh = click = accent = glissPos = lastA = lastOut = corr = trPrev = trCount = trSum = pmLast = ventG = 0; trN = 0;
    gate = false; first = true; overblown = false; lastReg = 1; dyn = 1; tremPh = 0; tremUpper = false;
}

void PhysicalEngine::noteOn (double v, bool legato) noexcept
{
    velocity = v; gate = true; legatoNote = legato;
    click = 1.0; // key pad impact, scaled by the Key Clicks control
    trN = 0; trCount = trSum = 0;
    for (auto& r : noteRnd) r = rng.bi(); // no two attacks or fingerings are identical
    scoop = legato ? 0.0 : 1.0; slur = legato ? 1.0 : 0.0;
    if (! legato) { age = 0; env = 0; accent = 1.0; glissPos = 1.0; artPh = 0; vibPh = 0; tremPh = 0; tremUpper = false; }
    else if (c.art == Articulation::Glissando) glissPos = 1.0;
}

void PhysicalEngine::setControls (const PhysicalControls& nc, double noteHz) noexcept
{
    const bool newInstrument = first || nc.instrument != c.instrument;
    c = nc;
    // One control from faithful to unstable: it loosens the player's correction, lets the bore, reed and breath wander,
    // fades the natural-tone stage and finally splits the air column.
    const double wild = c.wild, feel = c.human * (1.0 + 5.0 * wild);
    if (wild > 0)
    {
        c.intonation *= 1.0 - wild; c.natural *= 1.0 - 0.7 * wild; c.noise = std::min (1.0, c.noise * (1.0 + 2.0 * wild));
        c.taper = clamp (c.taper + 0.7 * wild * drift2, -1.0, 1.0); c.reedStiff = clamp (c.reedStiff + 0.6 * wild * drift, 0.0, 1.0);
        c.jetPos = clamp (c.jetPos + 0.7 * wild * drift2, -1.0, 1.0); c.jetVel = clamp (c.jetVel * std::exp2 (0.5 * wild * drift), 0.5, 2.0); c.reedPress = clamp (c.reedPress + 0.5 * wild * drift2, 0.0, 1.0);
        noteHz *= semis (0.5 * wild * wild * drift);
    }
    c.breath *= 1.0 + 0.045 * feel * drift; c.attack *= 1.0 + 0.35 * c.human * noteRnd[0];
    // Intonation drifts by a few cents, notes are approached slightly from below, and vibrato moves pitch as well as pressure.
    const double vibPitch = spec == nullptr ? 0.0 : (spec->excitation == Excitation::AirJet ? 0.35 : (spec->bore == Bore::Cone ? 0.55 : 0.25));
    noteHz *= semis (0.045 * feel * drift2 - 0.16 * c.human * (0.7 + 0.5 * noteRnd[1]) * scoop + vibPitch * vibNow);
    spec = &instrument (c.instrument);
    const double dt = sr;

    // Articulation -> breath timing
    double atk = c.attack * spec->attack * 0.001, rel = c.release * 0.001;
    const double amt = c.artAmt;
    switch (c.art)
    {
        case Articulation::Soft: atk = atk * (2.0 + 8.0 * amt) + 0.04 * amt; break;
        case Articulation::BreathAttack: atk = atk * (1.5 + 5.0 * amt) + 0.05 * amt; break;
        case Articulation::Tongued: case Articulation::Staccato: case Articulation::Marcato: case Articulation::DoubleTongue: case Articulation::Fortepiano: case Articulation::Sforzando: atk *= 0.35; break;
        default: break;
    }
    atkC = timeCoef (atk, dt); relC = timeCoef (rel, dt);

    kick = c.art == Articulation::Soft || c.art == Articulation::BreathAttack ? 0.12 : 0.9;
    if (spec->excitation == Excitation::AirJet) kick *= 2.2;

    // Gliss
    if (c.art != Articulation::Glissando) glissPos = 0;

    // Fingered tremolo: the same breath, alternating between the written note and the interval above or below it.
    const bool upper = c.art == Articulation::Tremolo && tremPh >= 0.5;
    if (upper != tremUpper) { tremUpper = upper; trN = 0; trCount = trPrev = 0; click = 0.6; } // the pitch follower must not average two notes
    if (upper) noteHz *= semis (c.tremInterval);

    target = clamp (noteHz, 12.0, sr * 0.2);
    // Physical length and diameter change the sounding pitch; the end correction (0.61 a) is relative to the nominal bore.
    const double len = 343.0 / (2.0 * target);
    const double a0 = spec->boreRadius, a = a0 * c.boreDia;
    target /= c.boreLen * (len + 0.61 * (a - a0)) / len;
    target = clamp (target, 12.0, sr * 0.2);

    // Bore losses. A wider bore loses less at the walls but radiates earlier.
    const double size = std::sqrt (c.boreDia);
    const double nominalHz = target;
    double lossHz = spec->holeCutoff * (spec->excitation == Excitation::AirJet ? 0.5 : 2.6) * std::pow (2.0, (0.3 - c.damp) * 3.0) / size;
    lossHz = clamp (std::max (lossHz, nominalHz * (spec->excitation == Excitation::AirJet ? 1.2 : 2.2)), 300.0, sr * 0.45);
    double g = spec->bore == Bore::Open ? 0.88 + 0.1 * c.reson : 0.90 + 0.085 * c.reson;
    g *= 1.0 - 0.10 * c.damp * c.damp;
    // Compensate the low-pass gain at the fundamental so high notes still speak.
    OnePole probe; probe.setCutoff (lossHz, sr);
    g = std::min (g / std::max (0.5, probe.gain (kTwoPi * target / sr)), 0.999 / 1.0);
    loss.set (lossHz, g, sr);
    radLp.setCutoff (clamp (std::max (900.0 + 9000.0 * c.rad * c.rad * (0.5 + 0.5 * pmLast) * std::min (1.2, 0.25 + 0.75 * dyn), target * 1.5), 100.0, sr * 0.45), sr);

    // Reed. Stiffer reeds need more pressure; reed pressure (lip force) narrows the rest opening.
    const double lip = 0.5 * (c.emb - 0.5) + 0.5 * (c.reedPress - 0.5);
    reed.set (std::max (spec->reedHz * std::pow (2.0, (c.reedStiff - 0.5) * 1.6 + lip), target * 2.2), std::max (0.6, spec->reedQ * (1.0 - 0.6 * c.emb) * 0.6), sr);
    reflOff = clamp (spec->reedOffset + 0.18 * (0.5 - c.reedOpen) + 0.10 * lip, 0.35, 0.92);
    reflSlope = spec->reedSlope * std::pow (2.0, (0.5 - c.reedStiff) * 1.4 - lip);
    shape = spec->excitation == Excitation::DoubleReed ? 0.35 : 0.0;

    // Pressure that just closes the reed, i.e. where the reflection table reaches 1.
    const double q = (1.0 - reflOff) / std::max (0.05, std::abs (reflSlope));
    pClose = clamp (shape > 0 ? (std::sqrt (1.0 + 4.0 * shape * q) - 1.0) / (2.0 * shape) : q, 0.1, 3.0);

    // Air jet
    jetGain = 3.4 * std::pow (2.0, (c.emb - 0.5) * 1.2);
    jetOff = 0.5 + 0.55 * c.jetPos + 0.15 * (c.emb - 0.5);

    mpLp.setCutoff (clamp (std::max (spec->holeCutoff * 2.0, target * 3.0), 300.0, sr * 0.45), sr);
    noiseAmt = c.noise * spec->noise;
    clickF.set (900.0 / size, 3.0, sr); holeF.set (spec->holeCutoff, 0.8, sr); chiff.set (clamp (target * 3.0, 800.0, 7000.0), 1.2, sr);
    noiseLp.setCutoff (clamp (spec->holeCutoff * 2.5, 500.0, sr * 0.4), sr);
    for (size_t i = 0; i < 3; ++i) bodyF[i].set (spec->body[i].hz / size, spec->body[i].q * 2.0, sr);
    bodyMix = c.body * 2.0;
    // Each fingering colours the body a little differently.
    const auto& tone = naturalTone (c.instrument); natMix = c.natural; drive = tone.drive;
    const double place = clamp ((69.0 + 12.0 * std::log2 (target / 440.0) - spec->lowNote) / (spec->highNote - spec->lowNote), 0.0, 1.0) * 5.999; const int seg = int (place);
    outG = spec->outGain * lerp (1.0, lerp (tone.level[seg], tone.level[seg + 1], place - seg), natMix);
    for (size_t i = 0; i < 7; ++i) { nat[i].set (tone.hz[i] * (1.0 + 0.05 * c.human * noteRnd[i & 3]), 1.0, sr); natG[i] = tone.hz[i] < sr * 0.45 ? dbToGain (tone.db[i] * natMix + (natMix > 0 ? 1.2 * c.human * noteRnd[(i + 1) & 3] : 0.0)) - 1.0 : 0.0; }

    // Tone-hole junction: partially open holes and cross-fingerings.
    ventTarget = c.toneHole * 0.14; ventPos = 0.62;
    // Multiphonic fingering: a second, inharmonically related air column driven by the same breath.
    mpAmt = c.art == Articulation::Multiphonics ? 0.35 + 0.65 * amt : 0.0;
    if (wild > 0.4) mpAmt = std::max (mpAmt, 0.85 * smooth ((wild - 0.4) / 0.6));
    mpRatio = 1.33 + 1.55 * c.mpVent;

    // Registers. A register vent divides the column into equal vibrating parts: odd divisions for a closed cylinder.
    int reg = c.reg;
    if (c.art == Articulation::HarmonicRegister) reg = std::max (reg, 1 + static_cast<int> (amt * 1.99));
    if (c.art == Articulation::Overblow)
    {
        // Overblowing: once breath support passes a threshold the column flips to the next register, with hysteresis.
        const double push = (c.breath * (0.55 + 0.45 * velocity)) * (0.5 + 1.2 * amt) * env;
        overblown = push > (overblown ? 0.40 : 0.52);
        if (overblown) reg = std::max (reg, 1);
    }
    else overblown = false;
    const double regMul = reg > 0 ? (spec->bore == Bore::ClosedCylinder ? 2.0 * reg + 1.0 : reg + 1.0) : 1.0;
    if (regMul != lastReg) { corr = 0; trN = 0; lastReg = regMul; }
    target = clamp (target * regMul, 12.0, sr * 0.12);

    updateTuning();
    if (newInstrument) { sLenA = lenA; sLenB = lenB; sJet = jetLen; first = false; }
    // Legato tone-hole changes take a few ms; the Legato articulation slurs more slowly.
    glideC = timeCoef (c.art == Articulation::Legato && legatoNote ? 0.006 + 0.03 * amt : 0.0025, sr);
}

void PhysicalEngine::updateTuning() noexcept
{
    double f = target * semis (corr * c.intonation + glissOffset());
    f = clamp (f, 12.0, sr * 0.22);
    hz = f;
    const double w = kTwoPi * f / sr, T = sr / f, d = loss.delayAt (w);
    if (spec->excitation == Excitation::AirJet)
    {
        lenA = std::max (2.0, T - d - 1.0);
        // Jet travel of half a period sounds the fundamental; faster jets favour the octave. Overblowing shortens it.
        jetLen = std::max (1.0, 0.49 * T / c.jetVel);
    }
    else if (spec->bore == Bore::ClosedCylinder)
    {
        lenA = std::max (2.0, 0.5 * T - d - 1.0);
    }
    else
    {
        const double ratio = clamp (spec->taper * std::pow (2.0, -c.taper * 0.8), 0.18, 0.49);
        const double total = std::max (4.0, T - d - 2.4 * os); // both delay lines plus reed inertia
        lenB = std::max (1.0, total * ratio); lenA = std::max (2.0, total - lenB);
    }
}

double PhysicalEngine::glissOffset() const noexcept
{
    const double time = c.glissTime * 0.001;
    if (c.art == Articulation::GlissOut) return c.glissRange * smooth (clamp ((age - c.glissDelay) / time, 0.0, 1.0));
    if (c.art == Articulation::ChromaticRun) { const double x = c.glissRange * clamp (1.0 - age / time, 0.0, 1.0); return x > 0 ? std::ceil (x) : std::floor (x); } // finger glissando: every semitone speaks
    return glissPos * c.glissRange;
}

double PhysicalEngine::shapeTone (double y) noexcept
{
    // Level-dependent asymmetry: soft notes stay round, loud ones brighten, as with a real reed closing on the lay.
    const double k = drive * (0.35 + pmLast) * (drive < 0 ? 0.75 + 0.25 * std::min (1.2, dyn) : std::min (1.2, 0.35 + 0.65 * dyn));
    if (std::abs (k) < 0.01) return y;
    double z = 3.0 * y, x;
    if (k < 0) { double r = y * 1.2; r *= r; r *= r; r *= r; z /= std::sqrt (std::sqrt (std::sqrt (1.0 + r))); x = std::exp (k * z) - 1.0; }
    else x = std::exp (4.5 * softClip (k * z / 4.5)) - 1.0;
    return lerp (y, x / (3.0 * k * (1.0 + 0.35 * k * k)), natMix);
}

double PhysicalEngine::dynamicLevel() const noexcept
{
    const double x = age / std::max (0.05, c.dynTime), soft = c.dynLow;
    if (c.art == Articulation::Crescendo) return lerp (soft, 1.0 + 0.3 * c.artAmt, smooth (clamp (x, 0.0, 1.0)));
    if (c.art == Articulation::Decrescendo) return lerp (1.0 + 0.3 * c.artAmt, soft, smooth (clamp (x, 0.0, 1.0)));
    if (c.art == Articulation::Swell) return lerp (soft, 1.0 + 0.3 * c.artAmt, smooth (clamp (x < 0.5 ? 2.0 * x : 2.0 - 2.0 * x, 0.0, 1.0)));
    // Low columns need several periods to speak, so the accent lasts longer on low notes.
    const double speak = spec->attack / std::max (30.0, target);
    if (c.art == Articulation::Fortepiano)
    {
        // Full attack held until the note has spoken, then a fall to piano that is 95 % complete after the drop time, then an optional swell.
        const double t = age - 0.03 - 6.0 * speak, drop = c.fpTime * 0.001; if (t <= 0) return 1.0 + 0.35 * c.artAmt;
        const double fall = std::exp (-3.0 * t / drop), up = smooth (clamp ((t - drop) / c.fpSwell, 0.0, 1.0)) * c.fpCresc;
        return lerp (c.fpLevel, 1.0, up) * (1.0 - fall) + (1.0 + 0.35 * c.artAmt) * fall;
    }
    if (c.art == Articulation::Sforzando) return 0.68 + (0.32 + 0.6 * c.artAmt) * std::exp (-std::max (0.0, age - 0.02 - 5.0 * speak) / (0.045 + 2.0 * speak));
    return 1.0;
}

double PhysicalEngine::pressure() noexcept
{
    const double dt = 1.0 / sr;
    age += dt;
    const double amt = c.artAmt;
    double tgt = gate ? 1.0 : 0.0;
    if (c.art == Articulation::Staccato && age > 0.17 - 0.13 * amt) tgt = 0.0;
    double speed = tgt > env ? atkC : relC;
    if (c.art == Articulation::Staccato && tgt == 0.0) speed = std::max (speed, timeCoef (0.018, sr));
    env += (tgt - env) * speed;

    double p = env;
    accent *= 1.0 - 1.0 / (sr * (c.art == Articulation::Marcato ? 0.12 : 0.035));
    if (c.art == Articulation::Marcato) p *= 1.0 + 0.45 * amt * accent - 0.18 * amt;
    if (c.art == Articulation::Tongued || c.art == Articulation::DoubleTongue || c.art == Articulation::Staccato) p *= 1.0 + 0.5 * amt * accent;

    if (c.art == Articulation::Fortepiano || c.art == Articulation::Sforzando || c.art == Articulation::Crescendo || c.art == Articulation::Decrescendo || c.art == Articulation::Swell)
    {
        if (age <= dt * 1.5) dyn = dynamicLevel();
        dyn += (dynamicLevel() - dyn) * std::min (1.0, 400.0 * dt);
        p *= 0.84 + 0.16 * std::min (dyn, 1.3); // stays above the speaking threshold; loudness and brightness follow in render()
    }
    else dyn = 1.0;
    if (c.art == Articulation::Tremolo) { tremPh += c.tremRate * dt; tremPh -= std::floor (tremPh); }
    artPh += c.flutRate * (c.art == Articulation::DoubleTongue ? 0.45 : 1.0) * dt; if (artPh >= 1.0) { artPh -= 1.0; if (c.art == Articulation::DoubleTongue) accent = 1.0; }
    if (c.art == Articulation::Flutter) p *= 1.0 - (0.25 + 0.55 * amt) * (0.5 + 0.5 * softClip (2.5 * fastSin (artPh)));
    if (c.art == Articulation::DoubleTongue) p *= clamp (std::min (artPh, 1.0 - artPh) * 14.0, 0.15, 1.0);
    if (c.art == Articulation::Growl) { growlPh += (58.0 + 45.0 * amt) * dt; growlPh -= std::floor (growlPh); p *= 1.0 + (0.12 + 0.4 * amt) * fastSin (growlPh); }

    vibPh += c.vibRate * dt; vibPh -= std::floor (vibPh);
    const double vd = c.vibDepth * clamp ((age - c.vibDelay) * 2.5, 0.0, 1.0);
    vibNow = vd * fastSin (vibPh); p *= 1.0 + 0.22 * vibNow;
    // Slow random walks: breath support and embouchure are never perfectly still.
    if ((driftCnt -= 1.0) <= 0) { driftT = rng.bi(); driftT2 = rng.bi(); driftCnt = sr * (0.12 + 0.35 * rng.uni()); }
    drift += (driftT - drift) * 5.0 * dt; drift2 += (driftT2 - drift2) * 4.0 * dt; scoop -= scoop * 22.0 * dt;
    if (slur > 1.0e-3) { slur -= slur * 45.0 * dt; p *= 1.0 - 0.2 * c.human * slur; } // finger change: the column is briefly disturbed
    return p;
}

double PhysicalEngine::tick (double breathMod, double ext) noexcept
{
    sLenA += (lenA - sLenA) * glideC; sLenB += (lenB - sLenB) * glideC; sJet += (jetLen - sJet) * glideC;
    ventG += (ventTarget - ventG) * 0.002;

    double p0 = pressure();
    const double white = rng.bi(), nz = noiseLp.lp (white);
    double burst = accent * (c.art == Articulation::Tongued || c.art == Articulation::Staccato || c.art == Articulation::DoubleTongue || c.art == Articulation::Fortepiano || c.art == Articulation::Sforzando ? 0.35 * c.artAmt : 0.0);
    if (c.art == Articulation::BreathAttack) burst += 0.9 * c.artAmt * std::exp (-age * 9.0) * env;
    // Tongue release / initial jet deflection: one weak period at the played pitch starts the air column.
    const double kickPh = age * hz;
    if (kickPh < 1.0 && ! legatoNote && gate) ext += kick * fastSin (kickPh) * (1.0 - kickPh * 0.5);
    burst += 0.12 * c.human * slur;
    // Turbulence follows the pulsating flow instead of lying on top of the tone.
    const double noisy = nz * (noiseAmt * (0.35 + 0.65 * p0) * (1.0 + 0.8 * c.human * clamp (3.0 * lastY, -1.0, 1.0)) + burst);

    const double drive = clamp (c.breath * (0.55 + 0.45 * velocity) + 0.6 * breathMod, 0.0, 1.6);
    pmLast = p0 * drive;
    double y;
    if (mpAmt > 0) { p0 *= 1.0 + 0.45 * mpAmt * mpLast; ext += 0.10 * mpAmt * mpLast; }

    if (spec->excitation == Excitation::AirJet)
    {
        const double b = loss.tick (boreA.cubic (sLenA));
        const double pm = p0 * (0.30 + 0.95 * drive);
        jet.push (0.55 * b + noisy * p0 * 0.9);
        const double eta = jet.cubic (sJet);
        const double k = jetGain * pm, off = jetOff;
        const double flow = softClip (k * eta + off) - softClip (off);
        const double in = 0.62 * b - 0.62 * std::min (1.2, pm) * flow + ext * 0.4;
        boreA.push (sanitize (clamp (in, -4.0, 4.0)));
        lastA = b;
        y = b * 0.52 + (in - b * 0.62) * 0.75;
            y += (1.0 + 0.6 * c.jetPos) * y * y; // the switching jet radiates asymmetrically: even harmonics
            y += noisy * p0 * 0.10;
    }
    else
    {
        // Blowing pressure in units of the reed closing pressure.
        const double pm = p0 * pClose * (0.62 + 0.42 * std::min (drive, 0.85) + 0.15 * std::max (0.0, drive - 0.85)) * (1.0 + 0.3 * noisy);
        if (spec->bore == Bore::ClosedCylinder)
        {
            const double b = -loss.tick (boreA.cubic (sLenA)) + ext * 0.4;
            const double dp = b - pm, dr = lerp (dp, reed.tick (dp), 0.5);
            const double refl = clamp (reflOff + reflSlope * dr, -1.0, 1.0);
            const double in = pm + dp * refl;
            // Taper adds a small non-inverting reflection: even harmonics appear as the cylinder opens into a cone.
            const double even = (0.03 + c.taper * 0.16) * boreA.cubic (std::max (1.0, sLenA * 0.5));
            boreA.push (sanitize (clamp (in + even, -4.0, 4.0)));
            y = (in - pm + b * 0.55) * 0.9;
        }
        else
        {
            // Truncated cone as an equivalent string-like loop blown at the truncation ratio (Scavone's formulation).
            const double t = -loss.tick (boreA.cubic (sLenA)) + ext * 0.3;
            const double mouth = t - boreB.cubic (sLenB);
            double dp = pm - mouth;
            const double dr = lerp (dp, reed.tick (dp), 0.35);
            double x = dr;
            if (shape > 0) x = dr + shape * dr * std::abs (dr); // double reed: Bernoulli loss closes the channel faster
            const double refl = clamp (reflOff + reflSlope * x, -1.0, 1.0);
            boreB.push (t);
            boreA.push (sanitize (clamp (pm - dp * refl - t, -4.0, 4.0)));
            y = mouth * 0.35 + (t - lastA) * 1.2 + t * 0.45; // mouthpiece pressure + radiated (differentiated) wave
            lastA = t;
        }
        y += noisy * p0 * 0.05;
    }

    // Shunt tone hole: p' = p + r (p+ + p-), r = -g / (2 + g), applied to both travelling waves.
    if (ventG > 1.0e-4)
    {
        const int d1 = std::max (1, static_cast<int> (0.5 * sLenA * ventPos)), d2 = std::max (d1 + 1, static_cast<int> (sLenA) - d1);
        const double sgn = spec->excitation == Excitation::AirJet ? 1.0 : -1.0;
        const double r = -ventG / (2.0 + ventG) * 1.2, s = r * (boreA.at (d1) + sgn * boreA.at (d2));
        const double hp = 0.5 * s;
        boreA.addAt (d1, hp); boreA.addAt (d2, sgn * hp);
        y += holeF.band (hp) * 0.5;
    }
    if (mpAmt > 0)
    {
        const double len = std::max (2.0, 0.5 * sr / (hz * mpRatio) - mpLp.phaseDelay (kTwoPi * hz * mpRatio / sr) - 1.0);
        const double b = -0.95 * mpLp.lp (boreM.cubic (len));
        const double pm = p0 * 0.86 * (1.0 + 0.35 * mpAmt * clamp (y, -1.0, 1.0)) * (1.0 + 0.3 * noisy);
        const double dp = b - pm, in = pm + dp * clamp (0.70 - 0.32 * dp, -1.0, 1.0);
        boreM.push (sanitize (clamp (in + (kickPh < 1.0 ? ext * 0.5 : 0.0), -4.0, 4.0)));
        mpLast = mpLast + 0.5 * (b - mpLast);
        y = y * (1.0 - 0.25 * mpAmt) + mpAmt * (0.35 * (in - pm) + 0.5 * y * mpLast);
    }
    return y;
}

/// The model player's ear: measures the period of the bore signal and slowly trims the bore length, within +-1.5 semitones.
void PhysicalEngine::track (double x) noexcept
{
    trackBp.tick (x);
    const double b = trackBp.bp;
    trCount += 1.0;
    if (trPrev <= 0.0 && b > 0.0 && std::abs (b - trPrev) > 1.0e-7)
    {
        const double frac = -trPrev / (b - trPrev), period = trCount - 1.0 + frac;
        trCount = 1.0 - frac;
        const double expect = sr / hz * semis (corr * c.intonation); // period of the true target
        if (period > expect * 0.88 && period < expect * 1.14)
        {
            if (++trN > 2) // let the resonator settle
            {
                const double err = 12.0 * std::log2 (period / expect);
                corr = clamp (corr + err * (trN < 40 ? 0.10 : 0.035), -1.5, 1.5);
            }
        }
    }
    trPrev = b;
}

void PhysicalEngine::render (double* out, int n, const double* breathMod, const double* ext) noexcept
{
    const bool canTrack = c.intonation > 0.0 && ventTarget < 0.01 && mpAmt <= 0.0 && glissPos < 0.02 && c.art != Articulation::Growl;
    if (canTrack) trackBp.set (target, 2.5, sr); 
    const double glissK = std::exp (-double (n) * os / (sr * c.glissTime * 0.001 * 0.35));
    if (glissPos > 0) { glissPos *= glissK; if (glissPos < 0.001) glissPos = 0; }
    updateTuning();
    const double clickG = (c.art == Articulation::KeyClicks ? 0.4 + 1.6 * c.artAmt : 0.0) + c.keyClick;
    const double clickDecay = 1.0 - 1.0 / (sr * 0.004);

    for (int i = 0; i < n; ++i)
    {
        double s[2] { 0, 0 };
        const double bm = breathMod ? breathMod[i] : 0.0, ex = ext ? ext[i] : 0.0;
        for (int j = 0; j < os; ++j)
        {
            double y = tick (bm, ex);
            if (canTrack) track (y);
            if (click > 1.0e-5) { y += clickF.band (click * rng.bi()) * clickG * 9.0 * (0.5 + 0.5 * velocity); click *= clickDecay; }
            lastY = y; y = shapeTone (y);
            double b = 0; for (size_t f = 0; f < 3; ++f) b += spec->body[f].gain * bodyF[f].band (y);
            y = radLp.lp (y + bodyMix * b);
            if (natMix > 0) for (size_t f = 0; f < 7; ++f) y += natG[f] * nat[f].band (y);
            y = outDc.tick (y) * outG * dyn;
            s[j] = 4.0 * softClip (y * 0.25); // inaudible at playing level, bounds extreme settings
        }
        out[i] = os == 2 ? dec.down (s[0], s[1]) : s[0];
    }
}
}
