// Minimal test harness: no dependency, deterministic, prints one line per failure.
#pragma once
#include "wwx/Synth.h"
#include <cstdio>
#include <functional>
#include <string>
namespace test
{
struct Case { const char* group; const char* name; std::function<void()> run; };
std::vector<Case>& cases();
struct Reg { Reg (const char* g, const char* n, std::function<void()> f) { cases().push_back ({ g, n, std::move (f) }); } };
void fail (const char* file, int line, const std::string& what);
/// While alive, any heap allocation on this thread counts as a failure.
struct NoAlloc { NoAlloc(); ~NoAlloc(); static int count(); };

struct Rendered { std::vector<double> l, r; double sr = 48000; };
struct Rig
{
    explicit Rig (double sr = 48000, int block = 256); wwx::Synth synth; int block; double sr; wwx::Transport transport; std::vector<wwx::MidiEvent> pending; wwx::ExtraState extra;
    std::vector<double> engine[4][2]; bool captureEngines = false;
    void set (const char* id, double v); void set (const char* id, const char* choice); void load (const std::vector<double>& values, const wwx::ExtraState&);
    void on (int note, double vel = .8, int offset = 0, int ch = 0); void off (int note, int offset = 0, int ch = 0); void send (wwx::MidiType, int d, double v, int offset = 0, int ch = 0);
    Rendered run (double seconds);
};
double rms (const std::vector<double>&, size_t from = 0, size_t to = 0); double peak (const std::vector<double>&, size_t from = 0); bool finite (const std::vector<double>&);
/// Strongest-partial-independent pitch estimate near `expected` (normalised autocorrelation with parabolic refinement), in cents of error.
double centsError (const std::vector<double>&, double sr, double expected, size_t from, size_t len);
}
#define TEST(group, name) static void name(); static test::Reg reg_##name (#group, #name, name); static void name()
#define CHECK(c) do { if (! (c)) test::fail (__FILE__, __LINE__, #c); } while (0)
#define CHECK_MSG(c, m) do { if (! (c)) test::fail (__FILE__, __LINE__, std::string (#c) + "  " + (m)); } while (0)
#define NEAR(a, b, tol) do { const double x_ = (a), y_ = (b); if (! (std::abs (x_ - y_) <= (tol))) test::fail (__FILE__, __LINE__, std::string (#a " ~ " #b "  got ") + std::to_string (x_) + " vs " + std::to_string (y_)); } while (0)
