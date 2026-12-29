#include "Controls.h"
using namespace juce; using namespace wwx;

String sectionOf (const std::string& id)
{
    auto has = [&] (std::initializer_list<const char*> l) { for (auto* s : l) if (id.rfind (s, 0) == 0) return true; return false; };
    if (has ({ "lfo", "env" })) return "LFO & Envelope"; if (has ({ "flt", "sat", "fld", "dst", "gdl", "sdl", "rev", "res", "fx" })) return "Effects"; if (has ({ "eng", "x", "fbTone" })) return "Engine Mix & Routing"; if (has ({ "tune", "voice", "uniDetune", "vf", "master" })) return "Voice & Filter";
    if (id[0] == 'q') return "Sequencer"; if (id[0] == 'p') return "Physical"; if (id[0] == 'a') return "Air"; if (id[0] == 's') return "Spectral"; if (id[0] == 'g' && id.size() > 1 && std::isdigit (static_cast<unsigned char> (id[1]))) return "Generators"; if (id.rfind ("mp", 0) == 0) return "Multiphonic Partials"; return "Experimental";
}
void showParameterMenu (WoodwindsProcessor& p, int param, Component& c)
{
    const auto& t = ParamTable::get(); const int cc = p.ccFor (param), dest = t.destinationFor (param); PopupMenu m; m.addSectionHeader (String (t[param].name));
    m.addItem (1, p.learning() == param ? "Waiting for a controller..." : "MIDI Learn"); if (cc >= 0) m.addItem (2, "Remove CC " + String (cc)); m.addItem (3, "Reset to default");
    if (dest > 0) { m.addSeparator(); PopupMenu src; for (int s = 1; s < kNumSources; ++s) src.addItem (100 + s, String (modSourceNames()[size_t (s)])); m.addSubMenu ("Modulate with", src); for (int i = 0; i < kNumMatrix; ++i) if (int (p.value (mat (i, xDst))) == dest && int (p.value (mat (i, xSrc))) > 0) m.addItem (10 + i, "Remove " + String (modSourceNames()[size_t (p.value (mat (i, xSrc)))]) + " (" + String (roundToInt (p.value (mat (i, xAmt)) * 100)) + "%)"); }
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (c), [&p, param, dest] (int r)
    {
        if (r == 1) p.beginLearn (param); else if (r == 2) p.clearCc (param); else if (r == 3) p.setValue (param, ParamTable::get()[param].def); else if (r >= 10 && r < 42) p.setValue (mat (r - 10, xSrc), 0);
        else if (r > 100) for (int i = 0; i < kNumMatrix; ++i) if (int (p.value (mat (i, xSrc))) == 0) { p.setValue (mat (i, xDst), dest); p.setValue (mat (i, xAmt), 0.3); p.setValue (mat (i, xOn), 1); p.setValue (mat (i, xSrc), r - 100); break; }
    });
}
String shortName (int param, const String& context) { String n (ParamTable::get()[param].name); for (const auto& w : StringArray::fromTokens (context, " ", "")) if (w.length() > 2) n = n.replace (w + " ", "", true); return n; }

Knob::Knob (WoodwindsProcessor& p, int i, String l, Colour accent) : ParamControl (p, i), label (l.isEmpty() ? String (ParamTable::get()[i].name) : l), attach (p.parameter (i), dial)
{
    dial.setSliderStyle (Slider::RotaryHorizontalVerticalDrag); dial.setTextBoxStyle (Slider::NoTextBox, false, 0, 0); dial.setColour (Slider::rotarySliderFillColourId, accent); dial.setDoubleClickReturnValue (true, ParamTable::get()[i].def); dial.setTitle (String (ParamTable::get()[i].name)); dial.setTooltip (String (ParamTable::get()[i].name));
    dial.menu = [this] { showParameterMenu (proc, param, dial); }; dial.hover = [this] { repaint(); }; addAndMakeVisible (dial);
}
void Knob::mouseDown (const MouseEvent& e) { if (e.mods.isPopupMenu()) showParameterMenu (proc, param, dial); }
void Knob::resized() { auto r = getLocalBounds(); r.removeFromBottom (narrow ? 11 : 14); const int d = jmin (r.getWidth(), r.getHeight(), 58); dial.setBounds (r.withSizeKeepingCentre (d, d)); }
void Knob::paint (Graphics& g)
{
    // The label shows the value while the knob is touched.
    const bool live = dial.isMouseOverOrDragging(); g.setFont (Style::font (narrow ? 9.5f : 10.8f)); g.setColour (proc.learning() == param ? Style::engine (3) : (live ? Style::amber : labelColour)); g.drawFittedText (live ? proc.parameter (param).getCurrentValueAsText() : label, getLocalBounds().removeFromBottom (narrow ? 11 : 14), Justification::centred, 1, 0.7f);
    if (proc.ccFor (param) >= 0) { g.setColour (Style::amber); g.fillEllipse (float (dial.getRight() - 5), float (dial.getY()), 4, 4); }
}
Bar::Bar (WoodwindsProcessor& p, int i, bool v, Colour a) : ParamControl (p, i), attach (p.parameter (i), s) { s.setSliderStyle (v ? Slider::LinearVertical : Slider::LinearHorizontal); s.setTextBoxStyle (Slider::NoTextBox, false, 0, 0); s.setColour (Slider::rotarySliderFillColourId, a); s.setDoubleClickReturnValue (true, ParamTable::get()[i].def); s.setPopupDisplayEnabled (true, true, nullptr); s.setTitle (String (ParamTable::get()[i].name)); s.setSliderSnapsToMousePosition (false); addAndMakeVisible (s); }

void Choice::Box::showPopup()
{
    if (! grouped) { ComboBox::showPopup(); return; }
    // 248 destinations are unusable as one list: group them by section.
    PopupMenu m; m.addItem (1, "None"); const auto& t = ParamTable::get(); const auto& d = t.destinations(); std::vector<std::pair<String, PopupMenu>> subs;
    for (size_t i = 1; i < d.size(); ++i) { const auto s = sectionOf (t[d[i]].id); auto it = std::find_if (subs.begin(), subs.end(), [&] (const auto& x) { return x.first == s; }); if (it == subs.end()) { subs.push_back ({ s, {} }); it = subs.end() - 1; } it->second.addItem (int (i) + 1, String (t[d[i]].name), true, getSelectedId() == int (i) + 1); }
    for (auto& s : subs) m.addSubMenu (s.first, s.second);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (*this), [safe = Component::SafePointer<Box> (this)] (int r) { if (safe != nullptr) { safe->hidePopup(); if (r > 0) safe->setSelectedId (r); } });
}
Choice::Choice (WoodwindsProcessor& p, int i, String l) : ParamControl (p, i), label (l)
{
    const auto& t = ParamTable::get()[i]; int id = 1; for (const auto& c : t.choices) box.addItem (String (c), id++); box.grouped = t.choices.size() > 60; box.setTitle (String (t.name)); box.setTooltip (String (t.name)); box.setScrollWheelEnabled (false); attach = std::make_unique<ComboBoxParameterAttachment> (p.parameter (i), box); addAndMakeVisible (box);
}
void Choice::resized() { auto r = getLocalBounds(); if (label.isNotEmpty()) { r.removeFromBottom (18); const int h = jmin (24, r.getHeight()); r = Rectangle<int> (r.getX() + 2, r.getBottom() - h - jmax (0, (r.getHeight() - h) / 4), r.getWidth() - 4, h); } box.setBounds (r); }
void Choice::paint (Graphics& g) { if (label.isEmpty()) return; g.setFont (Style::font (10.8f)); g.setColour (Style::dim); g.drawFittedText (label, getLocalBounds().removeFromBottom (14), Justification::centred, 1, 0.75f); }
Toggle::Toggle (WoodwindsProcessor& p, int i, String l, Colour a) : ParamControl (p, i), attach (p.parameter (i), b) { b.setButtonText (l.isEmpty() ? String (ParamTable::get()[i].name) : l); b.setColour (ToggleButton::tickColourId, a); b.setTitle (String (ParamTable::get()[i].name)); addAndMakeVisible (b); }

std::unique_ptr<ParamControl> makeControl (WoodwindsProcessor& p, int i, const String& l, Colour a)
{ switch (ParamTable::get()[i].kind) { case ParamKind::Choice: return std::make_unique<Choice> (p, i, l); case ParamKind::Bool: return std::make_unique<Toggle> (p, i, l, a); default: return std::make_unique<Knob> (p, i, l, a); } }

Panel& Panel::add (std::initializer_list<int> ps) { for (int i : ps) add (i, shortName (i, title)); return *this; }
Panel& Panel::add (int i, const String& l) { auto c = makeControl (proc, i, l, accent); addAndMakeVisible (*c); controls.add (c.release()); return *this; }
void Panel::paint (Graphics& g) { Style::drawPanel (g, getLocalBounds().toFloat().reduced (1), title); }
void Panel::resized()
{
    if (controls.isEmpty()) return; std::vector<std::pair<int, int>> at; int col = 0, row = 0; for (auto* c : controls) { const int w = jmin (cols, c->preferredCells()); if (col + w > cols) { col = 0; ++row; } at.push_back ({ col, row }); col += w; if (col >= cols) { col = 0; ++row; } }
    const int rows = col == 0 ? row : row + 1; const auto b = body(); const float cw = float (b.getWidth()) / float (cols), rh = jmin (84.f, float (b.getHeight()) / float (jmax (1, rows))); const float top = b.getY() + (b.getHeight() - rh * rows) * 0.5f;
    for (int i = 0; i < controls.size(); ++i) { auto* c = controls[i]; Rectangle<float> r (b.getX() + at[size_t (i)].first * cw, top + at[size_t (i)].second * rh, cw * jmin (cols, c->preferredCells()), rh); r = r.reduced (2, 1.5f); if (dynamic_cast<Toggle*> (c) != nullptr) r = r.withSizeKeepingCentre (r.getWidth(), 20); c->setBounds (r.toNearestInt()); }
}
