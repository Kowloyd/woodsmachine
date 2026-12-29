#include "Test.h"
#include <chrono>
#include <cstdlib>
#include <new>
static thread_local bool guardOn = false; static thread_local int guardHits = 0;
static void* take (std::size_t n) { if (guardOn) ++guardHits; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new (std::size_t n) { return take (n); }
void* operator new[] (std::size_t n) { return take (n); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

namespace test
{
static int failures = 0; static const char* current = "";
std::vector<Case>& cases() { static std::vector<Case> c; return c; }
void fail (const char* f, int l, const std::string& w) { ++failures; std::printf ("  FAIL %s (%s:%d) %s\n", current, f, l, w.c_str()); }
NoAlloc::NoAlloc() { guardHits = 0; guardOn = true; } NoAlloc::~NoAlloc() { guardOn = false; } int NoAlloc::count() { return guardHits; }

Rig::Rig (double s, int b) : block (b), sr (s) { for (auto& c : extra.curves) c.fill (0); synth.prepare (sr); }
void Rig::set (const char* id, double v) { const int i = wwx::ParamTable::get().indexOf (id); if (i < 0) fail ("Rig", 0, std::string ("unknown parameter ") + id); else synth.setParam (i, v); }
void Rig::set (const char* id, const char* c) { const auto& t = wwx::ParamTable::get(); const int i = t.indexOf (id); if (i >= 0) for (size_t k = 0; k < t[i].choices.size(); ++k) if (t[i].choices[k] == c) { synth.setParam (i, double (k)); return; } fail ("Rig", 0, std::string ("unknown choice ") + id + "=" + c); }
void Rig::load (const std::vector<double>& v, const wwx::ExtraState& e) { for (size_t i = 0; i < v.size(); ++i) synth.setParam (int (i), v[i]); extra = e; synth.extra().publish (e); }
void Rig::send (wwx::MidiType t, int d, double v, int o, int c) { pending.push_back ({ o, t, c, d, v }); }
void Rig::on (int n, double v, int o, int c) { send (wwx::MidiType::NoteOn, n, v, o, c); }
void Rig::off (int n, int o, int c) { send (wwx::MidiType::NoteOff, n, 0, o, c); }
Rendered Rig::run (double seconds)
{
    const size_t n = size_t (seconds * sr); Rendered r; r.sr = sr; r.l.assign (n, 0); r.r.assign (n, 0);
    if (captureEngines) for (auto& e : engine) for (auto& c : e) c.assign (n, 0);
    for (size_t p = 0; p < n; p += size_t (block))
    {
        const int m = int (std::min (size_t (block), n - p)); wwx::AudioIO io; io.main[0] = &r.l[p]; io.main[1] = &r.r[p]; io.samples = m;
        if (captureEngines) for (int e = 0; e < 4; ++e) for (int c = 0; c < 2; ++c) io.engine[e][c] = &engine[e][c][p];
        std::vector<wwx::MidiEvent> now; std::vector<wwx::MidiEvent> later; for (auto& e : pending) if (e.offset < m) now.push_back (e); else { e.offset -= m; later.push_back (e); } pending = later;
        synth.process (io, now.data(), int (now.size()), transport); if (transport.playing) transport.beat += m * transport.bpm / 60.0 / sr;
    }
    return r;
}
double rms (const std::vector<double>& x, size_t a, size_t b) { if (b == 0 || b > x.size()) b = x.size(); double s = 0; for (size_t i = a; i < b; ++i) s += x[i] * x[i]; return b > a ? std::sqrt (s / double (b - a)) : 0; }
double peak (const std::vector<double>& x, size_t a) { double p = 0; for (size_t i = a; i < x.size(); ++i) p = std::max (p, std::abs (x[i])); return p; }
bool finite (const std::vector<double>& x) { for (double v : x) if (! std::isfinite (v)) return false; return true; }
double centsError (const std::vector<double>& x, double sr, double f, size_t from, size_t len)
{
    auto ac = [&] (int lag) { double a = 0, b = 1e-30, c = 1e-30; for (size_t i = from; i < from + len; ++i) { a += x[i] * x[i + size_t (lag)]; b += x[i] * x[i]; c += x[i + size_t (lag)] * x[i + size_t (lag)]; } return a / std::sqrt (b * c); };
    // Use many periods so one-sample lag resolution is not the limit.
    const int periods = std::max (1, int (600.0 * f / sr)); const double t = sr / f * periods; const double range = 0.45 / periods; const int lo = int (t * (1 - std::min (range, .06))), hi = int (t * (1 + std::min (range, .06))) + 1;
    double best = -2; int at = lo; for (int k = lo; k <= hi; ++k) { const double v = ac (k); if (v > best) { best = v; at = k; } }
    if (best < 0.5) return 9999; const double a = ac (at - 1), c = ac (at + 1), d = 0.5 * (a - c) / (a - 2 * best + c - 1e-18); return 1200.0 * std::log2 (t / (at + d));
}
}
int main (int argc, char** argv)
{
    const std::string filter = argc > 1 ? argv[1] : ""; int run = 0;
    for (auto& c : test::cases())
    {
        if (! filter.empty() && filter != c.group && filter != c.name) continue;
        test::current = c.name; const int before = test::failures; const auto t = std::chrono::steady_clock::now(); 
        try { c.run(); } catch (const std::exception& e) { test::fail ("exception", 0, e.what()); }
        std::printf ("[%s] %-7s %s (%.0f ms)\n", test::failures == before ? " ok " : "FAIL", c.group, c.name, std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t).count()); std::fflush (stdout); ++run;
    }
    std::printf ("%d tests, %d failures\n", run, test::failures); return test::failures == 0 && run > 0 ? 0 : 1;
}
