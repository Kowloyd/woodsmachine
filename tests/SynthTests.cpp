#include "Test.h"
#include <chrono>
using namespace wwx; using namespace test;
static double hz (int n) { return 440 * semis (n - 69); }

TEST (synth, note_on_off_and_silence)
{ Rig r; r.set ("revOn", 0.0); r.set ("pVibDepth", 0.0); auto a = r.run (.1); CHECK (peak (a.l) == 0); r.on (69); a = r.run (1.2); CHECK (rms (a.l, 24000) > .02); NEAR (centsError (a.l, 48000, 440, 36000, 9600), 0, 3); r.off (69); r.run (.6); a = r.run (.2); CHECK (peak (a.l) < 1e-6); CHECK (r.synth.activeVoices() == 0); }
TEST (synth, midi_offsets_are_sample_accurate)
{ for (int off : { 0, 17, 200, 255 }) { Rig r; r.set ("revOn", 0.0); r.set ("engAOn", 0.0); r.set ("engDOn", 1.0); r.set ("g1On", 0.0); r.set ("g2On", 0.0); r.set ("g8On", 1.0); r.set ("env1A", .5); r.on (60, 1, off); const auto a = r.run (.05); size_t first = 0; while (first < a.l.size() && a.l[first] == 0) ++first; CHECK_MSG (int (first) >= off && int (first) <= off + 2, std::to_string (first)); } }
TEST (synth, block_size_does_not_change_the_result_much)
{ auto go = [] (int b) { Rig r (48000, b); r.set ("revOn", 0.0); r.set ("engAOn", 0.0); r.set ("engDOn", 1.0); r.on (57); return r.run (.4).l; }; const auto a = go (32), b = go (512); double e = 0; for (size_t i = 0; i < a.size(); ++i) e = std::max (e, std::abs (a[i] - b[i])); CHECK_MSG (e < 1e-9, std::to_string (e)); }
TEST (synth, polyphony_and_stealing)
{
    Rig r; for (int i = 0; i < 16; ++i) r.on (40 + i, .7, i * 4); r.run (.2); CHECK (r.synth.activeVoices() == 16); r.on (80); r.run (.05); CHECK (r.synth.activeVoices() == 16); r.off (40); r.run (.05); // the stolen oldest note's off must not end another voice
    for (int i = 1; i < 16; ++i) r.off (40 + i); r.off (80); r.run (2); CHECK (r.synth.activeVoices() == 0);
    Rig q; q.set ("polyphony", 4.0); for (int i = 0; i < 9; ++i) q.on (50 + i, .7, i); const auto a = q.run (.3); CHECK (q.synth.activeVoices() == 4); CHECK (finite (a.l));
}
TEST (synth, stealing_does_not_click)
{ Rig r; r.set ("polyphony", 1.0); r.set ("revOn", 0.0); r.set ("pInst", "Concert Flute"); r.on (60, 1); r.on (67, 1, 24000); const auto a = r.run (1); double before = 0, at = 0; for (size_t i = 20000; i < 23900; ++i) before = std::max (before, std::abs (a.l[i] - a.l[i - 1])); for (size_t i = 23990; i < 24060; ++i) at = std::max (at, std::abs (a.l[i] - a.l[i - 1])); CHECK_MSG (at < before * 3 + .01, std::to_string (at / before)); }
TEST (synth, overlapping_equal_notes)
{ Rig r; r.set ("env1R", 20.0); r.on (60); r.on (60, .8, 4800); r.run (.2); CHECK (r.synth.activeVoices() == 2); r.off (60); r.run (.3); CHECK (r.synth.activeVoices() == 1); r.off (60); r.run (.3); CHECK (r.synth.activeVoices() == 0); }
TEST (synth, sustain_pedal)
{ Rig r; r.set ("env1R", 20.0); r.on (60); r.run (.1); r.send (MidiType::Controller, 64, 1); r.off (60, 10); r.run (.4); CHECK (r.synth.activeVoices() == 1); r.send (MidiType::Controller, 64, 0); r.run (.4); CHECK (r.synth.activeVoices() == 0); r.send (MidiType::Controller, 64, 1); r.on (60, .8, 5); r.off (60, 500); r.on (60, .8, 1000); r.run (.2); r.send (MidiType::Controller, 64, 0); r.run (.4); CHECK (r.synth.activeVoices() == 1); }
TEST (synth, mono_legato_and_unison)
{
    Rig r; r.set ("voiceMode", "Legato"); r.set ("revOn", 0.0); r.set ("pVibDepth", 0.0); r.set ("env1R", 20.0); r.on (60); r.on (64, .8, 9600); auto a = r.run (1); CHECK (r.synth.activeVoices() == 1); NEAR (centsError (a.l, 48000, hz (64), 36000, 8000), 0, 4); r.off (64); a = r.run (1); NEAR (centsError (a.l, 48000, hz (60), 36000, 8000), 0, 4); r.off (60); r.run (.4); CHECK (r.synth.activeVoices() == 0);
    Rig u; u.set ("voiceMode", "Unison"); u.set ("unison", 5.0); u.set ("env1R", 20.0); u.on (60); u.run (.2); CHECK (u.synth.activeVoices() == 5); u.off (60); u.run (.4); CHECK (u.synth.activeVoices() == 0);
}
TEST (synth, glide_moves_pitch)
{ Rig r; r.set ("voiceMode", "Mono"); r.set ("glideMode", "Always"); r.set ("glideTime", 2000.0); r.set ("engAOn", 0.0); r.set ("engDOn", 1.0); r.set ("g1On", 0.0); r.set ("revOn", 0.0); r.on (48); r.run (.3); r.on (60); const auto a = r.run (4); CHECK (std::abs (centsError (a.l, 48000, hz (60), 4800, 4800)) > 60); NEAR (centsError (a.l, 48000, hz (60), 180000, 8000), 0, 3); }
TEST (synth, pitch_bend_and_mpe)
{
    Rig r; r.set ("engAOn", 0.0); r.set ("engDOn", 1.0); r.set ("g1On", 0.0); r.set ("revOn", 0.0); r.on (60); r.send (MidiType::PitchBend, 0, 1); auto a = r.run (.6); NEAR (centsError (a.l, 48000, hz (62), 14400, 8000), 0, 3);
    Rig m; m.set ("engAOn", 0.0); m.set ("engDOn", 1.0); m.set ("g1On", 0.0); m.set ("revOn", 0.0); m.set ("mpeOn", 1.0); m.on (60, .8, 0, 1); m.send (MidiType::PitchBend, 0, 7.0 / 48, 0, 1); m.send (MidiType::PitchBend, 0, -.5, 0, 2); a = m.run (.6); NEAR (centsError (a.l, 48000, hz (67), 14400, 8000), 0, 3); // only its own channel bends a note
    m.off (60, 0, 2); m.run (.5); CHECK (m.synth.activeVoices() == 1); m.off (60, 0, 1); m.run (.6); CHECK (m.synth.activeVoices() == 0);
}
TEST (synth, controllers_reach_the_matrix)
{
    const auto& t = ParamTable::get(); struct S { ModSource s; std::function<void (Rig&)> f; };
    for (const auto& s : { S { srcModWheel, [] (Rig& r) { r.send (MidiType::Controller, 1, 1); } }, S { srcBreath, [] (Rig& r) { r.send (MidiType::Controller, 2, 1); } }, S { srcAftertouch, [] (Rig& r) { r.send (MidiType::ChannelPressure, 0, 1); } }, S { srcAftertouch, [] (Rig& r) { r.send (MidiType::PolyPressure, 60, 1, 1); } }, S { srcCcA, [] (Rig& r) { r.send (MidiType::Controller, 16, 1); } } })
    { auto go = [&] (bool move) { Rig r; r.set ("mm1Src", double (s.s)); r.set ("mm1Dst", double (t.destinationFor (VoiceLevel))); r.set ("mm1Amt", -1.0); r.on (60); if (move) s.f (r); r.run (.4); return rms (r.run (.2).l); }; CHECK (go (false) > .01); CHECK_MSG (go (true) < go (false) * .5, modSourceNames()[size_t (s.s)]); }
}
TEST (synth, keyswitches_change_articulation)
{ auto go = [] (int ks) { Rig r; r.set ("keySwitch", 1.0); r.set ("pArtAmt", .9); if (ks >= 0) r.on (12 + ks); r.on (62, .8, 10); return r.run (.8).l; }; const auto a = go (-1), b = go (2); CHECK (rms (a, 24000) > .01); CHECK (rms (b, 24000) < rms (a, 24000) * .3); }
TEST (synth, new_articulations_by_keyswitch_and_tempo)
{
    auto go = [] (int ks) { Rig r; r.set ("keySwitch", 1.0); r.set ("revOn", 0.0); r.set ("pVibDepth", 0.0); r.set ("pTremSync", 1.0); r.set ("pTremDiv", "1/8"); r.set ("pTremInt", 4.0); r.transport = { 150, 0, true, true }; r.on (12 + ks); r.on (64, .8, 10); return r.run (1.2).l; };
    const auto plain = go (0), fp = go (15), tr = go (16); CHECK (rms (fp, 40000) < rms (plain, 40000) * .5); // 1/8 at 150 bpm = 200 ms per note
    NEAR (centsError (tr, 48000, hz (64), 23000, 2400), 0, 12); NEAR (centsError (tr, 48000, hz (68), 32600, 2400), 0, 12);
}
TEST (synth, engines_work_alone_and_together)
{
    static const char* ids[] { "engAOn", "engBOn", "engCOn", "engDOn" };
    for (int mask = 1; mask < 16; ++mask) for (int route = 0; route < 5; ++route)
    { if (mask == 4) continue; Rig r; for (int i = 0; i < 4; ++i) r.set (ids[i], mask >> i & 1); r.set ("routing", double (route)); r.set ("engFb", .8); r.set ("xAD", .3); r.set ("xDA", .3); r.set ("xBA", .3); r.set ("xAB", .3); r.on (57); r.on (64); const auto a = r.run (.5); CHECK (finite (a.l)); const double lv = rms (a.l, 12000); CHECK_MSG (lv > .003 && lv < .6, "mask " + std::to_string (mask) + " route " + std::to_string (route) + " rms " + std::to_string (lv)); }
}
TEST (synth, feedback_routing_at_maximum_is_stable)
{ Rig r; for (const char* s : { "engAOn", "engBOn", "engCOn", "engDOn" }) r.set (s, 1.0); r.set ("routing", "Feedback"); r.set ("engFb", .95); r.set ("fbTone", 12000.0); r.set ("eFb", 1.0); r.set ("sFb", .95); r.set ("fxFb", .9); r.on (48); r.on (55); const auto a = r.run (6); CHECK (finite (a.l)); CHECK (peak (a.l) <= 1.0); double dc = 0; for (size_t i = 200000; i < a.l.size(); ++i) dc += a.l[i]; CHECK (std::abs (dc / double (a.l.size() - 200000)) < .005); r.off (48); r.off (55); r.set ("fxFb", 0.0); r.run (8); CHECK (rms (r.run (.5).l) < .01); }
TEST (synth, latency_is_reported_and_aligned)
{
    // Dry engine onset with the spectral path active must be late by exactly the reported latency.
    auto onset = [] (bool spec, int fft) { Rig r; r.set ("engAOn", 0.0); r.set ("engDOn", 1.0); r.set ("g1On", 0.0); r.set ("g2On", 0.0); r.set ("g8On", 1.0); r.set ("revOn", 0.0); r.set ("engCOn", spec); r.set ("engCLevel", 0.0); r.set ("sFft", double (fft)); r.on (60, 1); const auto a = r.run (.3); size_t i = 0; while (i < a.l.size() && a.l[i] == 0) ++i; return std::pair { int (i), r.synth.latency() }; };
    const auto base = onset (false, 1); CHECK (base.second == 0); for (int f = 0; f < 4; ++f) { const auto o = onset (true, f); CHECK (o.second == 512 << f); CHECK_MSG (o.first - base.first == o.second, std::to_string (o.first)); }
}
TEST (synth, spectral_voice_tail_completes)
{ Rig r; r.set ("engCOn", 1.0); r.set ("sFft", 3.0); r.set ("env1R", 30.0); r.set ("revOn", 0.0); r.on (60); r.run (.5); r.off (60); r.run (.4); const auto a = r.run (.2); CHECK (r.synth.activeVoices() == 0); CHECK (peak (a.l) < 1e-5); }
TEST (synth, separate_engine_outputs)
{ Rig r; r.captureEngines = true; r.set ("engBOn", 1.0); r.set ("engDOn", 1.0); r.on (60); r.run (.4); for (int e = 0; e < 4; ++e) { const double v = rms (r.engine[e][0], 9600); if (e == 2) CHECK (v < 1e-9); else CHECK_MSG (v > .001, std::to_string (e)); } }
TEST (synth, sequencer_plays_and_stops_cleanly)
{
    Rig r; r.set ("qOn", 1.0); r.set ("env1R", 20.0); r.synth.extra().publish (r.extra); r.on (60); auto a = r.run (1); CHECK (rms (a.l) > .01); CHECK (r.synth.telemetry().step.load() >= 0); r.off (60); r.run (.5); CHECK (r.synth.activeVoices() == 0); CHECK (r.synth.telemetry().step.load() == -1);
    Rig h; h.set ("qOn", 1.0); h.set ("qTrig", "Transport"); h.set ("env1R", 20.0); h.synth.extra().publish (h.extra); h.transport = { 120, 7.25, true, true }; a = h.run (1); CHECK (rms (a.l) > .01); h.transport.playing = false; h.run (.5); CHECK (h.synth.activeVoices() == 0);
}
TEST (synth, midi_clock_tempo)
{ Rig r; r.set ("qOn", 1.0); r.set ("qClock", "MIDI Clock"); r.set ("qTrig", "Transport"); r.synth.extra().publish (r.extra); r.send (MidiType::Start, 0, 0); for (int i = 0; i < 24 * 8; ++i) r.send (MidiType::Clock, 0, 0, int (i * 48000.0 * 60 / 90 / 24) + 1); r.run (5); NEAR (r.synth.telemetry().tempo.load(), 90, 1.0); CHECK (r.synth.telemetry().step.load() >= 0); r.send (MidiType::Stop, 0, 0); r.run (.5); CHECK (r.synth.telemetry().step.load() == -1); }
TEST (synth, parameter_locks_apply)
{ auto go = [] (bool lock) { Rig r; r.set ("qOn", 1.0); if (lock) for (auto& s : r.extra.pattern.steps) { s.lockDest = ParamTable::get().destinationFor (VoiceLevel); s.lockValue = .1f; } r.synth.extra().publish (r.extra); r.on (60); return rms (r.run (1).l); }; CHECK (go (true) < go (false) * .4); }
TEST (synth, tuning_table_applies)
{ Rig r; r.set ("engAOn", 0.0); r.set ("engDOn", 1.0); r.set ("g1On", 0.0); r.set ("revOn", 0.0); r.extra.customTuning[60] = 333; r.synth.extra().publish (r.extra); r.set ("tuning", "Custom Table"); r.on (60); const auto a = r.run (.6); NEAR (centsError (a.l, 48000, 333, 14400, 8000), 0, 3); }
TEST (synth, sample_rate_changes)
{ Rig r; for (double s : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0, 44100.0 }) { r.sr = s; r.synth.prepare (s); r.set ("pVibDepth", 0.0); r.set ("revOn", 0.0); r.on (69); const auto a = r.run (1.0); NEAR (centsError (a.l, s, 440, size_t (s * .7), size_t (s * .2)), 0, 3); } }
TEST (synth, panic_and_reset_controllers)
{ Rig r; r.send (MidiType::Controller, 64, 1); r.on (60); r.on (64); r.run (.1); r.send (MidiType::Controller, 120, 0); r.run (.01); CHECK (r.synth.activeVoices() == 0); r.on (60); r.run (.1); r.send (MidiType::Controller, 121, 0); r.off (60, 5); r.run (1.5); CHECK (r.synth.activeVoices() == 0); }

static void everythingOn (Rig& r)
{
    for (const char* s : { "engAOn", "engBOn", "engCOn", "engDOn", "fltOn", "satOn", "fldOn", "dstOn", "gdlOn", "sdlOn", "revOn", "resOn", "qOn" }) r.set (s, 1.0);
    for (int i = 1; i <= 8; ++i) r.set (("g" + std::to_string (i) + "On").c_str(), 1.0);
    r.set ("mLevel", .7); r.set ("mCount", 8.0); r.set ("routing", "Feedback"); r.set ("engFb", .6); r.set ("qTrig", "Transport"); r.set ("qClock", "Internal"); r.set ("sPitch", 3.0); r.set ("sBlur", .3); r.set ("sFormant", 4.0); r.set ("vfType", "Low-pass 24"); r.set ("sMorph", .4);
    const auto& t = ParamTable::get(); const int nd = int (t.destinations().size()); for (int i = 0; i < 32; ++i) { const auto p = "mm" + std::to_string (i + 1); r.set ((p + "Src").c_str(), double (1 + i % (kNumSources - 1))); r.set ((p + "Dst").c_str(), double (1 + (i * 37) % (nd - 1))); r.set ((p + "Amt").c_str(), i & 1 ? .15 : -.15); }
    r.synth.extra().publish (r.extra);
}
TEST (stress, sixteen_voices_everything_on)
{ for (double sr : { 48000.0, 192000.0 }) { Rig r (sr, 512); everythingOn (r); for (int i = 0; i < 16; ++i) r.on (36 + i * 4, .9, i * 11); const auto t = std::chrono::steady_clock::now(); const auto a = r.run (3); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(); std::printf ("       %.0f Hz: %.1f%% of one core, peak %.2f\n", sr, s / 3 * 100, peak (a.l)); CHECK (finite (a.l) && finite (a.r)); CHECK (peak (a.l) <= 1); CHECK (rms (a.l) > .01); } }
TEST (stress, no_allocation_in_process)
{
    Rig r (48000, 256); everythingOn (r); std::vector<double> l (256), q (256); AudioIO io; io.main[0] = l.data(); io.main[1] = q.data(); io.samples = 256; Rng rng (2); std::vector<MidiEvent> ev (8);
    int hits = 0; for (int b = 0; b < 3000; ++b) { for (size_t i = 0; i < 8; ++i) ev[i] = { int (i) * 30, i & 1 ? MidiType::NoteOff : MidiType::NoteOn, 0, 30 + int (rng.uni() * 60), .8 }; if (b % 50 == 0) { r.synth.setParam (SFft, int (rng.uni() * 4)); r.synth.setParam (OsPhys, b / 50 & 1); r.synth.setParam (OsFx, b / 50 % 3); r.synth.setParam (VoiceMode, b / 50 % 4); r.synth.setParam (Tuning, b / 50 % 11); r.synth.setParam (PInst, b / 50 % 16); r.synth.extra().publish (r.extra); } { NoAlloc g; r.synth.process (io, ev.data(), 8, r.transport); hits += NoAlloc::count(); } } CHECK_MSG (hits == 0, std::to_string (hits) + " allocations");
}
TEST (stress, random_automation_never_breaks)
{
    const auto& t = ParamTable::get(); Rng rng (99); for (int trial = 0; trial < 12; ++trial) { Rig r (trial % 3 == 0 ? 96000 : 44100, 128); std::vector<double> l (128), q (128); AudioIO io; io.main[0] = l.data(); io.main[1] = q.data(); io.samples = 128; for (int b = 0; b < 1500; ++b) { for (int k = 0; k < 6; ++k) { const int p = int (rng.uni() * kNumParams); r.synth.setParam (p, t[p].fromNorm (rng.uni())); } MidiEvent e { int (rng.uni() * 128), rng.uni() < .6 ? MidiType::NoteOn : MidiType::NoteOff, int (rng.uni() * 16), int (rng.uni() * 128), rng.uni() }; if (rng.uni() < .1) e.type = MidiType (int (rng.uni() * 11)); r.synth.process (io, &e, b % 7 == 0, r.transport); CHECK (finite (l) && finite (q)); CHECK (peak (l) <= 1); } }
}
TEST (stress, long_session_has_no_drift)
{ Rig r; r.set ("engBOn", 1.0); r.set ("fxFb", .5); r.set ("gdlOn", 1.0); double first = 0; for (int m = 0; m < 40; ++m) { r.on (60); const auto a = r.run (2); CHECK (finite (a.l)); if (m == 3) first = rms (a.l); if (m == 39) NEAR (rms (a.l) / first, 1, .2); r.off (60); r.run (1); } r.run (25); CHECK (rms (r.run (.5).l) < 1e-4); }
