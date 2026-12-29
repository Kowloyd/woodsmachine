#include "Test.h"
#include <set>
using namespace wwx; using namespace test;

TEST (dsp, fft_roundtrip_and_reference)
{
    for (int n : { 512, 1024, 2048, 4096 })
    {
        RealFft f (n); const auto s = size_t (n); std::vector<double> x (s), y (s), re (s / 2 + 1), im (s / 2 + 1), w (s); Rng r (3); for (auto& v : x) v = r.bi();
        f.forward (x.data(), re.data(), im.data(), w.data()); double a = 0, b = 0; for (size_t i = 0; i < s; ++i) { a += x[i] * std::cos (kTwoPi * 17.0 * double (i) / n); b -= x[i] * std::sin (kTwoPi * 17.0 * double (i) / n); }
        NEAR (re[17], a, 1e-9); NEAR (im[17], b, 1e-9); f.inverse (re.data(), im.data(), y.data(), w.data()); double e = 0; for (size_t i = 0; i < s; ++i) e = std::max (e, std::abs (x[i] - y[i])); CHECK (e < 1e-12);
    }
}
TEST (dsp, halfband_rejects_images)
{
    for (double fr : { 0.05, 0.2, 0.26, 0.4 }) { HalfBand h; double e = 0; for (int n = 0; n < 6000; ++n) { const double o = h.down (std::sin (kTwoPi * fr * 2 * n), std::sin (kTwoPi * fr * (2 * n + 1))); if (n > 3000) e += o * o; } const double db = 10 * std::log10 (e / 1500 + 1e-30); if (fr < .25) NEAR (db, 0, .1); else CHECK (db < -65); }
}
TEST (dsp, parameter_registry_is_consistent)
{
    const auto& t = ParamTable::get(); CHECK (t.size() == kNumParams); std::set<std::string> ids, names;
    for (int i = 0; i < t.size(); ++i)
    {
        CHECK_MSG (ids.insert (t[i].id).second, t[i].id); CHECK_MSG (names.insert (t[i].name).second, t[i].name); // regression: two parameters called "Noise Color"
        CHECK (t.indexOf (t[i].id) == i); CHECK_MSG (t[i].def >= t[i].min && t[i].def <= t[i].max, t[i].id);
        NEAR (t[i].fromNorm (t[i].toNorm (t[i].def)), t[i].def, 1e-9 * (1 + std::abs (t[i].def))); if (t[i].kind == ParamKind::Choice) CHECK (int (t[i].choices.size()) == int (t[i].max) + 1);
    }
    CHECK (t[mat (31, xSmooth)].id == "mm32Smooth"); CHECK (t[osc (7, oPan)].id == "g8Pan"); CHECK (t[env (3, eSync)].id == "env4Sync"); CHECK (t[lfo (0, lWave)].id == "lfo1Wave");
}
TEST (dsp, physical_models_play_in_tune)
{
    for (double sr : { 44100.0, 96000.0 }) for (int os : { 1, 2 }) { if (sr > 50000 && os == 2) continue;
        for (int in = 0; in < 16; ++in) for (int k = 0; k < 4; ++k)
        {
            const auto& s = instrument (in); const int note = s.lowNote + (s.highNote - s.lowNote) * k / 3; const double f = 440 * semis (note - 69); PhysicalEngine e; e.prepare (sr, os); PhysicalControls c; c.instrument = in; c.vibDepth = c.human = 0; e.reset (3); e.setControls (c, f); e.noteOn (.8, false);
            std::vector<double> x (size_t (sr * 1.6)); for (size_t i = 0; i + 32 <= x.size(); i += 32) { e.setControls (c, f); e.render (&x[i], 32, nullptr, nullptr); }
            const double err = centsError (x, sr, f, size_t (sr * 1.1), size_t (sr * .2)), lv = rms (x, size_t (sr)); const auto id = std::string (s.name) + " note " + std::to_string (note) + " err " + std::to_string (err);
            CHECK_MSG (std::abs (err) < 4.0, id); CHECK_MSG (lv > .05 && lv < .5, id); } }
}
TEST (dsp, physical_model_survives_random_parameters)
{
    Rng r (11);
    for (double sr : { 44100.0, 192000.0 }) for (int trial = 0; trial < 60; ++trial)
    {
        PhysicalEngine e; e.prepare (sr, 1); e.reset (std::uint32_t (trial)); PhysicalControls c; e.noteOn (1, false); double pk = 0; std::vector<double> x (64), ext (64);
        for (int b = 0; b < 500; ++b)
        {
            if (b % 25 == 0) { c.instrument = int (r.uni() * 16); c.art = Articulation (int (r.uni() * kNumArticulations)); c.fpLevel = r.uni(); c.dynLow = r.uni(); c.dynTime = r.uni(); c.natural = r.uni(); c.human = r.uni(); c.wild = r.uni() < .5 ? 0 : r.uni(); c.fpCresc = r.uni(); c.tremInterval = int (24 * r.uni()) - 12; c.tremRate = 1 + 40 * r.uni(); c.reg = int (r.uni() * 4); for (double* p : { &c.taper, &c.jetPos }) *p = r.bi(); for (double* p : { &c.boreLen, &c.boreDia, &c.jetVel }) *p = std::exp2 (r.bi()); for (double* p : { &c.reedStiff, &c.reedOpen, &c.reedPress, &c.emb, &c.breath, &c.toneHole, &c.reson, &c.damp, &c.rad, &c.body, &c.noise, &c.artAmt, &c.mpVent, &c.vibDepth }) *p = r.uni(); }
            for (auto& v : ext) v = r.bi(); e.setControls (c, 20 * std::exp2 (8 * r.uni())); e.render (x.data(), 64, ext.data(), ext.data()); CHECK (finite (x)); pk = std::max (pk, peak (x));
        }
        CHECK_MSG (pk < 30, std::to_string (pk));
    }
}
TEST (dsp, multiphonics_are_inharmonic)
{
    PhysicalEngine e; e.prepare (48000, 1); PhysicalControls c; c.instrument = 13; c.art = Articulation::Multiphonics; c.artAmt = .9; c.mpVent = .8; c.vibDepth = 0; e.reset (3); e.setControls (c, 196); e.noteOn (.8, false);
    std::vector<double> x (96000); for (size_t i = 0; i < x.size(); i += 32) { e.setControls (c, 196); e.render (&x[i], 32, nullptr, nullptr); }
    RealFft f (4096); std::vector<double> re (2049), im (2049), w (4096), b (4096); for (size_t i = 0; i < 4096; ++i) b[i] = x[80000 + i] * (.5 - .5 * std::cos (kTwoPi * double (i) / 4096)); f.forward (b.data(), re.data(), im.data(), w.data());
    double top = 0, inh = 0; for (size_t k = 3; k < 400; ++k) { const double m = std::hypot (re[k], im[k]), h = double (k) * 48000 / 4096 / 196; top = std::max (top, m); if (std::abs (h - std::round (h)) > .25) inh = std::max (inh, m); } CHECK (inh > top * .1);
}
static std::vector<double> articulated (PhysicalControls c, double f, double seconds)
{ PhysicalEngine e; e.prepare (48000, 1); e.reset (3); e.setControls (c, f); e.noteOn (.8, false); std::vector<double> x (size_t (seconds * 1500) * 32); for (size_t i = 0; i < x.size(); i += 32) { e.setControls (c, f); e.render (&x[i], 32, nullptr, nullptr); } return x; }
TEST (dsp, fortepiano_and_sforzando_contours)
{
    for (int in = 0; in < 16; ++in)
    {
        const auto& s = instrument (in); const double f = 440 * semis ((s.lowNote + s.highNote) / 2 - 69); PhysicalControls c; c.instrument = in; c.vibDepth = 0; c.art = Articulation::Fortepiano; const std::string n = s.name;
        auto x = articulated (c, f, 2); double loud = 0; for (size_t i = 0; i < 9600; i += 960) loud = std::max (loud, rms (x, i, i + 960)); const double piano = rms (x, 48000), db = 20 * std::log10 (piano / loud);
        CHECK_MSG (db < -8 && db > -20, n + " fp " + std::to_string (db) + " dB"); CHECK_MSG (std::abs (centsError (x, 48000, f, 60000, 9600)) < 5, n + " detuned in piano");
        c.fpCresc = 1; c.fpSwell = .8; x = articulated (c, f, 2); CHECK_MSG (rms (x, 72000) > piano * 2.2, n + " swell");
        c.art = Articulation::Sforzando; x = articulated (c, f, 1.5); loud = 0; for (size_t i = 0; i < 9600; i += 960) loud = std::max (loud, rms (x, i, i + 960)); const double sfz = 20 * std::log10 (rms (x, 48000) / loud); CHECK_MSG (sfz < -2.5 && sfz > -11, n + " sfz " + std::to_string (sfz) + " dB");
    }
}
TEST (dsp, natural_tone_follows_the_target_spectra)
{
    // Weighted RMS distance to the documented mezzo-forte spectra, twelve harmonics at four notes per instrument.
    for (int in = 0; in < 16; ++in)
    {
        double err[2]; for (int natural = 0; natural < 2; ++natural)
        {
            double se = 0, sw = 0; const auto& s = instrument (in); for (int k = 0; k < 4; ++k)
            {
                const double f = 440 * semis (s.lowNote + (s.highNote - s.lowNote) * k / 4 - 69); PhysicalControls c; c.instrument = in; c.vibDepth = c.human = 0; c.natural = natural; const auto x = articulated (c, f, 1.6); std::vector<double> h, t; double top = -99;
                for (int n = 1; n <= 12 && n * f < 9000; ++n) { double a = 0, b = 0; for (size_t i = 0; i < 24000; ++i) { const double w = .5 - .5 * std::cos (kTwoPi * double (i) / 24000), p = kTwoPi * f * n * double (i) / 48000; a += w * x[48000 + i] * std::cos (p); b += w * x[48000 + i] * std::sin (p); } h.push_back (20 * std::log10 (std::hypot (a, b) + 1e-9)); t.push_back (targetDb (in, f * n, n)); top = std::max (top, t.back()); }
                double a = 0, b = 0; std::vector<double> w; for (size_t i = 0; i < h.size(); ++i) { w.push_back (std::pow (10, std::max (t[i] - top, -40.0) / 40)); a += w[i] * (t[i] - h[i]); b += w[i]; } for (size_t i = 0; i < h.size(); ++i) { const double d = t[i] - h[i] - a / b; se += w[i] * d * d; sw += w[i]; }
            }
            err[natural] = std::sqrt (se / sw);
        }
        CHECK_MSG (err[1] < 8 && err[1] < err[0], std::string (instrument (in).name) + " " + std::to_string (err[0]) + " -> " + std::to_string (err[1]) + " dB");
    }
}
TEST (dsp, crescendo_decrescendo_swell)
{
    for (int in : { 1, 4, 8, 10, 13 }) { PhysicalControls c; c.instrument = in; c.vibDepth = 0; c.dynTime = 2; c.dynLow = .12; const double f = 440 * semis ((instrument (in).lowNote + instrument (in).highNote) / 2 - 69); auto level = [&] (Articulation a, double t) { c.art = a; const auto x = articulated (c, f, 2.6); return rms (x, size_t (t * 48000), size_t ((t + .15) * 48000)); }; const std::string n = instrument (in).name;
        const double c0 = level (Articulation::Crescendo, .25), c1 = level (Articulation::Crescendo, 2.2); CHECK_MSG (c1 > 4 * c0 && c0 > .001, n + " cresc"); CHECK_MSG (level (Articulation::Crescendo, 1.0) > c0 && level (Articulation::Crescendo, 1.0) < c1, n + " monotonic");
        CHECK_MSG (level (Articulation::Decrescendo, .3) > 4 * level (Articulation::Decrescendo, 2.2), n + " decresc"); const double mid = level (Articulation::Swell, .95); CHECK_MSG (mid > 3 * level (Articulation::Swell, .15) && mid > 3 * level (Articulation::Swell, 2.2), n + " swell"); }
}
TEST (dsp, glissando_from_note_and_chromatic_run)
{
    PhysicalControls c; c.instrument = 4; c.vibDepth = c.human = 0; const double f = 261.63; c.glissRange = -7; c.glissTime = 500; c.glissDelay = .6; c.art = Articulation::GlissOut; auto x = articulated (c, f, 2); NEAR (centsError (x, 48000, f, 16000, 6000), 0, 8); NEAR (centsError (x, 48000, f * semis (-7), 62000, 9600), 0, 25);
    c.art = Articulation::ChromaticRun; c.glissRange = -5; c.glissTime = 1500; x = articulated (c, f, 2.2); NEAR (centsError (x, 48000, f * semis (-5), 7000, 4800), 0, 25); NEAR (centsError (x, 48000, f * semis (-3), 7000 + 28800, 4800), 0, 25); NEAR (centsError (x, 48000, f, 86000, 9600), 0, 6);
}
TEST (dsp, wild_control_goes_from_stable_to_unstable)
{
    auto wander = [] (double wild) { PhysicalControls c; c.instrument = 13; c.vibDepth = 0; c.wild = wild; const auto x = articulated (c, 220, 4); double s = 0; for (int k = 0; k < 12; ++k) s += std::min (100.0, std::abs (centsError (x, 48000, 220, size_t (30000 + k * 11000), 4800))); return s / 12; }; const double a = wander (0), b = wander (1); CHECK_MSG (a < 8, std::to_string (a)); CHECK_MSG (b > 3 * a, std::to_string (a) + " " + std::to_string (b));
}
TEST (dsp, tremolo_alternates_in_tune)
{
    for (int in : { 1, 4, 8, 10, 13 }) for (int iv : { 3, -4, 1 })
    { PhysicalControls c; c.instrument = in; c.vibDepth = 0; c.art = Articulation::Tremolo; c.tremInterval = iv; c.tremRate = 2.5; const double f = 440 * semis ((instrument (in).lowNote + instrument (in).highNote) / 2 - 69); const auto x = articulated (c, f, 2);
      for (int k = 4; k < 8; ++k) { const double e = centsError (x, 48000, f * semis (k & 1 ? iv : 0), size_t (k * 9600 + 3600), 2400); CHECK_MSG (std::abs (e) < 12, std::string (instrument (in).name) + " interval " + std::to_string (iv) + " half " + std::to_string (k) + " " + std::to_string (e)); } }
}
TEST (dsp, registers_overblow_to_the_right_interval)
{
    for (auto [in, ratio] : { std::pair { 4, 3.0 }, { 1, 2.0 }, { 13, 2.0 } })
    { PhysicalEngine e; e.prepare (48000, 1); PhysicalControls c; c.instrument = in; c.reg = 1; c.vibDepth = 0; const double f = 196; e.reset (1); e.setControls (c, f); e.noteOn (.8, false); std::vector<double> x (72000); for (size_t i = 0; i < x.size(); i += 32) { e.setControls (c, f); e.render (&x[i], 32, nullptr, nullptr); } NEAR (centsError (x, 48000, f * ratio, 48000, 9600), 0, 6); }
}
TEST (dsp, air_engine_sounds_alone_in_every_mode)
{
    for (int m = 0; m < 8; ++m) { AirEngine a; a.prepare (48000); AirControls c; c.mode = m; a.reset (1); a.noteOn (.8, false); std::vector<double> l (48000), r (48000), mo (48000); for (size_t i = 0; i < 48000; i += 32) { a.setControls (c, 220); a.render (&l[i], &r[i], &mo[i], 32, nullptr); } const double lv = rms (mo, 12000); CHECK_MSG (lv > .05 && lv < .3, std::to_string (m) + " " + std::to_string (lv)); a.noteOff(); for (int k = 0; k < 2000; ++k) { a.setControls (c, 220); a.render (l.data(), r.data(), mo.data(), 32, nullptr); } CHECK (peak (std::vector<double> (mo.begin(), mo.begin() + 32)) < 1e-3); }
}
TEST (dsp, air_engine_survives_random_parameters)
{
    Rng r (5); for (int t = 0; t < 40; ++t) { AirEngine a; a.prepare (t & 1 ? 192000 : 44100); a.reset (1); a.noteOn (1, false); std::vector<double> l (64), q (64), m (64); for (int b = 0; b < 400; ++b) { AirControls c; c.mode = t % 8; for (double* p : { &c.press, &c.dens, &c.turb, &c.inten, &c.band, &c.jetAmt, &c.reson, &c.mod, &c.instab, &c.reed, &c.wind, &c.organic, &c.width }) *p = r.uni(); c.color = r.bi(); c.jet = std::exp2 (2 * r.bi()); a.setControls (c, 20 * std::exp2 (9 * r.uni())); a.render (l.data(), q.data(), m.data(), 64, l.data()); CHECK (finite (m)); CHECK (peak (l) < 3); } }
}
TEST (dsp, generators_are_tuned_and_bounded)
{
    for (int g : { 0, 1, 2, 3, 5, 7 }) for (double f : { 110.0, 440.0 })
    { ExperimentalEngine e; e.prepare (48000); ExperimentalControls c; c.gen[size_t (g)] = { true, 1, 1, g == 0 || g == 7 ? .9 : .15, .4, 0, 0 }; if (g == 7) { c.gen[7].shape = 0; c.feedback = 0; } std::vector<double> l (48000), r (48000), m (48000); for (size_t i = 0; i < 48000; i += 32) { e.setControls (c, f); e.render (&l[i], &r[i], &m[i], 32, nullptr, nullptr); } const double err = centsError (m, 48000, f, 24000, 9600); CHECK_MSG (std::abs (err) < 22, std::to_string (g) + "@" + std::to_string (f) + " " + std::to_string (err)); CHECK (rms (m, 12000) > .02); }
    Rng r (8); for (int t = 0; t < 40; ++t) { ExperimentalEngine e; e.prepare (t & 1 ? 192000 : 44100); std::vector<double> l (64), q (64), m (64), x (64); for (int b = 0; b < 400; ++b) { ExperimentalControls c; for (auto& g : c.gen) g = { true, r.uni(), std::exp2 (4 * r.bi()), r.uni(), r.uni(), r.uni(), r.bi() }; c.reson = r.uni(); c.feedback = r.uni(); c.grainDensity = 1 + 119 * r.uni(); c.grainSize = 5 + 495 * r.uni(); c.mpLevel = 1; c.mpCount = 8; for (size_t i = 0; i < 8; ++i) { c.partialLevel[i] = r.uni(); c.partialCents[i] = 1200 * r.bi(); } for (auto& v : x) v = r.bi(); e.setControls (c, 20 * std::exp2 (9 * r.uni())); e.render (l.data(), q.data(), m.data(), 64, x.data(), x.data()); CHECK (finite (l) && finite (q)); CHECK (peak (l) < 20); } }
}
static std::vector<double> throughSpectral (const std::vector<double>& x, SpectralControls c, double hz, double sr = 48000)
{ static const SpectralPlans plans; SpectralEngine e; e.prepare (sr, &plans); e.setControls (c, hz); e.reset (0, 1); std::vector<double> y (x.size()); for (size_t i = 0; i + 32 <= x.size(); i += 32) { e.setControls (c, hz); e.render (&x[i], &y[i], 32); } return y; }
static std::vector<double> saw (double f, size_t n) { std::vector<double> x (n); for (size_t i = 0; i < n; ++i) for (int h = 1; h * f < 18000; ++h) x[i] += .3 / h * std::sin (kTwoPi * f * h * double (i) / 48000); return x; }
TEST (dsp, spectral_engine_is_transparent_when_neutral)
{
    const auto x = saw (220, 48000); for (int fi = 0; fi < 4; ++fi) for (int ov : { 0, 1 }) { SpectralControls c; c.fftOrderIndex = fi; c.overlapIndex = ov; const auto y = throughSpectral (x, c, 220); const size_t lat = size_t (SpectralEngine::latencyFor (fi)); double e = 0; for (size_t i = 12000; i < 47000; ++i) e = std::max (e, std::abs (y[i] - x[i - lat])); CHECK_MSG (e < 1e-10, std::to_string (e)); }
}
TEST (dsp, spectral_transformations)
{
    const auto x = saw (220, 96000); SpectralControls c; c.fftOrderIndex = 2; c.pitch = 7; auto y = throughSpectral (x, c, 220); NEAR (centsError (y, 48000, 220 * semis (7), 48000, 9600), 0, 6); NEAR (rms (y, 24000) / rms (x, 24000), 1, .2);
    // Freeze keeps sounding after the input stops
    auto gated = x; std::fill (gated.begin() + 40000, gated.end(), 0.0); c = {}; c.freeze = 1; y = throughSpectral (gated, c, 220); CHECK (rms (y, 80000) > .5 * rms (x)); c.freeze = 0; y = throughSpectral (gated, c, 220); CHECK (rms (y, 80000) < 1e-9);
    // Morph changes the spectrum but keeps pitch and loudness
    for (int tgt = 1; tgt <= 16; ++tgt) { c = {}; c.morph = 1; c.morphB = tgt; y = throughSpectral (x, c, 220); NEAR (centsError (y, 48000, 220, 48000, 9600), 0, 8); NEAR (rms (y, 24000) / rms (x, 24000), 1, .35); }
    // Feedback at maximum stays bounded
    c = {}; c.feedback = .95; c.pitch = 3; c.blur = .5; y = throughSpectral (x, c, 220); CHECK (finite (y) && peak (y) < 4);
}
TEST (dsp, spectral_engine_survives_random_parameters)
{
    static const SpectralPlans plans; Rng r (21); for (int t = 0; t < 16; ++t) { SpectralEngine e; e.prepare (48000, &plans); std::vector<double> x (64), y (64); for (int b = 0; b < 1500; ++b) { SpectralControls c; c.fftOrderIndex = (b / 300) % 4; c.overlapIndex = b & 1; for (double* p : { &c.freeze, &c.pos, &c.stretch, &c.harm, &c.inharm, &c.blur, &c.smear, &c.partials, &c.gate, &c.morph }) *p = r.uni() < .5 ? 0 : r.uni(); c.feedback = .95 * r.uni(); c.pitch = 24 * r.bi(); c.formant = 24 * r.bi(); c.warp = r.bi(); c.morphA = int (r.uni() * 19); c.morphB = int (r.uni() * 19); for (auto& v : x) v = r.bi() * .5; e.setControls (c, 30 * std::exp2 (7 * r.uni())); e.render (x.data(), y.data(), 64); CHECK (finite (y)); CHECK_MSG (peak (y) < 40, std::to_string (peak (y))); } }
}
TEST (dsp, envelope_shapes)
{
    Envelope e; Envelope::Settings s { .1, .05, .1, .5, .2, 0, 0, 0, false }; e.trigger (false); double v = 0; for (int i = 0; i < 100; ++i) v = e.advance (.0005, s); NEAR (v, .5, .02); for (int i = 0; i < 100; ++i) v = e.advance (.0005, s); NEAR (v, 1, .02); for (int i = 0; i < 1000; ++i) v = e.advance (.0005, s); NEAR (v, .5, .01); e.release(); for (int i = 0; i < 200; ++i) v = e.advance (.0005, s); NEAR (v, .25, .02); for (int i = 0; i < 210; ++i) v = e.advance (.0005, s); CHECK (! e.active()); CHECK (v == 0);
    s.loop = true; e.trigger (false); double lo = 9, hi = 0; for (int i = 0; i < 4000; ++i) { v = e.advance (.0005, s); if (i > 1000) { lo = std::min (lo, v); hi = std::max (hi, v); } } CHECK (hi > .97 && lo < .55); // regression: loop must keep cycling
    e.reset(); e.trigger (false); s = { .0001, .0001, .0001, .3, .01, 0, 0, 0, false }; v = e.advance (.01, s); NEAR (v, .3, .05); // several stages inside one tick
}
TEST (dsp, lfo_waveforms)
{
    LfoCurve cv; for (size_t i = 0; i < 32; ++i) cv[i] = float (i) / 31.f; for (int w = 0; w < 10; ++w) for (double c = 0; c < 9; c += .013) { const double v = lfoWave (w, c, .3, cv, 5); CHECK (v >= -1 && v <= 1); CHECK (v == lfoWave (w, c, .3, cv, 5)); }
    NEAR (lfoWave (0, .25, .5, cv, 1), 1, 1e-9); NEAR (lfoWave (2, .75, .5, cv, 1), .5, 1e-9); NEAR (lfoWave (3, .75, .5, cv, 1), -.5, 1e-9); NEAR (lfoWave (5, .2, .3, cv, 1), 1, 0); NEAR (lfoWave (5, .4, .3, cv, 1), -1, 0); NEAR (lfoWave (9, .5, .5, cv, 1), 16.0 / 31, 1e-6); CHECK (lfoWave (7, 3.1, .5, cv, 1) == lfoWave (7, 3.9, .5, cv, 1));
}
TEST (dsp, modulation_matrix)
{
    const auto& t = ParamTable::get(); std::vector<double> base (static_cast<size_t> (kNumParams)); for (int i = 0; i < kNumParams; ++i) base[size_t (i)] = t[i].def; auto frame = base; SourceValues src {}; src[srcModWheel] = 1; src[srcLfo1] = -1;
    auto slot = [&] (int i, int s, int d, double a, int pol, int curve = 0) { base[size_t (mat (i, xSrc))] = s; base[size_t (mat (i, xDst))] = t.destinationFor (d); base[size_t (mat (i, xAmt))] = a; base[size_t (mat (i, xPol))] = pol; base[size_t (mat (i, xCurve))] = curve; };
    base[PBreath] = .5; slot (0, srcModWheel, PBreath, .25, 0); slot (31, srcModWheel, PBreath, .1, 0); frame = base; ModMatrix m; m.apply (base.data(), src, frame.data(), ModScope::Voice, .001); NEAR (frame[PBreath], .85, 1e-9); // two slots sum
    slot (31, srcLfo1, PBreath, .1, 1); m.reset(); frame = base; m.apply (base.data(), src, frame.data(), ModScope::Voice, .001); NEAR (frame[PBreath], .65, 1e-9);
    base[size_t (mat (0, xOn))] = 0; m.reset(); frame = base; m.apply (base.data(), src, frame.data(), ModScope::Voice, .001); NEAR (frame[PBreath], .4, 1e-9); // disabled
    base[size_t (mat (0, xOn))] = 1; base[size_t (mat (0, xSmooth))] = 1; src.fill (0); src[srcLfo1] = -1; m.reset(); frame = base; m.apply (base.data(), src, frame.data(), ModScope::Voice, .001); src[srcModWheel] = 1; double prev = .4; for (int i = 0; i < 200; ++i) { frame = base; m.apply (base.data(), src, frame.data(), ModScope::Voice, .001); CHECK (std::abs (frame[PBreath] - prev) < .002); prev = frame[PBreath]; } CHECK (prev > .45); // smoothing: no jumps
    slot (2, srcModWheel, RevMix, .5, 0); m.reset(); frame = base; m.apply (base.data(), src, frame.data(), ModScope::Voice, .001); CHECK (frame[RevMix] == base[RevMix]); m.apply (base.data(), src, frame.data(), ModScope::Global, .001); CHECK (frame[RevMix] > base[RevMix]);
    for (int c = 0; c < 5; ++c) { NEAR (shapeModulation (0, srcModWheel, 0, c), 0, 1e-9); NEAR (shapeModulation (1, srcModWheel, 0, c), 1, 1e-9); NEAR (shapeModulation (1, srcModWheel, 2, c), 0, 1e-9); }
}
TEST (dsp, tuning_systems_and_scala)
{
    for (int s = 0; s < 10; ++s) { const auto t = builtInTuning (s); if (s > 0) NEAR (t[60], 261.6256, .001); for (size_t i = 1; i < 128; ++i) CHECK (t[i] >= t[i - 1]); } NEAR (builtInTuning (0)[69], 440, 1e-9); NEAR (builtInTuning (1)[67] / builtInTuning (1)[60], 1.5, 1e-4); NEAR (builtInTuning (6)[84] / builtInTuning (6)[60], 2, 1e-9);
    TuningTable t; std::string e; CHECK (parseScala ("! test.scl\n!\nPentatonic\n 5\n!\n 9/8\n 5/4\n 3/2\n 1000.0\n 2/1\n", "", t, e)); NEAR (t[63] / t[60], 1.5, 1e-9); NEAR (t[65] / t[60], 2, 1e-9); NEAR (t[59] * 2 / t[60], std::exp2 (1000.0 / 1200), 1e-9);
    CHECK (parseScala ("x\n12\n100.\n200.\n300.\n400.\n500.\n600.\n700.\n800.\n900.\n1000.\n1100.\n2/1\n", "12\n0\n127\n60\n69\n432.0\n12\n0\n1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n", t, e)); NEAR (t[69], 432, 1e-6); NEAR (t[60], 432 * semis (-9), 1e-6);
    CHECK (! parseScala ("bad", "", t, e)); CHECK (! parseScala ("x\n2\n-3/2\n2/1\n", "", t, e)); CHECK (! parseScala ("x\n5\n3/2\n", "", t, e)); CHECK (! e.empty());
}
TEST (dsp, sequencer_timing_is_sample_accurate)
{
    std::vector<double> p (static_cast<size_t> (kNumParams)); const auto& t = ParamTable::get(); for (int i = 0; i < kNumParams; ++i) p[size_t (i)] = t[i].def; p[QOn] = 1; p[QClock] = 1; p[QTrig] = 0; p[QBpm] = 120; p[QDiv] = 9; p[QLen] = 4;
    PatternData pat; auto collect = [&] (int block) { Sequencer s; s.prepare (48000); std::vector<std::pair<int, SeqEvent>> ev; int now = 0; while (now < 96000) { s.beginBlock (p.data(), {}, 120, false); int left = block; while (left > 0) { int u = s.samplesUntilEvent (left); if (u == 0) { SeqEvent e; while (s.popEvent (e, pat)) ev.push_back ({ now, e }); u = std::max (1, s.samplesUntilEvent (left)); } s.advance (u); now += u; left -= u; } } return ev; };
    const auto a = collect (64), b = collect (977); int k = 0; for (const auto& [at, e] : a) if (e.on) { CHECK_MSG (std::abs (at - k * 6000) <= 1, std::to_string (at)); ++k; } CHECK (k == 16); size_t bn = std::min (a.size(), b.size()); for (size_t i = 0; i < bn; ++i) { CHECK (std::abs (a[i].first - b[i].first) <= 1); CHECK (a[i].second.on == b[i].second.on); }
    p[QSwing] = .5; int second = -1; for (const auto& [at, e] : collect (64)) if (e.on && at > 0) { second = at; break; } NEAR (second, 6000 * 1.33, 2); p[QSwing] = 0;
    pat.steps[0].ratchet = 3; k = 0; for (const auto& [at, e] : collect (64)) if (e.on && at < 6000) { NEAR (at, 2000 * k, 1); ++k; } CHECK (k == 3); pat.steps[0].ratchet = 1;
    int on = 0, off = 0; for (const auto& [at, e] : collect (64)) { (void) at; (e.on ? on : off)++; } CHECK (on - off <= 1);
    for (size_t i = 0; i < 4; ++i) pat.steps[i].note = int (i); auto order = [&] { std::string r; for (const auto& [at, e] : collect (64)) { (void) at; if (e.on && r.size() < 8) r += char ('0' + e.note - 60); } return r; }; CHECK (order() == "01230123"); p[QDir] = 1; CHECK (order() == "32103210"); p[QDir] = 2; CHECK (order() == "01232101"); p[QDir] = 3; const auto r1 = order(); CHECK (r1 == order());
    p[QDir] = 0; p[QProb] = 0; CHECK (collect (64).empty());
}
TEST (dsp, euclidean_and_generative)
{
    std::string s; for (int i = 0; i < 8; ++i) s += euclid (i, 3, 8, 0) ? 'x' : '.'; CHECK_MSG (s == "x..x..x.", s); for (int n = 1; n <= 32; ++n) for (int p = 0; p <= n; ++p) { int c = 0; for (int i = 0; i < n; ++i) c += euclid (i, p, n, 3); CHECK (c == p); }
    std::vector<double> p (static_cast<size_t> (kNumParams)); const auto& t = ParamTable::get(); for (int i = 0; i < kNumParams; ++i) p[size_t (i)] = t[i].def; p[QOn] = p[QGenOn] = 1; p[QClock] = 1; p[QTrig] = 0; p[QScale] = 9; p[QRoot] = 2; p[QGenEvo] = 1; p[QGenRep] = 0; p[QGenVar] = 1; p[QGenDens] = .8;
    auto notes = [&] { Sequencer q; q.prepare (48000); PatternData pat; std::vector<int> v; for (int now = 0; now < 48000 * 30;) { q.beginBlock (p.data(), {}, 120, false); SeqEvent e; while (q.popEvent (e, pat)) if (e.on) v.push_back (e.note); const int u = std::max (1, q.samplesUntilEvent (512)); q.advance (u); now += u; } return v; };
    const auto a = notes(), b = notes(); CHECK (a == b); CHECK (a.size() > 40); for (int n : a) { CHECK (n >= 55 && n <= 79); CHECK (scaleMask (9) >> ((n - 2) % 12) & 1); } CHECK (std::set<int> (a.begin(), a.end()).size() > 4); p[QGenSeed] = 43; CHECK (notes() != a);
}
TEST (dsp, effects_are_bounded_and_safe)
{
    const auto& t = ParamTable::get(); Rng r (4); static constexpr int on[8] { FltOn, SatOn, FldOn, DstOn, GdlOn, SdlOn, RevOn, ResOn };
    for (int u = 0; u < 9; ++u) for (double sr : { 44100.0, 192000.0 })
    {
        EffectsRack fx; fx.prepare (sr); std::vector<double> p (static_cast<size_t> (kNumParams)); for (int i = 0; i < kNumParams; ++i) p[size_t (i)] = t[i].def; for (int k = 0; k < 8; ++k) p[size_t (on[k])] = u == 8 || k == u; std::vector<double> l (64), q (64); double pk = 0;
        for (int b = 0; b < 3000; ++b) { if (b % 100 == 0) { for (int i = FltType; i <= ResMix; ++i) if (t[i].scope == ModScope::Global || t[i].kind == ParamKind::Choice) p[size_t (i)] = t[i].fromNorm (r.uni()); p[FxFb] = .9 * r.uni(); p[FxRouting] = b / 100 % 3; p[OsFx] = b / 100 % 3; } for (size_t i = 0; i < 64; ++i) { l[i] = .4 * r.bi(); q[i] = .4 * r.bi(); } fx.process (l.data(), q.data(), 64, p.data(), 120); CHECK (finite (l) && finite (q)); pk = std::max ({ pk, peak (l), peak (q) }); } CHECK_MSG (pk < 25, std::to_string (u) + " peak " + std::to_string (pk));
    }
    // Reverb decays, and freeze holds
    for (int frz : { 0, 1 }) { EffectsRack fx; fx.prepare (48000); std::vector<double> p (static_cast<size_t> (kNumParams)); for (int i = 0; i < kNumParams; ++i) p[size_t (i)] = t[i].def; p[RevDecay] = .6; p[RevMix] = 1; std::vector<double> l (64), q (64); double early = 0, late = 0; for (int b = 0; b < 3000; ++b) { if (b == 300) p[RevFreeze] = frz; for (size_t i = 0; i < 64; ++i) l[i] = q[i] = b < 300 ? .3 * r.bi() : 0; fx.process (l.data(), q.data(), 64, p.data(), 120); if (b >= 400 && b < 500) early += rms (l); if (b >= 2900) late += rms (l); } if (frz) CHECK_MSG (late > early * .7 && late < early * 1.3, std::to_string (late / early)); else CHECK (late < early * .01); }
}
TEST (dsp, oversampling_reduces_aliasing)
{
    auto alias = [] (int os) { Saturator s; s.prepare (48000); std::vector<double> p (static_cast<size_t> (kNumParams)); const auto& t = ParamTable::get(); for (int i = 0; i < kNumParams; ++i) p[size_t (i)] = t[i].def; p[SatDrive] = 1; p[SatTone] = 1; p[SatBias] = 0; p[OsFx] = os; std::vector<double> l (8192), r (8192); const double f = 301.0 * 48000 / 4096; for (size_t i = 0; i < 8192; ++i) l[i] = r[i] = .8 * std::sin (kTwoPi * f * double (i) / 48000); for (size_t i = 0; i < 8192; i += 64) s.process (&l[i], &r[i], 64, p.data(), 120);
        RealFft ft (4096); std::vector<double> re (2049), im (2049), w (4096); ft.forward (&l[4096], re.data(), im.data(), w.data()); double a = 0; for (int k = 1; k < 1700; ++k) if (k % 301 != 0) a += re[size_t (k)] * re[size_t (k)] + im[size_t (k)] * im[size_t (k)]; return 10 * std::log10 (a); }; CHECK (alias (1) < alias (0) - 6); CHECK (alias (2) < alias (0) - 14);
}
