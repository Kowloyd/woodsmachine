#include "PresetText.h"
#include <cstdlib>
#include <sstream>
namespace wwx
{
void resetPreset (PresetData& p)
{
    const auto& t = ParamTable::get(); p.values.resize (size_t (kNumParams)); for (int i = 0; i < kNumParams; ++i) p.values[size_t (i)] = t[i].def;
    p.extra = {};
    for (auto& c : p.extra.curves) for (size_t i = 0; i < c.size(); ++i) c[i] = float (std::sin (kTwoPi * double (i) / double (c.size())));
}

namespace
{
std::string squash (std::string_view s) { std::string r; for (char c : s) if (std::isalnum (static_cast<unsigned char> (c)) || c == '&' || c == '#' || c == '.' || c == '/') r += char (std::tolower (static_cast<unsigned char> (c))); return r; }
bool number (const std::string& s, double& v) { char* end = nullptr; v = std::strtod (s.c_str(), &end); return end != s.c_str() && *end == 0; }
std::vector<std::string> split (const std::string& s, char d) { std::vector<std::string> v; std::stringstream in (s); std::string t; while (std::getline (in, t, d)) v.push_back (t); return v; }
int choice (const Choices& c, const std::string& s) { const auto q = squash (s); for (size_t i = 0; i < c.size(); ++i) if (squash (c[i]) == q) return int (i); return -1; }
}

bool parsePreset (std::string_view recipe, PresetData& out, std::string& error)
{
    resetPreset (out); const auto& table = ParamTable::get(); int slot = 0;
    std::istringstream in { std::string (recipe) }; std::string tok;
    auto fail = [&] (const std::string& m) { error = out.name + ": " + m; return false; };
    while (in >> tok)
    {
        if (tok.rfind ("mod:", 0) == 0) // mod:source>dest=amount[/bi][/inv][/exp|log|s|step][/smoothN]
        {
            const auto gt = tok.find ('>'), eq = tok.find ('='); if (gt == std::string::npos || eq == std::string::npos || slot >= kNumMatrix) return fail ("bad modulation " + tok);
            std::string from = tok.substr (4, gt - 4); if (from.rfind ("rnd", 0) == 0) from = "random" + from.substr (3); else if (from.rfind ("sh", 0) == 0) from = "s&h" + from.substr (2);
            const int src = choice (modSourceNames(), from), dst = table.destinationFor (table.indexOf (tok.substr (gt + 1, eq - gt - 1)));
            const auto parts = split (tok.substr (eq + 1), '/'); double amt = 0;
            if (src <= 0 || dst <= 0 || parts.empty() || ! number (parts[0], amt)) return fail ("bad modulation " + tok);
            double* m = &out.values[size_t (mat (slot++, xOn))]; m[xSrc] = src; m[xDst] = dst; m[xAmt] = clamp (amt, -1, 1);
            for (size_t i = 1; i < parts.size(); ++i)
            {
                const auto& o = parts[i];
                if (o == "bi") m[xPol] = 1; else if (o == "inv") m[xPol] = 2; else if (o == "exp") m[xCurve] = 1; else if (o == "log") m[xCurve] = 2; else if (o == "s") m[xCurve] = 3; else if (o == "step") m[xCurve] = 4;
                else if (o.rfind ("smooth", 0) == 0 && number (o.substr (6), m[xSmooth])) {} else return fail ("bad option " + o);
            }
            continue;
        }
        const auto colon = tok.find (':');
        if (colon != std::string::npos)
        {
            const auto key = tok.substr (0, colon); const auto items = split (tok.substr (colon + 1), ','); auto& st = out.extra.pattern.steps;
            for (size_t i = 0; i < 32 && ! items.empty(); ++i)
            {
                const auto& x = items[i % items.size()]; double v = 0; const bool ok = number (x, v);
                if (key == "seq") { st[i].on = ok; if (ok) st[i].note = std::clamp (int (v), -36, 36); }
                else if (! ok && key != "lock") return fail ("bad list " + tok);
                else if (key == "vel") st[i].vel = float (clamp (v, 0, 1)); else if (key == "gate") st[i].gate = float (clamp (v, .02, 4)); else if (key == "prob") st[i].prob = float (clamp (v, 0, 1)); else if (key == "rat") st[i].ratchet = std::clamp (int (v), 1, 8);
                else if (key.size() == 5 && key.rfind ("lane", 0) == 0 && key[4] >= '1' && key[4] <= '4') st[i].lane[size_t (key[4] - '1')] = float (clamp (v, -1, 1));
                else if (key == "lock") { if (x == "-") continue; const auto f = split (x, '@'); double lv = 0; const int d = table.destinationFor (table.indexOf (f[0])); if (f.size() != 2 || d <= 0 || ! number (f[1], lv)) return fail ("bad lock " + x); st[i].lockDest = d; st[i].lockValue = float (clamp (lv, 0, 1)); }
                else if (key.size() == 6 && key.rfind ("curve", 0) == 0 && key[5] >= '1' && key[5] <= '4') { const double p = double (i) * double (items.size()) / 32.0; const size_t a = size_t (p); double b = 0; number (items[a % items.size()], v); number (items[(a + 1) % items.size()], b); out.extra.curves[size_t (key[5] - '1')][i] = float (clamp (lerp (v, b, p - double (a)), -1, 1)); }
                else return fail ("unknown list " + key);
            }
            continue;
        }
        const auto eq = tok.find ('='); if (eq == std::string::npos) return fail ("bad token " + tok);
        const int p = table.indexOf (tok.substr (0, eq)); if (p < 0) return fail ("unknown parameter " + tok);
        const auto& info = table[p]; const auto text = tok.substr (eq + 1); double v = 0;
        if (info.kind == ParamKind::Choice) { const int c = choice (info.choices, text); if (c >= 0) v = c; else if (! number (text, v)) return fail ("unknown choice " + tok); }
        else if (! number (text, v)) return fail ("bad value " + tok);
        if (v < info.min - 1e-9 || v > info.max + 1e-9) return fail ("out of range " + tok);
        out.values[size_t (p)] = v;
    }
    error.clear(); return true;
}
}
