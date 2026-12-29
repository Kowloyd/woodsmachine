#include "Style.h"
using namespace juce;
Style::Style()
{
    setColour (ResizableWindow::backgroundColourId, base); setColour (Label::textColourId, text); setColour (Slider::textBoxTextColourId, dim); setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack); setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack); setColour (Slider::textBoxHighlightColourId, amberDim);
    setColour (ComboBox::textColourId, text); setColour (ComboBox::backgroundColourId, black); setColour (ComboBox::outlineColourId, line); setColour (ComboBox::arrowColourId, amber); setColour (PopupMenu::backgroundColourId, Colour (0xff202327)); setColour (PopupMenu::textColourId, text); setColour (PopupMenu::highlightedBackgroundColourId, amberDim); setColour (PopupMenu::highlightedTextColourId, Colours::white); setColour (PopupMenu::headerTextColourId, amber);
    setColour (TextEditor::backgroundColourId, black); setColour (TextEditor::textColourId, text); setColour (TextEditor::outlineColourId, line); setColour (TextEditor::focusedOutlineColourId, amber); setColour (TextEditor::highlightColourId, amberDim); setColour (ListBox::backgroundColourId, black); setColour (ScrollBar::thumbColourId, Colour (0xff4a4f55)); setColour (TextButton::textColourOffId, text); setColour (TextButton::textColourOnId, Colours::black);
    setColour (AlertWindow::backgroundColourId, panel); setColour (AlertWindow::textColourId, text); setColour (AlertWindow::outlineColourId, amberDim); setColour (TooltipWindow::backgroundColourId, black); setColour (TooltipWindow::textColourId, text); setColour (TooltipWindow::outlineColourId, amberDim); setColour (CaretComponent::caretColourId, amber);
}
Image Style::brushed (int w, int h)
{
    static HashMap<int64, Image> cache; const int64 key = int64 (w) << 32 | h; if (cache.contains (key)) return cache[key]; if (cache.size() > 24) cache.clear();
    Image img (Image::RGB, jmax (1, w), jmax (1, h), true); Random r (7); { const Image::BitmapData d (img, Image::BitmapData::writeOnly); for (int y = 0; y < img.getHeight(); ++y) { const float row = 0.5f + 0.5f * r.nextFloat(), sheen = 0.33f + 0.13f * std::sin (float (y) / float (h) * 3.0f); float n = 0; for (int x = 0; x < img.getWidth(); ++x) { n = 0.94f * n + 0.06f * (r.nextFloat() - 0.5f); const float v = jlimit (0.f, 1.f, sheen + 0.035f * (row - 0.5f) + 0.35f * n); d.setPixelColour (x, y, Colour::fromFloatRGBA (v * 0.97f, v * 0.99f, v * 1.03f, 1)); } } }
    cache.set (key, img); return img;
}
void Style::drawPanel (Graphics& g, Rectangle<float> r, const String& title)
{
    g.setColour (line); g.fillRoundedRectangle (r, 5); auto in = r.reduced (1.2f); g.setGradientFill (ColourGradient (panelHi, in.getX(), in.getY(), panel, in.getX(), in.getY() + 60, false)); g.fillRoundedRectangle (in, 4); g.setColour (Colours::white.withAlpha (0.05f)); g.drawLine (in.getX() + 4, in.getY() + 0.8f, in.getRight() - 4, in.getY() + 0.8f, 1);
    if (title.isNotEmpty())
    {
        auto t = in.removeFromTop (19); g.setColour (black.withAlpha (0.55f)); g.fillRoundedRectangle (t.reduced (3, 2), 2.5f); g.setColour (amber.withAlpha (0.9f)); g.setFont (font (11, true)); g.drawText (title.toUpperCase(), t.reduced (11, 0), Justification::centredLeft);
        const auto c = Point<float> (t.getRight() - 10, t.getCentreY()); g.setColour (metal.withAlpha (0.45f)); g.fillEllipse (Rectangle<float> (6, 6).withCentre (c)); g.setColour (black); g.drawLine (c.x - 2, c.y - 1.4f, c.x + 2, c.y + 1.4f, 1); // panel screw
    }
}
void Style::drawScreen (Graphics& g, Rectangle<float> r) { g.setColour (Colour (0xff0b0c0d)); g.fillRoundedRectangle (r, 3); g.setColour (Colours::white.withAlpha (0.07f)); g.drawRoundedRectangle (r.reduced (0.5f), 3, 1); }

void Style::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    const auto area = Rectangle<int> (x, y, w, h).toFloat(); const float d = jmin (area.getWidth(), area.getHeight()) - 3, r = d / 2; const auto c = area.getCentre(); const float ang = a0 + pos * (a1 - a0); const bool en = s.isEnabled();
    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0; const float zero = bipolar ? a0 + float (s.valueToProportionOfLength (0)) * (a1 - a0) : a0;
    Path track; track.addCentredArc (c.x, c.y, r - 1.5f, r - 1.5f, 0, a0, a1, true); g.setColour (black); g.strokePath (track, PathStrokeType (3.4f, PathStrokeType::curved, PathStrokeType::rounded));
    Path val; val.addCentredArc (c.x, c.y, r - 1.5f, r - 1.5f, 0, jmin (zero, ang), jmax (zero, ang), true); const auto accent = s.findColour (Slider::rotarySliderFillColourId); g.setColour (en ? accent : dim); g.strokePath (val, PathStrokeType (2.3f, PathStrokeType::curved, PathStrokeType::rounded));
    const auto k = Rectangle<float> (d - 9, d - 9).withCentre (c); g.setColour (Colours::black.withAlpha (0.45f)); g.fillEllipse (k.translated (0, 1.6f)); g.setGradientFill (ColourGradient (Colour (0xff3b3f44), k.getX(), k.getY(), Colour (0xff141517), k.getX(), k.getBottom(), false)); g.fillEllipse (k); g.setColour (Colour (0xff1a1b1e)); g.fillEllipse (k.reduced (d * 0.09f)); g.setColour (Colours::white.withAlpha (0.08f)); g.drawEllipse (k.reduced (0.6f), 1);
    const float kr = k.getWidth() / 2; g.setColour (en ? accent.brighter (0.3f) : dim); g.drawLine ({ c.getPointOnCircumference (kr * 0.35f, ang), c.getPointOnCircumference (kr * 0.9f, ang) }, jmax (1.6f, d * 0.05f));
    if (s.isMouseOverOrDragging()) { g.setColour (accent.withAlpha (0.12f)); g.fillEllipse (k); }
}
void Style::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle st, Slider& s)
{
    auto r = Rectangle<int> (x, y, w, h).toFloat(); const auto accent = s.findColour (Slider::rotarySliderFillColourId); const bool vert = st == Slider::LinearBarVertical || st == Slider::LinearVertical; auto b = vert ? r.withSizeKeepingCentre (jmin (r.getWidth(), 14.f), r.getHeight()) : r.withSizeKeepingCentre (r.getWidth(), jmin (r.getHeight(), 14.f));
    g.setColour (black); g.fillRoundedRectangle (b, 2.5f); const bool bi = s.getMinimum() < 0; b = b.reduced (1.5f);
    if (vert) { const float zero = bi ? b.getCentreY() : b.getBottom(), p = jlimit (b.getY(), b.getBottom(), pos); g.setColour (accent.withAlpha (0.8f)); g.fillRect (b.getX(), jmin (zero, p), b.getWidth(), jmax (1.f, std::abs (zero - p))); }
    else { const float zero = bi ? b.getCentreX() : b.getX(), p = jlimit (b.getX(), b.getRight(), pos); g.setColour (accent.withAlpha (0.8f)); g.fillRect (jmin (zero, p), b.getY(), jmax (1.f, std::abs (zero - p)), b.getHeight()); if (bi) { g.setColour (dim.withAlpha (0.5f)); g.fillRect (zero - 0.5f, b.getY(), 1.f, b.getHeight()); } }
}
void Style::drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat(); const float d = jmin (13.f, r.getHeight() - 2); auto led = r.removeFromLeft (d + 5).withSizeKeepingCentre (d, d); const auto accent = b.findColour (ToggleButton::tickColourId); g.setColour (black); g.fillRoundedRectangle (led, 3);
    if (b.getToggleState()) { g.setColour (accent.withAlpha (0.25f)); g.fillRoundedRectangle (led.expanded (1.5f), 4); g.setColour (accent); g.fillRoundedRectangle (led.reduced (2.6f), 2); } else { g.setColour (amberDim.withAlpha (0.45f)); g.fillRoundedRectangle (led.reduced (2.6f), 2); }
    g.setColour (over ? Colours::white : (b.getToggleState() ? text : dim)); g.setFont (font (jmin (12.f, b.getHeight() * 0.7f))); g.drawFittedText (b.getButtonText(), r.toNearestInt(), Justification::centredLeft, 1, 0.75f);
}
void Style::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.8f); const bool on = b.getToggleState(); g.setGradientFill (on ? ColourGradient (amber, 0, 0, amber.darker (0.35f), 0, r.getBottom(), false) : ColourGradient (Colour (down ? 0xff1c1e21 : 0xff3a3e44), 0, 0, Colour (0xff202226), 0, r.getBottom(), false)); g.fillRoundedRectangle (r, 3); g.setColour (over ? amber.withAlpha (0.7f) : line); g.drawRoundedRectangle (r, 3, 1);
}
void Style::drawButtonText (Graphics& g, TextButton& b, bool, bool) { g.setFont (getTextButtonFont (b, b.getHeight())); g.setColour (b.getToggleState() ? Colours::black : (b.isEnabled() ? text : dim.withAlpha (0.5f))); g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (3, 0), Justification::centred, 1, 0.8f); }
void Style::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& b)
{
    auto r = Rectangle<int> (w, h).toFloat().reduced (0.5f); g.setColour (black); g.fillRoundedRectangle (r, 3); g.setColour (b.isMouseOver (true) ? amber.withAlpha (0.6f) : Colours::white.withAlpha (0.07f)); g.drawRoundedRectangle (r, 3, 1);
    const float cx = float (w) - 8, cy = float (h) / 2; Path p; p.addTriangle (cx - 3.2f, cy - 1.8f, cx + 3.2f, cy - 1.8f, cx, cy + 2.4f); g.setColour (amber); g.fillPath (p);
}
void Style::positionComboBoxText (ComboBox& b, Label& l) { l.setBounds (3, 0, b.getWidth() - 16, b.getHeight()); l.setFont (getComboBoxFont (b)); l.setMinimumHorizontalScale (0.75f); }
