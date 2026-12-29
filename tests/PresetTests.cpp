#include "FactoryPresets.h"
#include "Randomizer.h"
#include "Test.h"
#include <map>
#include <set>
using namespace wwx; using namespace test;
TEST (preset, factory_library_is_valid)
{ const auto& f = factoryPresets(); CHECK (f.size() >= 100); std::set<std::string> names; std::set<std::vector<double>> values; std::map<std::string, int> cat; for (size_t i = 0; i < f.size(); ++i) { PresetData d; d.name = f[i].name; std::string e; CHECK_MSG (parsePreset (f[i].recipe, d, e), e); CHECK_MSG (names.insert (f[i].name).second, f[i].name); CHECK_MSG (values.insert (d.values).second, f[i].name); ++cat[f[i].category]; } CHECK (cat.size() == presetCategories().size()); for (const auto& c : presetCategories()) CHECK_MSG (cat[c] >= 6, c); }
TEST (preset, parser_reports_errors)
{ PresetData d; std::string e; for (const char* bad : { "nope=1", "pBreath=x", "pBreath=7", "pInst=Kazoo", "mod:lfo1>nope=.5", "mod:lfo1>vfCut=.5/zz", "foo:1,2", "lock:abc@1", "junk" }) CHECK_MSG (! parsePreset (bad, d, e) && ! e.empty(), bad); CHECK (parsePreset ("qDiv=1/8. gdlDiv=1/8", d, e)); CHECK (d.values[QDiv] == 6 && d.values[GdlDiv] == 7); }
TEST (preset, every_factory_preset_sounds_and_differs)
{
    const auto& f = factoryPresets(); std::vector<std::vector<double>> prints; const int bands = 24;
    for (size_t i = 0; i < f.size(); ++i)
    {
        const auto d = loadFactoryPreset (i); Rig r (48000, 512); r.load (d.values, d.extra); r.transport = { 120, 0, true, true };
        r.on (60, .8); r.on (67, .7, 2400); const auto a = r.run (4); const double lv = rms (a.l), pk = std::max (peak (a.l), peak (a.r));
        CHECK_MSG (finite (a.l) && finite (a.r), f[i].name); CHECK_MSG (lv > .012, std::string (f[i].name) + " rms " + std::to_string (lv)); CHECK_MSG (pk < .97, std::string (f[i].name) + " peak " + std::to_string (pk));
        // Fingerprint: log band energies at eight moments
        RealFft ft (2048); std::vector<double> re (1025), im (1025), w (2048), b (2048), print; for (int t = 0; t < 8; ++t) { for (size_t k = 0; k < 2048; ++k) b[k] = a.l[size_t (t) * 23000 + 4000 + k] * (.5 - .5 * std::cos (kTwoPi * double (k) / 2048)); ft.forward (b.data(), re.data(), im.data(), w.data()); for (int q = 0; q < bands; ++q) { const int lo = int (3 * std::pow (300, double (q) / bands)), hi = std::max (lo + 1, int (3 * std::pow (300, double (q + 1) / bands))); double e = 1e-7; for (int k = lo; k < hi; ++k) e += re[size_t (k)] * re[size_t (k)] + im[size_t (k)] * im[size_t (k)]; print.push_back (std::max (-30.0, 10 * std::log10 (e))); } }
        for (size_t j = 0; j < prints.size(); ++j) { double e = 0; for (size_t k = 0; k < print.size(); ++k) e += std::abs (print[k] - prints[j][k]); e /= double (print.size()); CHECK_MSG (e > 1.5, std::string (f[i].name) + " ~ " + f[j].name + " distance " + std::to_string (e)); }
        prints.push_back (print);
        r.off (60); r.off (67); r.transport.playing = false; r.run (.2); r.synth.setParam (EngFb, 0);
    }
}

TEST (preset, random_scopes_change_only_their_section)
{
    const auto base = loadFactoryPreset (4); const auto& t = ParamTable::get();
    for (int s = int (RandomScope::Physical); s <= int (RandomScope::Effects); ++s)
    {
        const auto scope = RandomScope (s); const auto a = randomized (base, scope, 1, 5), b = randomized (base, scope, 1, 5), c = randomized (base, scope, 1, 6); CHECK (a.values == b.values); CHECK (a.values != c.values); int moved = 0, allowed = 0;
        for (int i = 0; i < kNumParams; ++i) { const bool changed = std::abs (a.values[size_t (i)] - base.values[size_t (i)]) > 1e-9, may = randomizes (scope, i); if (may && t[i].kind == ParamKind::Linear) { ++allowed; moved += changed; } if (changed && ! may) CHECK_MSG (i == MasterVol || i == EngAOn || i == EngBOn || i == EngCOn || i == EngDOn || (scope == RandomScope::Modulation && i >= kMat0), t[i].id); }
        if (scope != RandomScope::Modulation) CHECK_MSG (moved > allowed * .95, std::to_string (s) + ": " + std::to_string (moved) + "/" + std::to_string (allowed));
    }
}
TEST (preset, random_all_is_audible_safe_and_complete)
{
    const auto base = loadFactoryPreset (4); const auto& t = ParamTable::get(); int silent = 0; std::vector<int> touched (size_t (kMat0), 0); const int runs = 60;
    for (int k = 0; k < runs; ++k) { const auto d = randomized (base, RandomScope::Everything, k % 2 ? 1 : .5, std::uint32_t (k)); const auto a = audition (d); CHECK (a.finite); CHECK_MSG (a.peak < .97, std::to_string (k) + " peak " + std::to_string (a.peak)); silent += a.loudness < .012; CHECK (d.values[MpeOn] == base.values[MpeOn]); for (int i = 0; i < kMat0; ++i) touched[size_t (i)] += std::abs (d.values[size_t (i)] - base.values[size_t (i)]) > 1e-9; }
    CHECK_MSG (silent == 0, std::to_string (silent) + " silent"); for (int i = 0; i < kMat0; ++i) if (randomizes (RandomScope::Everything, i)) CHECK_MSG (touched[size_t (i)] > runs / 5, t[i].id);
}
