#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
/// Industrial hardware look: anthracite panels, brushed aluminium, matte black controls, amber indicators.
class Style final : public juce::LookAndFeel_V4
{
public:
    static inline const juce::Colour base { 0xff1b1d20 }, panel { 0xff25282c }, panelHi { 0xff2e3237 }, line { 0xff0e0f11 }, text { 0xffd3d6d9 }, dim { 0xff8d9399 }, amber { 0xffffa726 }, amberDim { 0xff6b4715 }, black { 0xff121315 }, metal { 0xff9da2a8 };
    static juce::Colour engine (int e) { static const juce::Colour c[4] { juce::Colour (0xffffa726), juce::Colour (0xff8fc7d9), juce::Colour (0xffb39ddb), juce::Colour (0xffe57359) }; return c[e & 3]; }
    Style();
    static juce::Font font (float size, bool bold = false) { return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)); }
    static void drawPanel (juce::Graphics&, juce::Rectangle<float>, const juce::String& title);
    static void drawScreen (juce::Graphics&, juce::Rectangle<float>);
    /// Brushed aluminium texture, rendered once per size.
    static juce::Image brushed (int w, int h);

    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox& b) override { return font (juce::jmin (12.5f, float (b.getHeight()) * 0.62f)); }
    juce::Font getPopupMenuFont() override { return font (13.5f); }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return font (juce::jmin (12.5f, float (h) * 0.58f), true); }
};
