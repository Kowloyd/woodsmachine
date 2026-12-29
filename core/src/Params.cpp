#include "wwx/Params.h"
#include <unordered_map>
namespace wwx
{
namespace
{
const Choices kVoiceModes { "Poly", "Mono", "Legato", "Unison" };
const Choices kGlideModes { "Off", "Overlapping Notes", "Always" };
const Choices kSteals { "Oldest", "Quietest", "Lowest", "Highest" };
const Choices kTunings { "12-TET", "Just Intonation", "Pythagorean", "Quarter-Comma Meantone", "Werckmeister III", "19-TET", "24-TET", "31-TET", "Bohlen-Pierce", "Harmonic Series", "Custom Table" };
const Choices kQualities { "Eco", "Standard", "High" };
const Choices kOs2 { "1x", "2x" };
const Choices kOs4 { "1x", "2x", "4x" };
const Choices kRoutings { "Parallel", "Serial", "Split", "Hybrid", "Feedback" };
const Choices kFilterTypes { "Low-pass 12", "Low-pass 24", "High-pass", "Band-pass", "Notch", "Vowel" };
const Choices kFilterTypesOff { "Off", "Low-pass 12", "Low-pass 24", "High-pass", "Band-pass", "Notch" };
const Choices kInstruments { "Piccolo", "Concert Flute", "Alto Flute", "Bass Flute", "Bb Clarinet", "A Clarinet", "Bass Clarinet", "Contrabass Clarinet", "Oboe", "English Horn", "Bassoon", "Contrabassoon", "Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax" };
const Choices kArticulations { "Sustain", "Legato", "Staccato", "Marcato", "Tongued Attack", "Soft Attack", "Flutter Tongue", "Double Tongue", "Growl", "Multiphonics", "Overblowing", "Harmonic Register", "Key Clicks", "Breath Attack", "Pitch Glissando", "Fortepiano", "Tremolo", "Sforzando", "Crescendo", "Decrescendo", "Swell", "Gliss From Note", "Chromatic Run" };
const Choices kAirModes { "Flute Air", "Clarinet Breath", "Oboe Breath", "Bassoon Air", "Wind Textures", "Organic Noise", "Air Drones", "Experimental Wind" };
const Choices kFftSizes { "512", "1024", "2048", "4096" };
const Choices kOverlaps { "4x", "8x" };
const Choices kMorphs { "Live Input", "Piccolo", "Concert Flute", "Alto Flute", "Bass Flute", "Bb Clarinet", "A Clarinet", "Bass Clarinet", "Contrabass Clarinet", "Oboe", "English Horn", "Bassoon", "Contrabassoon", "Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax", "Experimental Resonator", "Abstract" };
const Choices kShSources { "Noise", "LFO 1", "LFO 2", "Follower" };
const Choices kDivisions { "4 bars", "2 bars", "1 bar", "1/2", "1/4.", "1/4", "1/8.", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
const Choices kDirections { "Forward", "Reverse", "Ping-Pong", "Random" };
const Choices kClocks { "Host", "Internal", "MIDI Clock" };
const Choices kRunModes { "Transport", "Held Keys" };
const Choices kNotes { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
const Choices kScales { "Chromatic", "Major", "Natural Minor", "Harmonic Minor", "Dorian", "Phrygian", "Lydian", "Mixolydian", "Locrian", "Major Pentatonic", "Minor Pentatonic", "Whole Tone", "Octatonic", "Hirajoshi", "Double Harmonic", "Messiaen III" };
const Choices kFxRoutings { "Serial", "Parallel", "Split Pairs" };
const Choices kDistTypes { "Hard Clip", "Fuzz", "Bit Crush", "Rectify" };
const Choices kFxNames { "Filter", "Saturation", "Wavefolder", "Distortion", "Granular Delay", "Spectral Delay", "Reverb", "Resonator" };
const Choices kWaves { "Sine", "Triangle", "Saw", "Reverse Saw", "Square", "Pulse", "Random", "Sample & Hold", "Smooth Random", "Custom" };
const Choices kRetrig { "Free Running", "Retrigger" };
const Choices kPolarity { "Unipolar", "Bipolar", "Inverted" };
const Choices kCurves { "Linear", "Exponential", "Logarithmic", "S-Curve", "Stepped" };
const Choices kGens { "Pipe Gen", "Reed Gen", "Air Gen", "Formant Gen", "Modal Gen", "Granular Gen", "Noise Gen", "Feedback Gen" };

constexpr ModScope V = ModScope::Voice, G = ModScope::Global, N = ModScope::None;
}

const Choices& modSourceNames()
{
    static const Choices c { "None", "LFO 1", "LFO 2", "LFO 3", "LFO 4", "LFO 1 R", "LFO 2 R", "LFO 3 R", "LFO 4 R",
        "Env 1", "Env 2", "Env 3", "Env 4", "Random 1", "Random 2", "S&H 1", "S&H 2", "Seq Lane 1", "Seq Lane 2", "Seq Lane 3", "Seq Lane 4",
        "Velocity", "Aftertouch", "MPE Pressure", "MPE Slide", "MPE Pitch", "Breath CC2", "Mod Wheel", "Expression", "CC A", "CC B", "Audio Follower", "Key Track" };
    return c;
}

double divisionBeats (int i) noexcept
{
    static constexpr double b[] { 16, 8, 4, 2, 1.5, 1, 0.75, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    return b[std::clamp (i, 0, 11)];
}

int scaleMask (int i) noexcept
{
    auto m = [] (std::initializer_list<int> n) { int r = 0; for (int x : n) r |= 1 << x; return r; };
    static const int s[] { 0xfff, m ({ 0, 2, 4, 5, 7, 9, 11 }), m ({ 0, 2, 3, 5, 7, 8, 10 }), m ({ 0, 2, 3, 5, 7, 8, 11 }), m ({ 0, 2, 3, 5, 7, 9, 10 }),
        m ({ 0, 1, 3, 5, 7, 8, 10 }), m ({ 0, 2, 4, 6, 7, 9, 11 }), m ({ 0, 2, 4, 5, 7, 9, 10 }), m ({ 0, 1, 3, 5, 6, 8, 10 }), m ({ 0, 2, 4, 7, 9 }),
        m ({ 0, 3, 5, 7, 10 }), m ({ 0, 2, 4, 6, 8, 10 }), m ({ 0, 2, 3, 5, 6, 8, 9, 11 }), m ({ 0, 2, 3, 7, 8 }), m ({ 0, 1, 4, 5, 7, 8, 11 }), m ({ 0, 2, 3, 4, 6, 7, 8, 10, 11 }) };
    return s[std::clamp (i, 0, 15)];
}

const ParamTable& ParamTable::get() { static const ParamTable t; return t; }

ParamTable::ParamTable()
{
    infos.reserve (static_cast<size_t> (kNumParams));
    auto add = [this] (std::string id, std::string name, double lo, double hi, double d, ParamKind k, std::string unit, ModScope s, Choices c = {})
    { infos.push_back ({ std::move (id), std::move (name), std::move (unit), lo, hi, d, k, s, std::move (c) }); };
    auto flt = [&] (std::string id, std::string n, double lo, double hi, double d, std::string u, ModScope s) { add (std::move (id), std::move (n), lo, hi, d, ParamKind::Linear, std::move (u), s); };
    auto lg = [&] (std::string id, std::string n, double lo, double hi, double d, std::string u, ModScope s) { add (std::move (id), std::move (n), lo, hi, d, ParamKind::Log, std::move (u), s); };
    auto in = [&] (std::string id, std::string n, double lo, double hi, double d) { add (std::move (id), std::move (n), lo, hi, d, ParamKind::Int, "", N); };
    auto sw = [&] (std::string id, std::string n, double d) { add (std::move (id), std::move (n), 0, 1, d, ParamKind::Bool, "", N); };
    auto ch = [&] (std::string id, std::string n, double d, const Choices& c) { add (std::move (id), std::move (n), 0, double (c.size() - 1), d, ParamKind::Choice, "", N, c); };

#define F(s, id, n, lo, hi, d, u, m) flt (id, n, lo, hi, d, u, m);
#define L(s, id, n, lo, hi, d, u, m) lg (id, n, lo, hi, d, u, m);
#define I(s, id, n, lo, hi, d) in (id, n, lo, hi, d);
#define B(s, id, n, d) sw (id, n, d);
#define C(s, id, n, d, c) ch (id, n, d, c);
#include "wwx/ParamList.inl"
#undef F
#undef L
#undef I
#undef B
#undef C
    for (int i = 0; i < kNumOsc; ++i)
    {
        const std::string p = "g" + std::to_string (i + 1), n = kGens[size_t (i)] + " ";
        sw (p + "On", n + "On", i < 2 ? 1 : 0);
        flt (p + "Level", n + "Level", 0, 1, 0.6, "", V);
        flt (p + "Pitch", n + "Pitch", -48, 48, 0, "st", V);
        flt (p + "Shape", n + "Shape", 0, 1, 0.5, "", V);
        flt (p + "Color", n + "Color", 0, 1, 0.5, "", V);
        flt (p + "Mod", n + "Mod", 0, 1, 0, "", V);
        flt (p + "Pan", n + "Pan", -1, 1, 0, "", V);
    }
    for (int i = 0; i < kNumMp; ++i)
    {
        const std::string p = "mp" + std::to_string (i + 1), n = "Partial " + std::to_string (i + 1) + " ";
        flt (p + "Level", n + "Level", 0, 1, 1.0 - 0.08 * i, "", V);
        flt (p + "Offset", n + "Offset", -1200, 1200, 0, "ct", V);
    }
    for (int i = 0; i < kFxSlots; ++i) ch ("fxSlot" + std::to_string (i + 1), "FX Slot " + std::to_string (i + 1), i, kFxNames);
    for (int i = 0; i < kNumLfo; ++i)
    {
        const std::string p = "lfo" + std::to_string (i + 1), n = "LFO " + std::to_string (i + 1) + " ";
        static constexpr double rates[] { 0.5, 2.0, 0.1, 6.0 };
        ch (p + "Wave", n + "Wave", 0, kWaves); lg (p + "Rate", n + "Rate", 0.01, 40, rates[i], "Hz", V);
        sw (p + "Sync", n + "Sync", 0); ch (p + "Div", n + "Division", 5, kDivisions);
        flt (p + "Phase", n + "Phase", 0, 1, 0, "", V); flt (p + "Depth", n + "Depth", 0, 1, 1, "", V);
        flt (p + "Delay", n + "Delay", 0, 5, 0, "s", N); flt (p + "Fade", n + "Fade In", 0, 5, 0, "s", N);
        ch (p + "Retrig", n + "Trigger", 1, kRetrig); flt (p + "Stereo", n + "Stereo Phase", 0, 1, 0.25, "", N);
        flt (p + "Pulse", n + "Pulse Width", 0.05, 0.95, 0.25, "", V);
    }
    for (int i = 0; i < kNumEnv; ++i)
    {
        const std::string p = "env" + std::to_string (i + 1), n = (i == 0 ? "Amp Env " : "Env " + std::to_string (i + 1) + " ");
        lg (p + "A", n + "Attack", 0.5, 20000, i == 0 ? 3 : 20, "ms", V); lg (p + "H", n + "Hold", 0.1, 5000, 0.1, "ms", V);
        lg (p + "D", n + "Decay", 1, 20000, 400, "ms", V); flt (p + "S", n + "Sustain", 0, 1, i == 0 ? 1 : 0.5, "", V);
        lg (p + "R", n + "Release", 1, 20000, i == 0 ? 180 : 300, "ms", V);
        flt (p + "AC", n + "Attack Curve", -1, 1, 0, "", N); flt (p + "DC", n + "Decay Curve", -1, 1, -0.5, "", N);
        flt (p + "RC", n + "Release Curve", -1, 1, -0.5, "", N); flt (p + "Vel", n + "Velocity Sens", 0, 1, i == 0 ? 0 : 0.3, "", N);
        sw (p + "Loop", n + "Loop", 0); sw (p + "Sync", n + "Tempo Sync", 0);
    }
    for (int i = 0; i < static_cast<int> (infos.size()); ++i) if (infos[size_t (i)].scope != N) { if (dests.empty()) dests.push_back (-1); dests.push_back (i); }
    Choices dn { "None" };
    for (size_t i = 1; i < dests.size(); ++i) dn.push_back (infos[size_t (dests[i])].name);
    for (int i = 0; i < kNumMatrix; ++i)
    {
        const std::string p = "mm" + std::to_string (i + 1), n = "Mod " + std::to_string (i + 1) + " ";
        sw (p + "On", n + "On", 1); ch (p + "Src", n + "Source", 0, modSourceNames()); ch (p + "Dst", n + "Destination", 0, dn);
        flt (p + "Amt", n + "Amount", -1, 1, 0, "", N); ch (p + "Pol", n + "Polarity", 0, kPolarity); ch (p + "Curve", n + "Curve", 0, kCurves);
        flt (p + "Smooth", n + "Smoothing", 0, 1, 0.1, "", N);
    }
}

int ParamTable::indexOf (std::string_view id) const noexcept
{
    static const auto map = [this] { std::unordered_map<std::string_view, int> m; for (int i = 0; i < size(); ++i) m.emplace (infos[size_t (i)].id, i); return m; }();
    const auto it = map.find (id); return it == map.end() ? -1 : it->second;
}
int ParamTable::destinationFor (int param) const noexcept
{
    for (size_t i = 1; i < dests.size(); ++i) if (dests[i] == param) return static_cast<int> (i);
    return 0;
}
}
