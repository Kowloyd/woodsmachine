// CPU profile: cost of each engine, effect and quality mode at 16 voices, as a share of real time on one core.
#include "FactoryPresets.h"
#include <chrono>
#include <cstdio>
using namespace wwx;
static double cost (double sr, const char* recipe, int voices)
{
    PresetData d; std::string e; if (! parsePreset (recipe, d, e)) { std::printf ("%s\n", e.c_str()); return 0; } Synth s; s.prepare (sr); for (int i = 0; i < kNumParams; ++i) s.setParam (i, d.values[size_t (i)]); s.extra().publish (d.extra); std::vector<double> l (256), r (256); AudioIO io; io.main[0] = l.data(); io.main[1] = r.data(); io.samples = 256;
    std::vector<MidiEvent> on; for (int i = 0; i < voices; ++i) on.push_back ({ 0, MidiType::NoteOn, 0, 40 + i * 3, .8 }); s.process (io, on.data(), int (on.size()), {}); const int blocks = int (sr * 2 / 256); double worst = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < blocks; ++i) { const auto a = std::chrono::steady_clock::now(); s.process (io, nullptr, 0, {}); worst = std::max (worst, std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count()); } const double t = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); std::printf ("%6.1f%%  worst block %5.1f%%", t / (blocks * 256 / sr) * 100, worst / (256 / sr) * 100); return t;
}
int main()
{
    const char* a = "revOn=0", *d8 = "engAOn=0 engDOn=1 g1On=1 g2On=1 g3On=1 g4On=1 g5On=1 g6On=1 g7On=1 g8On=1 mLevel=.5 mCount=8 revOn=0"; struct R { const char* n; const char* r; double sr; int v; };
    const std::string all = "engBOn=1 engCOn=1 sPitch=3 engDOn=1 g1On=1 g2On=1 g3On=1 g4On=1 g5On=1 g6On=1 g7On=1 g8On=1 mLevel=.5 fltOn=1 satOn=1 fldOn=1 dstOn=1 gdlOn=1 sdlOn=1 resOn=1", eco = all + " quality=Eco osFx=1x", high = all + " quality=High osPhys=2x osFx=4x";
    for (const auto& x : std::initializer_list<R> { { "idle", "revOn=0", 48000, 0 }, { "A physical, 16 voices", a, 48000, 16 }, { "A physical 2x, 16 voices", "revOn=0 osPhys=2x", 48000, 16 }, { "B air, 16 voices", "engAOn=0 engBOn=1 revOn=0", 48000, 16 }, { "C spectral (fed by A), 16 voices", "engCOn=1 sPitch=3 sFormant=2 revOn=0", 48000, 16 }, { "D all eight generators, 16 voices", d8, 48000, 16 }, { "All effects, no voices", "fltOn=1 satOn=1 fldOn=1 dstOn=1 gdlOn=1 sdlOn=1 resOn=1", 48000, 0 }, { "Everything, Eco", eco.c_str(), 48000, 16 }, { "Everything, Standard", all.c_str(), 48000, 16 }, { "Everything, High", high.c_str(), 48000, 16 }, { "Everything, Standard 96k", all.c_str(), 96000, 16 }, { "Everything, Eco 192k", eco.c_str(), 192000, 16 } }) { std::printf ("%-36s %6.0f Hz ", x.n, x.sr); cost (x.sr, x.r, x.v); std::printf ("\n"); }
}
