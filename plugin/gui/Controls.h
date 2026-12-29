// Parameter-bound widgets. Every control is created from a registry index, so none can exist without a DSP parameter.
#pragma once
#include "../PluginProcessor.h"
#include "Style.h"

/// Right-click menu shared by all controls: MIDI learn, reset, current modulation.
void showParameterMenu (WoodwindsProcessor&, int param, juce::Component&);

class ParamControl : public juce::Component
{
public:
    ParamControl (WoodwindsProcessor& p, int i) : proc (p), param (i) { setTitle (juce::String (wwx::ParamTable::get()[i].name)); }
    virtual int preferredCells() const { return 1; }
    int index() const { return param; }
protected:
    WoodwindsProcessor& proc; int param;
};

class Knob final : public ParamControl
{
public:
    Knob (WoodwindsProcessor&, int param, juce::String label = {}, juce::Colour accent = Style::amber);
    void resized() override; void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override;
    void compact (bool c) { narrow = c; resized(); }
    juce::Colour labelColour = Style::dim;
private:
    struct Dial : juce::Slider { std::function<void()> menu; std::function<void()> hover; void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) { menu(); return; } Slider::mouseDown (e); } void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Slider::mouseDrag (e); } void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Slider::mouseUp (e); } void mouseEnter (const juce::MouseEvent& e) override { Slider::mouseEnter (e); hover(); } void mouseExit (const juce::MouseEvent& e) override { Slider::mouseExit (e); hover(); } void valueChanged() override { if (hover) hover(); } };
    Dial dial; juce::String label; bool narrow = false; juce::SliderParameterAttachment attach;
};

class Bar final : public ParamControl ///< linear slider
{ public: Bar (WoodwindsProcessor&, int param, bool vertical = false, juce::Colour accent = Style::amber); void resized() override { s.setBounds (getLocalBounds()); } private: juce::Slider s; juce::SliderParameterAttachment attach; };

class Choice final : public ParamControl
{ public: Choice (WoodwindsProcessor&, int param, juce::String label = {}); void resized() override; void paint (juce::Graphics&) override; int preferredCells() const override { return 2; }
  private: struct Box : juce::ComboBox { bool grouped = false; void showPopup() override; }; Box box; juce::String label; std::unique_ptr<juce::ComboBoxParameterAttachment> attach; };

class Toggle final : public ParamControl
{ public: Toggle (WoodwindsProcessor&, int param, juce::String label = {}, juce::Colour accent = Style::amber); void resized() override { b.setBounds (getLocalBounds()); } juce::ToggleButton& button() { return b; }
  private: juce::ToggleButton b; juce::ButtonParameterAttachment attach; };

/// Titled frame that lays its controls out on a grid (choices take two columns, switches sit in half-height cells).
class Panel : public juce::Component
{
public:
    Panel (WoodwindsProcessor& p, juce::String t, juce::Colour a = Style::amber) : proc (p), title (std::move (t)), accent (a) {}
    Panel& add (std::initializer_list<int> params); Panel& add (int param, const juce::String& label);
    Panel& columns (int c) { cols = c; return *this; }
    void paint (juce::Graphics&) override; void resized() override;
    juce::Rectangle<int> body() const { return getLocalBounds().withTrimmedTop (22).reduced (7, 4); }
protected:
    WoodwindsProcessor& proc; juce::String title; juce::Colour accent; int cols = 4; juce::OwnedArray<ParamControl> controls;
};
/// Makes the widget that suits a parameter's type.
std::unique_ptr<ParamControl> makeControl (WoodwindsProcessor&, int param, const juce::String& label, juce::Colour accent);
juce::String shortName (int param, const juce::String& context);
juce::String sectionOf (const std::string& id);
