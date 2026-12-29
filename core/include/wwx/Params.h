// Parameter registry: ids, ranges, defaults and modulation scope. The host wrapper, presets, GUI and
// DSP all derive from this table, so a parameter cannot exist in one layer and be missing from another.
#pragma once
#include "Common.h"
#include <string>
#include <string_view>

namespace wwx
{
enum class ParamKind { Linear, Log, Int, Bool, Choice };
enum class ModScope { None, Voice, Global };

enum Param : int
{
#define F(s, ...) s,
#define L(s, ...) s,
#define I(s, ...) s,
#define B(s, ...) s,
#define C(s, ...) s,
#include "ParamList.inl"
#undef F
#undef L
#undef I
#undef B
#undef C
    kNumFixed,
    // Repeating blocks: base + index * stride + field
    kOsc0 = kNumFixed
};

enum OscField { oOn, oLevel, oPitch, oShape, oColor, oMod, oPan, kOscStride };
enum MpField { mpLevel, mpOffset, kMpStride };
enum FxSlotField { kFxSlots = 8 };
enum LfoField { lWave, lRate, lSync, lDiv, lPhase, lDepth, lDelay, lFade, lRetrig, lStereo, lPulse, kLfoStride };
enum EnvField { eA, eH, eD, eS, eR, eAC, eDC, eRC, eVel, eLoop, eSync, kEnvStride };
enum MatField { xOn, xSrc, xDst, xAmt, xPol, xCurve, xSmooth, kMatStride };

inline constexpr int kNumOsc = 8, kNumMp = 8, kNumLfo = 4, kNumEnv = 4, kNumMatrix = 32;
inline constexpr int kMp0 = kOsc0 + kNumOsc * kOscStride;
inline constexpr int kFxSlot0 = kMp0 + kNumMp * kMpStride;
inline constexpr int kLfo0 = kFxSlot0 + kFxSlots;
inline constexpr int kEnv0 = kLfo0 + kNumLfo * kLfoStride;
inline constexpr int kMat0 = kEnv0 + kNumEnv * kEnvStride; ///< everything below this may be copied per voice
inline constexpr int kNumParams = kMat0 + kNumMatrix * kMatStride;

constexpr int osc (int i, OscField f) { return kOsc0 + i * kOscStride + f; }
constexpr int mp (int i, MpField f) { return kMp0 + i * kMpStride + f; }
constexpr int lfo (int i, LfoField f) { return kLfo0 + i * kLfoStride + f; }
constexpr int env (int i, EnvField f) { return kEnv0 + i * kEnvStride + f; }
constexpr int mat (int i, MatField f) { return kMat0 + i * kMatStride + f; }

using Choices = std::vector<std::string>;

struct ParamInfo
{
    std::string id, name, unit;
    double min = 0, max = 1, def = 0;
    ParamKind kind = ParamKind::Linear;
    ModScope scope = ModScope::None;
    Choices choices;

    double toNorm (double v) const noexcept
    {
        v = clamp (v, min, max);
        return kind == ParamKind::Log ? std::log (v / min) / std::log (max / min) : (v - min) / (max - min);
    }
    double fromNorm (double n) const noexcept
    {
        n = clamp (n, 0.0, 1.0);
        const double v = kind == ParamKind::Log ? min * std::exp (n * std::log (max / min)) : min + n * (max - min);
        return kind == ParamKind::Linear || kind == ParamKind::Log ? v : std::round (v);
    }
};

/// Immutable registry; construct before audio starts.
class ParamTable
{
public:
    static const ParamTable& get();
    const ParamInfo& operator[] (int i) const noexcept { return infos[static_cast<size_t> (i)]; }
    int size() const noexcept { return static_cast<int> (infos.size()); }
    int indexOf (std::string_view id) const noexcept;               ///< -1 when unknown
    /// Modulation destinations. Entry 0 is "None" (-1). Append-only across releases.
    const std::vector<int>& destinations() const noexcept { return dests; }
    int destinationFor (int param) const noexcept;
private:
    ParamTable();
    std::vector<ParamInfo> infos;
    std::vector<int> dests;
};

/// Modulation sources, in the order used by the matrix.
enum ModSource : int
{
    srcNone, srcLfo1, srcLfo2, srcLfo3, srcLfo4, srcLfo1R, srcLfo2R, srcLfo3R, srcLfo4R,
    srcEnv1, srcEnv2, srcEnv3, srcEnv4, srcRnd1, srcRnd2, srcSh1, srcSh2,
    srcSeq1, srcSeq2, srcSeq3, srcSeq4, srcVelocity, srcAftertouch, srcMpePress, srcMpeSlide, srcMpePitch,
    srcBreath, srcModWheel, srcExpression, srcCcA, srcCcB, srcFollower, srcKey, kNumSources
};
const Choices& modSourceNames();
/// Musical divisions in quarter-note beats, matching kDivisions.
double divisionBeats (int index) noexcept;
/// Bitmask of semitones for each entry of kScales.
int scaleMask (int index) noexcept;
} // namespace wwx
