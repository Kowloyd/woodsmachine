#pragma once
#include "Controls.h"
class PresetBrowser final : public juce::Component, private juce::ListBoxModel, private juce::ChangeListener
{
public:
    explicit PresetBrowser (WoodwindsProcessor&); ~PresetBrowser() override; void paint (juce::Graphics&) override; void resized() override;
private:
    int getNumRows() override { return int (rows.size()); } void paintListBoxItem (int, juce::Graphics&, int, int, bool) override; void listBoxItemClicked (int, const juce::MouseEvent&) override; void returnKeyPressed (int) override; juce::String getNameForRow (int) override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override { filter(); } void filter(); void ask (const juce::String& title, const juce::String& initial, std::function<void (juce::String)>); void saveAs(); void report (const juce::Result&);
    WoodwindsProcessor& proc; juce::ListBox list; juce::TextEditor search; juce::ComboBox category; juce::ToggleButton favourites { "Favorites" }; juce::OwnedArray<juce::TextButton> buttons; juce::Slider morph; juce::TextButton morphA { "Set A" }, morphB { "Set B" }, random { "Randomize" }, randomAll { "Random All" }; juce::Slider amount; std::vector<int> rows; std::unique_ptr<juce::FileChooser> chooser; std::unique_ptr<juce::AlertWindow> dialog;
};
