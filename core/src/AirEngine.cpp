#include "wwx/AirEngine.h"
namespace wwx
{
namespace
{
struct AirMode { double ratio[6], gain[6], q, direct, jet, reed, wind, organic, centre, tiltBias, drone; };
// Resonator ratios are relative to the played note: open pipe, closed pipe and cone series, or wide/inharmonic sets.
constexpr AirMode modes[8] {
    { { 1, 2, 3, 4, 5, 7.02 },        { 1, .8, .5, .35, .25, .15 }, 14, .55, .8,  0,   0,   0,  3200, .1,  0 },   // Flute Air
    { { 1, 3, 5, 7, 9, 11 },          { 1, .7, .5, .35, .2, .12 },  18, .40, .25, .5,  0,   0,  1900, -.1, 0 },   // Clarinet Breath
    { { 1, 2, 3, 4, 6, 8 },           { .6, .8, 1, .9, .5, .3 },    16, .30, .15, .7,  0,   0,  2800, .15, 0 },   // Oboe Breath
    { { 1, 2, 3, 4, 5, 6 },           { .8, 1, .8, .5, .3, .2 },    12, .35, .15, .5,  .1,  0,  800,  -.4, 0 },   // Bassoon Air
    { { .5, 1.02, 1.93, 3.1, 4.4, 6 },{ .5, .6, .5, .4, .3, .2 },   5,  .40, 0,   0,   1.,  0,  900,  -.3, .2 },  // Wind Textures
    { { 1, 1.37, 2.21, 3.44, 5.1, 7.3 }, { .8, .7, .6, .5, .4, .3 },22, .25, 0,   .2,  .15, 1., 2200, 0,   0 },   // Organic Noise
    { { .5, 1, 1.5, 2, 3, 4 },        { 1, 1, .7, .6, .4, .3 },     60, .08, .3,  0,   .15, 0,  1200, -.3, 1. },  // Air Drones
    { { 1, 1.414, 2.09, 2.76, 4.19, 5.83 }, { 1, .8, .9, .6, .6, .5 }, 40, .20, .7, .8, .5, .5, 2500, .1, .4 },   // Experimental Wind
};
}

double BreathNoise::tick (double w) noexcept
{
    // Kellet's economy pink filter
    pk[0] = 0.99765 * pk[0] + w * 0.0990460; pk[1] = 0.96300 * pk[1] + w * 0.2965164; pk[2] = 0.57000 * pk[2] + w * 1.0526913;
    const double pink = (pk[0] + pk[1] + pk[2] + w * 0.1848) * 0.28;
    const double x = col < 0 ? lerp (pink, lp.lp (pink) * 1.8, -col) : lerp (pink, (w - lp.lp (w)) * 0.7, col);
    return lerp (band.band (x) * 2.2, x, wide * wide);
}

void AirEngine::prepare (double s)
{
    sr = s; jet.allocate (static_cast<int> (sr / 12.0)); wide.allocate (static_cast<int> (sr * 0.03));
    turb.prepare (sr); dc.setCutoff (15.0, sr); reset (1);
}

void AirEngine::reset (std::uint32_t seed) noexcept
{
    seedV = seed; rng.seed (seed * 31u + 7u); breath.reset(); turb.reset();
    for (auto& r : res) r.reset();
    windF.reset(); windF2.reset(); grainF.reset(); jet.clear(); wide.clear(); jetLp.reset(); dc.reset();
    env = burst = jetFb = reedCnt = reedHold = grainEnv = windPh = 0; reedX = 0.3 + 0.4 * rng.uni(); modPh = rng.uni(); wander = wanderT = wanderCnt = 0; gate = false;
}

void AirEngine::setControls (const AirControls& nc, double noteHz) noexcept
{
    c = nc;
    const auto& m = modes[std::clamp (c.mode, 0, 7)];
    hz = 261.63 * std::pow (std::max (noteHz, 10.0) / 261.63, c.key);
    // Denser air: slower, darker, stronger resonance damping.
    const double dens = std::pow (2.0, (0.5 - c.dens) * 1.2);
    breath.set (clamp (c.color + m.tiltBias, -1.0, 1.0), clamp (m.centre * dens * std::pow (hz / 261.63, 0.5) * (0.6 + 0.6 * c.press), 80.0, sr * 0.4), c.band, sr);
    const double q = m.q * std::pow (4.0, c.reson * 2.0 - 1.0) * (1.2 - 0.6 * c.dens);
    for (size_t i = 0; i < kRes; ++i)
    {
        const double detune = 1.0 + 0.03 * c.instab * hashNoise (static_cast<std::int64_t> (i), seedV) + 0.02 * c.instab * wander * (i & 1 ? 1 : -1);
        const double f = hz * m.ratio[i] * detune;
        res[i].set (f, q, sr);
        resG[i] = f < sr * 0.45 ? m.gain[i] * std::sqrt (q) * 0.75 : 0.0; // sqrt(Q): constant noise power per resonance
    }
    static constexpr double makeup[8] { 2.1, 3.4, 5.2, 3.0, 1.8, 5.0, 5.2, 2.5 };
    outG = makeup[std::clamp (c.mode, 0, 7)] * 0.9;
    mixDirect = m.direct; mixRes = 0.35 + 1.3 * c.reson;
    mixJet = c.jetAmt * (0.3 + m.jet); mixReed = std::min (1.0, c.reed + 0.35 * m.reed * c.instab); mixWind = std::min (1.0, c.wind + m.wind * 0.8); mixOrg = std::min (1.0, c.organic + m.organic * 0.8);
    drone = m.drone;
    jetLen = clamp (0.5 * sr / (hz * c.jet), 2.0, double (jet.capacity())); jetLp.setCutoff (clamp (hz * 6.0 * c.jet, 200.0, sr * 0.4), sr);
    reedPer = sr / hz;
    const double wf = 300.0 + 1500.0 * (0.5 + 0.5 * wander) * (0.4 + c.press);
    windF.set (wf * dens, 3.0 + 5.0 * c.reson, sr); windF2.set (wf * 2.3 * dens, 4.0, sr);
    atkC = timeCoef (c.atk * 0.001, sr); relC = timeCoef (c.rel * 0.001 * 0.4, sr);
}

void AirEngine::render (double* l, double* r, double* mono, int n, const double* am) noexcept
{
    const double wanderC = timeCoef (0.35 / (0.3 + c.instab * 2.0), sr), modInc = c.modRate / sr;
    const double lvl = c.inten * (0.35 + 0.65 * c.press) * (0.5 + 0.5 * vel);
    for (int i = 0; i < n; ++i)
    {
        env += ((gate ? 1.0 : 0.0) - env) * (gate ? atkC : relC);
        // Air pressure oscillator: a breath cycle with random period and depth.
        modPh += modInc * (1.0 + 0.7 * c.instab * wander); if (modPh >= 1.0) modPh -= 1.0;
        if ((wanderCnt -= 1.0) <= 0) { wanderT = rng.bi(); wanderCnt = sr * (0.08 + 0.5 * rng.uni()); }
        wander += (wanderT - wander) * wanderC;
        const double cyc = 0.5 + 0.5 * fastSin (modPh);
        double p = env * (1.0 - c.mod * 0.92 * cyc * cyc) * (1.0 + 0.6 * c.instab * wander);
        if (am) p *= clamp (1.0 + 2.5 * am[i], 0.0, 3.0);
        burst *= 1.0 - 1.0 / (0.03 * sr);

        const double e = turb.tick (c.turb, rng);
        const double raw = breath.tick (rng.bi()) * p * e * (1.0 + 0.8 * burst);

        // Jet oscillator: edge-tone feedback through a saturating jet, excited only by the breath.
        sJetLen += (jetLen * (1.0 + 0.015 * c.instab * wander) - sJetLen) * 0.002;
        jet.push (raw * 0.5 + jetFb);
        jetFb = -softClip (jetLp.lp (jet.linear (sJetLen)) * (0.7 + 1.1 * c.press * p)) * 0.93;
        double x = raw * mixDirect + jetFb * mixJet * 0.45 * p;

        // Reed instability: logistic-map pulse train, from regular buzz to chaotic flutter.
        if (mixReed > 0.001)
        {
            if ((reedCnt -= 1.0) <= 0)
            {
                reedX = clamp ((3.2 + 0.79 * c.instab) * reedX * (1.0 - reedX), 0.02, 0.98);
                reedCnt += reedPer * (1.0 + c.instab * (reedX - 0.6)); reedHold = reedX;
            }
            reedHold *= 1.0 - 6.0 / reedPer;
            x += (reedHold - 0.1) * (0.4 + 0.6 * e) * mixReed * p * 0.55 + reedHold * raw * mixReed;
        }
        if (mixWind > 0.001) x += (windF.band (raw) + 0.5 * windF2.band (raw)) * mixWind * 4.0;
        if (mixOrg > 0.001)
        {
            if (rng.uni() < (2.0 + 60.0 * c.dens) / sr) { grainEnv = 0.3 + 0.7 * rng.uni(); grainDecay = 1.0 - 1.0 / (sr * (0.002 + 0.03 * rng.uni())); grainF.set (hz * std::exp2 (3.5 * rng.uni()), 6.0, sr); }
            grainEnv *= grainDecay;
            x += grainF.band (rng.bi() * grainEnv) * mixOrg * p * 3.0;
        }

        double rs = 0; for (size_t k = 0; k < kRes; ++k) rs += res[k].band (x) * resG[k];
        const double y = dc.tick (lerp (x, rs, clamp (0.25 + 0.65 * c.reson + 0.4 * drone, 0.0, 1.0)) * mixRes * lvl * outG);
        const double o = softClip (y * 0.7) * 1.2;
        mono[i] = o;
        wide.push (o);
        const double side = wide.at (static_cast<int> (sr * 0.0113)) * c.width * 0.6;
        l[i] = o + side; r[i] = o - side;
    }
}
}
