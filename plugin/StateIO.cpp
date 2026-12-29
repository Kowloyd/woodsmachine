#include "StateIO.h"
namespace wwx::io
{
using juce::var; using juce::String;

var toVar (const PresetData& p)
{
    const auto& table = ParamTable::get();
    auto root = std::make_unique<juce::DynamicObject>(); root->setProperty ("format", "woodwinds-experimental-preset"); root->setProperty ("version", kFormatVersion); root->setProperty ("name", String (p.name)); root->setProperty ("category", String (p.category));
    auto params = std::make_unique<juce::DynamicObject>();
    for (int i = 0; i < table.size(); ++i)
    {
        const auto& t = table[i]; const double v = p.values[size_t (i)];
        const bool destination = i >= kMat0 && (i - kMat0) % kMatStride == xDst; // stored as the target's parameter id
        if (destination) { const auto& d = table.destinations(); const int k = juce::jlimit (0, int (d.size()) - 1, int (v)); params->setProperty (String (t.id), k == 0 ? String ("None") : String (table[d[size_t (k)]].id)); continue; }
        // Choices are stored by name: reordering or extending a list never changes an old preset.
        if (t.kind == ParamKind::Choice) params->setProperty (String (t.id), String (t.choices[size_t (juce::jlimit (0, int (t.choices.size()) - 1, int (v)))]));
        else params->setProperty (String (t.id), v);
    }
    root->setProperty ("params", params.release());
    juce::Array<var> steps; const auto& dests = table.destinations();
    for (const auto& s : p.extra.pattern.steps)
    {
        auto o = std::make_unique<juce::DynamicObject>(); o->setProperty ("on", s.on); o->setProperty ("note", s.note); o->setProperty ("vel", s.vel); o->setProperty ("gate", s.gate); o->setProperty ("prob", s.prob); o->setProperty ("ratchet", s.ratchet);
        juce::Array<var> lanes; for (float l : s.lane) lanes.add (l); o->setProperty ("lanes", lanes);
        if (s.lockDest > 0) { o->setProperty ("lock", String (table[dests[size_t (s.lockDest)]].id)); o->setProperty ("lockValue", s.lockValue); }
        steps.add (o.release());
    }
    root->setProperty ("steps", steps);
    juce::Array<var> curves; for (const auto& c : p.extra.curves) { juce::Array<var> a; for (float v : c) a.add (v); curves.add (a); } root->setProperty ("lfoCurves", curves);
    juce::Array<var> tun; for (double f : p.extra.customTuning) tun.add (f); root->setProperty ("customTuning", tun);
    return root.release();
}

bool fromVar (const var& v, PresetData& out, String& error)
{
    if (! v.isObject() || v["format"].toString() != "woodwinds-experimental-preset") { error = "This is not a Woodwinds Experimental preset."; return false; }
    if (int (v["version"]) < 1) { error = "The preset has no valid version number."; return false; }
    const auto num = [] (const var& x, double def, double lo, double hi) { if (x.isVoid() || x.isObject() || x.isArray()) return def; const double d = double (x); return std::isfinite (d) ? clamp (d, lo, hi) : def; };
    const auto& table = ParamTable::get(); PresetData p; resetPreset (p); p.name = v["name"].toString().toStdString(); p.category = v["category"].toString().toStdString();
    const var params = v["params"];
    for (int i = 0; i < table.size(); ++i)
    {
        const auto& t = table[i]; const var x = params[juce::Identifier (String (t.id))]; if (x.isVoid()) continue; double value = t.def;
        const bool destination = i >= kMat0 && (i - kMat0) % kMatStride == xDst;
        if (destination && x.isString()) value = table.destinationFor (table.indexOf (x.toString().toStdString()));
        else if (t.kind == ParamKind::Choice && x.isString()) { const auto s = x.toString().toStdString(); for (size_t k = 0; k < t.choices.size(); ++k) if (t.choices[k] == s) value = double (k); }
        else value = num (x, t.def, t.min, t.max); // version 1 stored choices as indices; still accepted
        p.values[size_t (i)] = t.kind == ParamKind::Linear || t.kind == ParamKind::Log ? value : std::round (value);
    }
    if (const auto* steps = v["steps"].getArray())
        for (int i = 0; i < juce::jmin (32, steps->size()); ++i)
        {
            const var& s = steps->getReference (i); auto& d = p.extra.pattern.steps[size_t (i)]; d.on = s["on"].isVoid() || bool (s["on"]); d.note = int (num (s["note"], 0, -36, 36)); d.vel = float (num (s["vel"], .8, 0, 1)); d.gate = float (num (s["gate"], .6, .02, 4)); d.prob = float (num (s["prob"], 1, 0, 1)); d.ratchet = int (num (s["ratchet"], 1, 1, 8));
            if (const auto* l = s["lanes"].getArray()) for (int k = 0; k < juce::jmin (4, l->size()); ++k) d.lane[size_t (k)] = float (num (l->getReference (k), 0, -1, 1));
            if (s["lock"].isString()) { d.lockDest = table.destinationFor (table.indexOf (s["lock"].toString().toStdString())); d.lockValue = float (num (s["lockValue"], .5, 0, 1)); }
        }
    if (const auto* c = v["lfoCurves"].getArray()) for (int i = 0; i < juce::jmin (kNumLfo, c->size()); ++i) if (const auto* a = c->getReference (i).getArray()) for (int k = 0; k < juce::jmin (kCurvePoints, a->size()); ++k) p.extra.curves[size_t (i)][size_t (k)] = float (num (a->getReference (k), 0, -1, 1));
    if (const auto* t = v["customTuning"].getArray()) for (int i = 0; i < juce::jmin (128, t->size()); ++i) p.extra.customTuning[size_t (i)] = num (t->getReference (i), 440 * semis (i - 69), 1, 24000);
    out = std::move (p); error.clear(); return true;
}
}
