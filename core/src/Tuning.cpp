#include "wwx/Tuning.h"
#include <cstdlib>
#include <sstream>
namespace wwx
{
namespace
{
constexpr double kC4 = 261.6255653005986;
TuningTable fromCents (const double* cents, int n, double period, int refNote, double refHz) noexcept
{
    TuningTable t {};
    for (int i = 0; i < 128; ++i)
    {
        const int d = i - refNote, oct = int (std::floor (double (d) / n)), k = d - oct * n;
        t[size_t (i)] = clamp (refHz * std::exp2 ((oct * period + cents[k]) / 1200.0), 1.0, 24000.0);
    }
    return t;
}
}

TuningTable builtInTuning (int s) noexcept
{
    static constexpr double just[12] { 0, 111.731, 203.910, 315.641, 386.314, 498.045, 590.224, 701.955, 813.686, 884.359, 1017.596, 1088.269 };
    static constexpr double pyth[12] { 0, 113.685, 203.910, 294.135, 407.820, 498.045, 611.730, 701.955, 815.640, 905.865, 996.090, 1109.775 };
    static constexpr double mean[12] { 0, 76.049, 193.157, 310.265, 386.314, 503.422, 579.471, 696.578, 772.627, 889.735, 1006.843, 1082.892 };
    static constexpr double werck[12] { 0, 90.225, 192.180, 294.135, 390.225, 498.045, 588.270, 696.090, 792.180, 888.270, 996.090, 1092.180 };
    static constexpr double bp[13] { 0, 133.238, 301.847, 435.084, 582.512, 736.931, 884.359, 1017.596, 1165.024, 1319.443, 1466.871, 1600.108, 1768.717 };
    double eq[31];
    auto equal = [&] (int n) { for (int i = 0; i < n; ++i) eq[i] = 1200.0 * i / n; return fromCents (eq, n, 1200.0, 60, kC4); };
    switch (s)
    {
        case 1: return fromCents (just, 12, 1200, 60, kC4);
        case 2: return fromCents (pyth, 12, 1200, 60, kC4);
        case 3: return fromCents (mean, 12, 1200, 60, kC4);
        case 4: return fromCents (werck, 12, 1200, 60, kC4);
        case 5: return equal (19);
        case 6: return equal (24);
        case 7: return equal (31);
        case 8: return fromCents (bp, 13, 1901.955, 60, kC4);
        case 9: { double h[12]; static constexpr double r[12] { 16, 17, 18, 19, 20, 21, 22, 24, 26, 27, 28, 30 }; for (int i = 0; i < 12; ++i) h[i] = 1200.0 * std::log2 (r[i] / 16.0); return fromCents (h, 12, 1200, 60, kC4); }
        default: { TuningTable t; for (int i = 0; i < 128; ++i) t[size_t (i)] = 440.0 * std::exp2 ((i - 69) / 12.0); return t; }
    }
}

bool parseScala (std::string_view scl, std::string_view kbm, TuningTable& out, std::string& error)
{
    auto lines = [] (std::string_view text)
    {
        std::vector<std::string> v; std::istringstream in { std::string (text) }; std::string l;
        while (std::getline (in, l)) { if (! l.empty() && l.back() == '\r') l.pop_back(); if (l.empty() || l[0] != '!') v.push_back (l); }
        return v;
    };
    const auto s = lines (scl);
    if (s.size() < 3) { error = "Scala file is too short"; return false; }
    const int n = std::atoi (s[1].c_str());
    if (n < 1 || n > 1024 || int (s.size()) < n + 2) { error = "Invalid note count"; return false; }
    std::vector<double> cents { 0.0 };
    for (int i = 0; i < n; ++i)
    {
        std::istringstream in (s[size_t (i + 2)]); std::string tok; in >> tok; double c = 0;
        if (tok.find ('.') != std::string::npos) c = std::strtod (tok.c_str(), nullptr);
        else
        {
            const auto slash = tok.find ('/'); const double num = std::strtod (tok.c_str(), nullptr), den = slash == std::string::npos ? 1.0 : std::strtod (tok.c_str() + slash + 1, nullptr);
            if (num <= 0 || den <= 0) { error = "Invalid pitch: " + tok; return false; }
            c = 1200.0 * std::log2 (num / den);
        }
        if (! std::isfinite (c)) { error = "Invalid pitch: " + tok; return false; }
        cents.push_back (c);
    }
    const double period = cents.back(); cents.pop_back();
    int middle = 60, refNote = 60, mapSize = 0, octDeg = n; double refHz = kC4; std::vector<int> map;
    if (! kbm.empty())
    {
        const auto k = lines (kbm);
        if (k.size() < 7) { error = "Keyboard map is too short"; return false; }
        mapSize = std::atoi (k[0].c_str()); middle = std::atoi (k[3].c_str()); refNote = std::atoi (k[4].c_str()); refHz = std::strtod (k[5].c_str(), nullptr); octDeg = std::atoi (k[6].c_str());
        if (mapSize < 0 || mapSize > 128 || refHz <= 0 || refNote < 0 || refNote > 127) { error = "Invalid keyboard map"; return false; }
        for (int i = 0; i < mapSize; ++i) map.push_back (size_t (7 + i) < k.size() && k[size_t (7 + i)].find ('x') == std::string::npos ? std::atoi (k[size_t (7 + i)].c_str()) : -1);
        if (octDeg <= 0) octDeg = n;
    }
    auto centsOf = [&] (int note)
    {
        const int d = note - middle; int degree = d, octs = 0;
        if (mapSize > 0) { octs = int (std::floor (double (d) / mapSize)); int i = d - octs * mapSize; while (i > 0 && map[size_t (i)] < 0) --i; degree = std::max (0, map[size_t (i)]) + octs * octDeg; }
        const int o = int (std::floor (double (degree) / n)); return o * period + cents[size_t (degree - o * n)];
    };
    const double ref = centsOf (refNote);
    for (int i = 0; i < 128; ++i) out[size_t (i)] = clamp (refHz * std::exp2 ((centsOf (i) - ref) / 1200.0), 1.0, 24000.0);
    error.clear(); return true;
}

double noteFrequency (const TuningTable& t, double n) noexcept
{
    const double c = clamp (n, 0.0, 127.0); const int i = std::min (126, int (c));
    const double f = t[size_t (i)] * std::pow (t[size_t (i + 1)] / t[size_t (i)], c - i);
    return n == c ? f : f * semis (n - c);
}
}
