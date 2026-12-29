#pragma once
#include "Controls.h"
/// Direct editor for the 32 steps: notes, velocity, gate, probability, ratchet, four lanes and parameter locks.
class SequencerGrid final : public juce::Component, private juce::Timer, public juce::SettableTooltipClient
{
public:
    explicit SequencerGrid (WoodwindsProcessor& p) : proc (p) { startTimerHz (30); setTitle ("Step grid"); }
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void randomise(); void clear(); void copyFirstHalf();
private:
    enum Row { On, Note, Vel, Gate, Prob, Ratchet, Lane1, Lane2, Lane3, Lane4, Lock, kRows };
    static constexpr int gutter = 74; juce::Rectangle<int> rowArea (int) const; int rowAt (int y) const; int stepAt (int x) const; void edit (const juce::MouseEvent&, bool down); void lockMenu (int step); void timerCallback() override; double get (const wwx::Step&, int row) const; void put (wwx::Step&, int row, double) const;
    WoodwindsProcessor& proc; int dragRow = -1, hover = -1, hoverRow = -1, play = -1, len = 0; bool paintOn = false; double key = 0;
};
