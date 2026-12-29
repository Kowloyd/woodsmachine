#pragma once
#include "PresetManager.h"
#include "wwx/Synth.h"
#include <juce_audio_utils/juce_audio_utils.h>

/// Thin JUCE host adapter: parameters, buses, MIDI conversion and state. All sound comes from wwx::Synth.
class WoodwindsProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    WoodwindsProcessor();
    ~WoodwindsProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override { resetRequest.store (true); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;
    bool supportsDoublePrecisionProcessing() const override { return true; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override;
    int getNumPrograms() override { return 1; }          // presets live in the browser; hosts misbehave with 100+ programs
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- message-thread API used by the editor
    juce::RangedAudioParameter& parameter (int index) const { return *hostParams[size_t (index)]; }
    double value (int index) const { return double (raw[size_t (index)]->load()); }
    void setValue (int index, double natural);            ///< with host notification
    wwx::PresetData snapshot() const;
    void apply (const wwx::PresetData&);
    const wwx::ExtraState& extra() const { return extraState; }
    void editExtra (const std::function<void (wwx::ExtraState&)>&);
    wwx::Telemetry& telemetry() { return synth.telemetry(); }
    juce::MidiKeyboardState& keyboard() { return keyboardState; }
    PresetManager& presets() { return *presetManager; }

    // MIDI learn
    void beginLearn (int param) { learnTarget.store (param); }
    int learning() const { return learnTarget.load(); }
    int ccFor (int param) const; void clearCc (int param); void clearAllCc();
    int paramForCc (int cc) const { return ccMap[size_t (cc)].load(); }

    float editorScale = 1.0f;                             ///< GUI state, stored beside the DSP state
    int editorPage = 0;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    template <typename T> void render (juce::AudioBuffer<T>&, juce::MidiBuffer&);
    void timerCallback() override;

    wwx::Synth synth;
    juce::AudioProcessorValueTreeState state;
    std::vector<std::atomic<float>*> raw; std::vector<juce::RangedAudioParameter*> hostParams;
    wwx::ExtraState extraState; mutable juce::CriticalSection stateLock; // never taken on the audio thread
    std::unique_ptr<PresetManager> presetManager;
    juce::MidiKeyboardState keyboardState;
    juce::AudioBuffer<double> scratch; std::vector<wwx::MidiEvent> events;
    std::array<std::atomic<int>, 128> ccMap; std::atomic<int> learnTarget { -1 };
    std::array<std::atomic<float>, 128> ccValue; std::array<std::atomic<bool>, 128> ccDirty;
    std::atomic<bool> resetRequest { false };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WoodwindsProcessor)
};
