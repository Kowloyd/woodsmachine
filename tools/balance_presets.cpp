// Maintainer tool: prints a masterVol trim per factory preset so the library plays at an even level.
#include "FactoryPresets.h"
#include <cstdio>
using namespace wwx;
int main()
{
    for (size_t i = 0; i < factoryPresets().size(); ++i)
    {
        auto d = loadFactoryPreset (i); double gain = 0;
        for (int pass = 0; pass < 3; ++pass)
        {
            Synth s; s.prepare (48000); for (int k = 0; k < kNumParams; ++k) s.setParam (k, d.values[size_t (k)]); s.extra().publish (d.extra); std::vector<double> l (480), r (480); Transport t { 120, 0, true, true }; double e = 0, pk = 0, loud = 0;
            for (int b = 0; b < 600; ++b) { std::vector<MidiEvent> ev; if (b == 0) ev.push_back ({ 0, MidiType::NoteOn, 0, 60, .8 }); if (b == 5) ev.push_back ({ 0, MidiType::NoteOn, 0, 67, .7 }); AudioIO io; io.main[0] = l.data(); io.main[1] = r.data(); io.samples = 480; s.process (io, ev.data(), int (ev.size()), t); t.beat += .02; for (size_t k = 0; k < 480; ++k) { e = .9999 * e + .0001 * .5 * (l[k] * l[k] + r[k] * r[k]); loud = std::max (loud, e); pk = std::max ({ pk, std::abs (l[k]), std::abs (r[k]) }); } }
            const double want = std::min (20 * std::log10 (.10 / std::sqrt (loud)), 20 * std::log10 (.72 / pk)); double& v = d.values[MasterVol]; v = clamp (v + want, -40, 6); gain = v;
        }
        std::printf ("%s|%.1f\n", factoryPresets()[i].name, gain);
    }
}
