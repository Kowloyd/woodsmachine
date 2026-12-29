#pragma once
#include "Controls.h"
#include "Displays.h"
class WoodwindsEditor final : public juce::AudioProcessorEditor, private juce::ChangeListener, private juce::Timer
{
public:
    static constexpr int kWidth = 1200, kHeight = 820, kPages = 9;
    explicit WoodwindsEditor (WoodwindsProcessor&); ~WoodwindsEditor() override;
    void paint (juce::Graphics&) override; void resized() override;
    void showPage (int); int page() const { return proc.editorPage; } void setScale (float); ///< 0.5 .. 1.5
private:
    /// Fixed 1200 x 820 canvas; the editor scales it as a whole.
    struct Canvas : juce::Component { explicit Canvas (WoodwindsEditor& e) : ed (e) {} void paint (juce::Graphics&) override; WoodwindsEditor& ed; };
    void changeListenerCallback (juce::ChangeBroadcaster*) override; void timerCallback() override; void updateName();
    WoodwindsProcessor& proc; Style style; Canvas canvas { *this }; juce::OwnedArray<juce::TextButton> tabs; std::array<std::unique_ptr<juce::Component>, kPages> pages; juce::TextButton prev { "<" }, next { ">" }, name, randomPage, undo { "Undo" }; Meter meter; Knob volume; juce::TooltipWindow tips { this, 700 }; int voices = -1; juce::ComponentBoundsConstrainer limits;
};
/// Page factory (Pages.cpp). Pages are built on first use.
std::unique_ptr<juce::Component> createPage (int index, WoodwindsProcessor&, WoodwindsEditor&);
