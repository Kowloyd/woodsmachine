// Engine A - physically inspired woodwinds.
// Bore: digital waveguide with frequency-dependent wall/radiation loss, tone-hole scattering junction and end correction.
// Exciters: pressure-controlled single reed, double reed (Bernoulli-shaped), and delayed air jet.
#pragma once
#include "Instruments.h"
namespace wwx
{
enum class Articulation : int
{ Sustain, Legato, Staccato, Marcato, Tongued, Soft, Flutter, DoubleTongue, Growl, Multiphonics, Overblow, HarmonicRegister, KeyClicks, BreathAttack, Glissando, Fortepiano, Tremolo, Sforzando, Crescendo, Decrescendo, Swell, GlissOut, ChromaticRun };
inline constexpr int kNumArticulations = 23;

struct PhysicalControls
{
    int instrument = 1;
    double boreLen = 1, boreDia = 1, taper = 0, reedStiff = .5, reedOpen = .5, reedPress = .5, emb = .5, jetPos = 0, jetVel = 1, breath = .7,
           toneHole = 0, reson = .5, damp = .3, rad = .5, body = .4, noise = .2, intonation = 1, vibRate = 5, vibDepth = .1, vibDelay = .4,
           artAmt = .5, glissRange = -5, glissTime = 180, flutRate = 22, keyClick = .1, attack = 20, release = 50, mpVent = .5, fpLevel = .3, fpTime = 120, fpCresc = 0, fpSwell = 1.5, glissDelay = .35, dynLow = .12, dynTime = 2.5, natural = 1, human = .5, wild = 0, tremRate = 6; ///< tremRate: full alternations per second
    int tremInterval = 3;
    Articulation art = Articulation::Sustain;
    int reg = 0;
};

/// Linear bore losses: wall/radiation low-pass plus DC blocker, with an analytic phase-delay query for tuning.
class BoreLoss
{
public:
    void set (double hz, double gain, double sr) noexcept { lp.setCutoff (hz, sr); dc.setCutoff (6.0, sr); g = gain; }
    double tick (double x) noexcept { return dc.tick (lp.lp (x)) * g; }
    double delayAt (double w) const noexcept { return lp.phaseDelay (w) + dc.phaseDelay (w); }
    void reset() noexcept { lp.reset(); dc.reset(); }
private:
    OnePole lp; DcBlock dc; double g = 0.95;
};

/// Second-order reed displacement driven by the pressure across the reed.
class ReedDynamics
{
public:
    void set (double hz, double q, double sr) noexcept { f.set (std::min (hz, sr * 0.4), q, sr); }
    double tick (double dp) noexcept { f.tick (dp); return f.lp; }
    void reset() noexcept { f.reset(); }
private:
    Svf f;
};

class PhysicalEngine
{
public:
    void prepare (double sampleRate, int oversample); ///< allocates
    void setOversample (int factor) noexcept;                ///< 1 or 2; clears the air column
    void reset (std::uint32_t seed) noexcept;
    /// legato: keep the air column vibrating, only move the pitch.
    void noteOn (double velocity, bool legato) noexcept;
    void noteOff() noexcept { gate = false; }
    void setControls (const PhysicalControls& c, double noteHz) noexcept;
    /// breathMod: per-sample additive pressure from other engines; ext: audio injected into the bore. Either may be null.
    void render (double* out, int n, const double* breathMod, const double* ext) noexcept;
    double borePitchCorrection() const noexcept { return corr; }
private:
    double shapeTone (double y) noexcept;  ///< natural-tone waveform curve
    double glissOffset() const noexcept;   ///< semitones
    double tick (double breathMod, double ext) noexcept;
    double pressure() noexcept;
    double dynamicLevel() const noexcept; ///< loudness contour of fp and sfz, 1 = full, may briefly exceed 1
    void track (double x) noexcept;
    void updateTuning() noexcept;

    double baseSr = 48000, sr = 48000; int os = 1;
    const InstrumentSpec* spec = nullptr;
    PhysicalControls c;
    DelayLine boreA, boreB, boreM, jet; OnePole mpLp;
    BoreLoss loss; ReedDynamics reed; HalfBand dec;
    Svf nat[7], bodyF[3], clickF, holeF, chiff; OnePole radLp, noiseLp; DcBlock outDc;
    Svf trackBp; Rng rng;
    double hz = 440, target = 440, lenA = 100, lenB = 20, jetLen = 50, sLenA = 100, sLenB = 20, sJet = 50, glideC = 0.002;
    double env = 0, atkC = 0, relC = 0, velocity = 1, age = 0, vibPh = 0, artPh = 0, growlPh = 0, click = 0, accent = 0, glissPos = 0, pmLast = 0;
    double reflOff = .7, reflSlope = -.3, shape = 0, pClose = 1, kick = 0.9, ventG = 0, ventTarget = 0, ventPos = .33, jetGain = 2.5, jetOff = 0, noiseAmt = 0, outG = 1;
    double lastA = 0, lastOut = 0, bodyMix = 0;
    double lastReg = 1, mpAmt = 0, mpRatio = 1.5, mpLast = 0, dyn = 1, tremPh = 0, drift = 0, drift2 = 0, driftT = 0, driftT2 = 0, driftCnt = 0, slur = 0, scoop = 0, noteRnd[4] {}, natG[7] {}, natMix = 1, drive = 0, vibNow = 0, lastY = 0; bool tremUpper = false; bool overblown = false;
    double corr = 0, trPrev = 0, trCount = 0, trSum = 0; int trN = 0;
    bool gate = false, legatoNote = false, first = true;
};
}
