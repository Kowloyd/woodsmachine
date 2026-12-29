// Live displays. All read telemetry or parameters; none draws invented data.
#pragma once
#include "Controls.h"
class Meter final : public juce::Component, private juce::Timer
{ public: Meter (WoodwindsProcessor& p, int engineIndex, bool vertical = false) : proc (p), eng (engineIndex), vert (vertical) { startTimerHz (30); } void paint (juce::Graphics&) override; private: void timerCallback() override; WoodwindsProcessor& proc; int eng; bool vert; float a = 0, b = 0; };
class SpectrumView final : public juce::Component, private juce::Timer ///< scrolling spectrogram above the live FFT curve
{ public: explicit SpectrumView (WoodwindsProcessor&); void paint (juce::Graphics&) override; private: void timerCallback() override; WoodwindsProcessor& proc; juce::Image scroll; std::uint32_t seen = 0; int column = 0, idle = 0; std::array<float, wwx::SpectrumTap::kBands> level {}; };
class BoreView final : public juce::Component, private juce::Timer ///< bore profile from the instrument table and geometry controls
{ public: explicit BoreView (WoodwindsProcessor& p) : proc (p) { startTimerHz (12); } void paint (juce::Graphics&) override; private: void timerCallback() override; WoodwindsProcessor& proc; double key = -1; };
class RoutingView final : public juce::Component, private juce::Timer
{ public: explicit RoutingView (WoodwindsProcessor& p) : proc (p) { startTimerHz (12); } void paint (juce::Graphics&) override; private: void timerCallback() override { repaint(); } WoodwindsProcessor& proc; };
class LfoView final : public juce::Component, private juce::Timer ///< waveform; editable by dragging when "Custom" is selected
{ public: LfoView (WoodwindsProcessor& p, int i) : proc (p), idx (i) { startTimerHz (15); } void setIndex (int i) { idx = i; repaint(); } void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent& e) override { draw (e, true); } void mouseDrag (const juce::MouseEvent& e) override { draw (e, false); } private: void draw (const juce::MouseEvent&, bool); void timerCallback() override { repaint(); } WoodwindsProcessor& proc; int idx; int last = -1; };
class EnvView final : public juce::Component, private juce::Timer
{ public: EnvView (WoodwindsProcessor& p, int i) : proc (p), idx (i) { startTimerHz (15); } void setIndex (int i) { idx = i; repaint(); } void paint (juce::Graphics&) override; private: void timerCallback() override { repaint(); } WoodwindsProcessor& proc; int idx; };
class ModLines final : public juce::Component, private juce::Timer ///< active connections; brightness follows the live source value
{ public: explicit ModLines (WoodwindsProcessor& p) : proc (p) { startTimerHz (20); } void paint (juce::Graphics&) override; private: void timerCallback() override { repaint(); } WoodwindsProcessor& proc; };
