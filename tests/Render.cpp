// Offline renderer: wwx_render "<preset name or #index>" out.wav [seconds] [note ...]
#include "FactoryPresets.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
using namespace wwx;
int main (int argc, char** argv)
{
    if (argc < 3) { for (size_t i = 0; i < factoryPresets().size(); ++i) std::printf ("#%zu  %-24s %s\n", i, factoryPresets()[i].category, factoryPresets()[i].name); std::puts ("usage: wwx_render <name|#index> out.wav [seconds] [note ...]"); return 1; }
    size_t idx = factoryPresets().size(); for (size_t i = 0; i < factoryPresets().size(); ++i) if (factoryPresets()[i].name == std::string (argv[1]) || "#" + std::to_string (i) == argv[1]) idx = i; if (idx == factoryPresets().size()) { std::puts ("preset not found"); return 1; }
    const auto p = loadFactoryPreset (idx); Synth s; s.prepare (48000); for (int i = 0; i < kNumParams; ++i) s.setParam (i, p.values[size_t (i)]); s.extra().publish (p.extra); const double sec = argc > 3 ? std::atof (argv[3]) : 6; const int total = int (sec * 48000); std::vector<int> notes; for (int i = 4; i < argc; ++i) notes.push_back (std::atoi (argv[i])); if (notes.empty()) notes = { 60 };
    std::vector<std::int16_t> pcm; std::vector<double> l (480), r (480); Transport t { 110, 0, true, true }; Rng dither (1); const int blocks = total / 480; const int offBlock = blocks * 7 / 10;
    for (int b = 0; b < blocks; ++b) { std::vector<MidiEvent> ev; for (size_t i = 0; i < notes.size(); ++i) { if (int (i) * 30 == b) ev.push_back ({ 0, MidiType::NoteOn, 0, notes[i], .8 }); if (b == offBlock) ev.push_back ({ 0, MidiType::NoteOff, 0, notes[i], 0 }); } AudioIO io; io.main[0] = l.data(); io.main[1] = r.data(); io.samples = 480; s.process (io, ev.data(), int (ev.size()), t); t.beat += 480.0 * t.bpm / 60 / 48000; if (b == offBlock) t.playing = false; for (size_t i = 0; i < 480; ++i) for (double v : { l[i], r[i] }) pcm.push_back (std::int16_t (clamp (v * 32767 + dither.bi(), -32767, 32767))); }
    std::ofstream f (argv[2], std::ios::binary); auto u32 = [&] (std::uint32_t v) { for (int i = 0; i < 4; ++i) f.put (char (v >> (8 * i))); }; auto u16 = [&] (std::uint32_t v) { f.put (char (v)); f.put (char (v >> 8)); }; const auto bytes = std::uint32_t (pcm.size() * 2); f << "RIFF"; u32 (36 + bytes); f << "WAVEfmt "; u32 (16); u16 (1); u16 (2); u32 (48000); u32 (192000); u16 (4); u16 (16); f << "data"; u32 (bytes); for (auto v : pcm) u16 (std::uint16_t (v)); return f.good() ? 0 : 1;
}
