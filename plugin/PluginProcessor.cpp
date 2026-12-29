#include "PluginProcessor.h"
#include "StateIO.h"
#include "gui/PluginEditor.h"
using namespace wwx;

juce::AudioProcessorValueTreeState::ParameterLayout WoodwindsProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout; const auto& table = ParamTable::get();
    for (int i = 0; i < table.size(); ++i)
    {
        const auto& t = table[i]; const juce::ParameterID id { juce::String (t.id), 1 }; const juce::String name (t.name);
        switch (t.kind)
        {
            case ParamKind::Bool: layout.add (std::make_unique<juce::AudioParameterBool> (id, name, t.def > 0.5)); break;
            case ParamKind::Int: layout.add (std::make_unique<juce::AudioParameterInt> (id, name, int (t.min), int (t.max), int (t.def))); break;
            case ParamKind::Choice: { juce::StringArray c; for (const auto& s : t.choices) c.add (juce::String (s)); layout.add (std::make_unique<juce::AudioParameterChoice> (id, name, c, int (t.def))); break; }
            default:
            {
                juce::NormalisableRange<float> r (float (t.min), float (t.max));
                if (t.kind == ParamKind::Log)
                    r = { float (t.min), float (t.max), [] (float lo, float hi, float n) { return lo * std::exp (n * std::log (hi / lo)); }, [] (float lo, float hi, float v) { return std::log (juce::jmax (v, lo) / lo) / std::log (hi / lo); }, [] (float lo, float hi, float v) { return juce::jlimit (lo, hi, v); } };
                const juce::String unit (t.unit); const double span = t.max - t.min; const bool pct = t.unit.empty() && t.max <= 1.0;
                auto text = [unit, span, pct] (float v, int) { if (pct) return juce::String (juce::roundToInt (v * 100)) + "%"; const float a = std::abs (v); const int d = a >= 100 || span > 500 ? (a < 10 && span <= 20000 && a > 0 ? 1 : 0) : (a >= 10 ? 1 : 2); return juce::String (v, d) + (unit.isEmpty() ? "" : " " + unit); };
                auto parse = [pct] (const juce::String& s) { const float v = s.retainCharacters ("-0123456789.").getFloatValue(); return pct ? v * 0.01f : v; };
                layout.add (std::make_unique<juce::AudioParameterFloat> (id, name, r, float (t.def), juce::AudioParameterFloatAttributes().withStringFromValueFunction (text).withValueFromStringFunction (parse)));
            }
        }
    }
    return layout;
}

WoodwindsProcessor::WoodwindsProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Main", juce::AudioChannelSet::stereo(), true).withOutput ("Physical", juce::AudioChannelSet::stereo(), false).withOutput ("Air", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("Spectral", juce::AudioChannelSet::stereo(), false).withOutput ("Experimental", juce::AudioChannelSet::stereo(), false)),
      state (*this, nullptr, "WWX", createLayout())
{
    const auto& table = ParamTable::get();
    for (int i = 0; i < table.size(); ++i) { const juce::String id (table[i].id); raw.push_back (state.getRawParameterValue (id)); hostParams.push_back (state.getParameter (id)); jassert (raw.back() != nullptr); }
    PresetData d; resetPreset (d); extraState = d.extra; synth.extra().publish (extraState);
    for (auto& c : ccMap) c.store (-1); for (auto& c : ccDirty) c.store (false); for (auto& c : ccValue) c.store (0);
    events.reserve (4096); presetManager = std::make_unique<PresetManager> (*this);
    startTimerHz (30);
}
WoodwindsProcessor::~WoodwindsProcessor() { stopTimer(); }

void WoodwindsProcessor::prepareToPlay (double sr, int block)
{
    scratch.setSize (10, juce::jmax (block, 64), false, true, false);
    for (int i = 0; i < kNumParams; ++i) synth.setParam (i, value (i));
    synth.prepare (sr); setLatencySamples (synth.latency());
}

double WoodwindsProcessor::getTailLengthSeconds() const { return juce::jlimit (1.0, 60.0, value (env (0, eR)) * 0.001 + (value (RevOn) > 0.5 ? value (RevDecay) : 0.0) + 1.0); }

bool WoodwindsProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto main = l.getMainOutputChannelSet(); if (main != juce::AudioChannelSet::mono() && main != juce::AudioChannelSet::stereo()) return false;
    for (int i = 1; i < l.outputBuses.size(); ++i) { const auto& b = l.outputBuses.getReference (i); if (! b.isDisabled() && b != juce::AudioChannelSet::stereo()) return false; }
    return l.inputBuses.isEmpty() || l.getMainInputChannelSet().isDisabled();
}

void WoodwindsProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m) { render (b, m); }
void WoodwindsProcessor::processBlock (juce::AudioBuffer<double>& b, juce::MidiBuffer& m) { render (b, m); }

template <typename T> void WoodwindsProcessor::render (juce::AudioBuffer<T>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals; const int total = buffer.getNumSamples(); if (total <= 0) return;
    if (resetRequest.exchange (false)) synth.reset();
    keyboardState.processNextMidiBuffer (midi, 0, total, true);
    for (int i = 0; i < kNumParams; ++i) synth.setParam (i, double (raw[size_t (i)]->load (std::memory_order_relaxed)));

    events.clear();
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage(); if (events.size() >= events.capacity()) break; // 4096 events per block; the vector never grows here
        MidiEvent e; e.offset = juce::jlimit (0, total - 1, meta.samplePosition); e.channel = juce::jmax (0, m.getChannel() - 1);
        if (m.isNoteOn()) { e.type = MidiType::NoteOn; e.data1 = m.getNoteNumber(); e.value = m.getFloatVelocity(); }
        else if (m.isNoteOff()) { e.type = MidiType::NoteOff; e.data1 = m.getNoteNumber(); }
        else if (m.isPitchWheel()) { e.type = MidiType::PitchBend; const int w = m.getPitchWheelValue() - 8192; e.value = w >= 0 ? w / 8191.0 : w / 8192.0; }
        else if (m.isChannelPressure()) { e.type = MidiType::ChannelPressure; e.value = m.getChannelPressureValue() / 127.0; }
        else if (m.isAftertouch()) { e.type = MidiType::PolyPressure; e.data1 = m.getNoteNumber(); e.value = m.getAfterTouchValue() / 127.0; }
        else if (m.isController())
        {
            e.type = MidiType::Controller; e.data1 = m.getControllerNumber(); e.value = m.getControllerValue() / 127.0; const auto cc = size_t (e.data1);
            if (const int t = learnTarget.load (std::memory_order_relaxed); t >= 0 && e.data1 < 120 && e.data1 != 64) { for (auto& x : ccMap) if (x.load() == t) x.store (-1); ccMap[cc].store (t); learnTarget.store (-1); }
            if (ccMap[cc].load (std::memory_order_relaxed) >= 0) { ccValue[cc].store (float (e.value)); ccDirty[cc].store (true); } // host notification happens on the message thread
        }
        else if (m.isMidiClock()) e.type = MidiType::Clock;
        else if (m.isMidiStart()) e.type = MidiType::Start;
        else if (m.isMidiContinue()) e.type = MidiType::Continue;
        else if (m.isMidiStop()) e.type = MidiType::Stop;
        else continue;
        events.push_back (e);
    }
    midi.clear();

    Transport tr;
    if (auto* ph = getPlayHead()) if (const auto pos = ph->getPosition()) { tr.bpm = pos->getBpm().orFallback (120.0); tr.playing = pos->getIsPlaying(); tr.valid = pos->getBpm().hasValue(); if (const auto b = pos->getPpqPosition()) tr.beat = *b; else tr.playing = false; }

    // Hosts may exceed the announced block size; work through it in chunks instead of reallocating.
    const int chunk = scratch.getNumSamples(); size_t ev = 0;
    for (int pos = 0; pos < total; pos += chunk)
    {
        const int n = juce::jmin (chunk, total - pos); const size_t first = ev;
        while (ev < events.size() && (events[ev].offset < pos + n)) { events[ev].offset -= pos; ++ev; }
        AudioIO io; io.samples = n; io.main[0] = scratch.getWritePointer (0); io.main[1] = scratch.getWritePointer (1);
        for (int e = 0; e < 4; ++e) if (auto* bus = getBus (false, e + 1); bus != nullptr && bus->isEnabled()) for (int c = 0; c < 2; ++c) io.engine[e][c] = scratch.getWritePointer (2 + e * 2 + c);
        synth.process (io, events.data() + first, int (ev - first), tr); tr.beat += n * tr.bpm / 60.0 / getSampleRate();

        auto main = getBusBuffer (buffer, false, 0); const double* l = io.main[0]; const double* r = io.main[1];
        if (main.getNumChannels() >= 2) { auto* a = main.getWritePointer (0, pos); auto* b = main.getWritePointer (1, pos); for (int i = 0; i < n; ++i) { a[i] = T (l[i]); b[i] = T (r[i]); } }
        else if (main.getNumChannels() == 1) { auto* a = main.getWritePointer (0, pos); for (int i = 0; i < n; ++i) a[i] = T (0.5 * (l[i] + r[i])); }
        for (int e = 0; e < 4; ++e) if (io.engine[e][0] != nullptr) { auto b = getBusBuffer (buffer, false, e + 1); for (int c = 0; c < b.getNumChannels(); ++c) { auto* d = b.getWritePointer (c, pos); const double* s = io.engine[e][juce::jmin (c, 1)]; for (int i = 0; i < n; ++i) d[i] = T (s[i]); } }
    }
}

void WoodwindsProcessor::timerCallback()
{
    const int lat = Synth::latencyFor (value (EngCOn), value (SLatComp), value (SFft)); if (lat != getLatencySamples()) setLatencySamples (lat);
    for (size_t cc = 0; cc < 128; ++cc) if (ccDirty[cc].exchange (false)) if (const int p = ccMap[cc].load(); p >= 0) { auto& h = parameter (p); h.beginChangeGesture(); h.setValueNotifyingHost (ccValue[cc].load()); h.endChangeGesture(); }
}

void WoodwindsProcessor::setValue (int i, double v) { auto& p = parameter (i); const float n = p.convertTo0to1 (float (v)); if (std::abs (n - p.getValue()) > 1.0e-7f) p.setValueNotifyingHost (n); }
PresetData WoodwindsProcessor::snapshot() const { PresetData d; d.values.resize (size_t (kNumParams)); for (int i = 0; i < kNumParams; ++i) d.values[size_t (i)] = value (i); const juce::ScopedLock l (stateLock); d.extra = extraState; return d; }
void WoodwindsProcessor::apply (const PresetData& d) { { const juce::ScopedLock l (stateLock); extraState = d.extra; synth.extra().publish (extraState); } for (int i = 0; i < kNumParams; ++i) setValue (i, d.values[size_t (i)]); }
void WoodwindsProcessor::editExtra (const std::function<void (ExtraState&)>& f) { const juce::ScopedLock l (stateLock); f (extraState); synth.extra().publish (extraState); }

int WoodwindsProcessor::ccFor (int p) const { for (int i = 0; i < 128; ++i) if (ccMap[size_t (i)].load() == p) return i; return -1; }
void WoodwindsProcessor::clearCc (int p) { for (auto& c : ccMap) if (c.load() == p) c.store (-1); }
void WoodwindsProcessor::clearAllCc() { for (auto& c : ccMap) c.store (-1); learnTarget.store (-1); }

void WoodwindsProcessor::getStateInformation (juce::MemoryBlock& out)
{
    auto d = snapshot(); d.name = presetManager->currentName().toStdString(); d.category = presetManager->currentCategory().toStdString(); auto v = io::toVar (d); auto* o = v.getDynamicObject();
    auto cc = std::make_unique<juce::DynamicObject>(); for (int i = 0; i < 128; ++i) if (const int p = ccMap[size_t (i)].load(); p >= 0) cc->setProperty (juce::String (i), juce::String (ParamTable::get()[p].id)); o->setProperty ("midiLearn", cc.release());
    auto gui = std::make_unique<juce::DynamicObject>(); gui->setProperty ("scale", editorScale); gui->setProperty ("page", editorPage); o->setProperty ("gui", gui.release());
    const auto s = juce::JSON::toString (v, true); out.replaceAll (s.toRawUTF8(), s.getNumBytesAsUTF8());
}
void WoodwindsProcessor::setStateInformation (const void* data, int size)
{
    const auto v = juce::JSON::parse (juce::String::fromUTF8 (static_cast<const char*> (data), size)); PresetData d; juce::String error; if (! io::fromVar (v, d, error)) return; // damaged state: keep the current sound
    apply (d); presetManager->setCurrent (juce::String (d.name), juce::String (d.category));
    for (auto& c : ccMap) c.store (-1); if (auto* o = v["midiLearn"].getDynamicObject()) for (const auto& p : o->getProperties()) { const int cc = p.name.toString().getIntValue(); if (cc >= 0 && cc < 128) ccMap[size_t (cc)].store (ParamTable::get().indexOf (p.value.toString().toStdString())); }
    if (v["gui"].isObject()) { editorScale = juce::jlimit (0.5f, 1.5f, float (v["gui"]["scale"])); editorPage = juce::jlimit (0, 8, int (v["gui"]["page"])); }
}

juce::AudioProcessorEditor* WoodwindsProcessor::createEditor() { return new WoodwindsEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new WoodwindsProcessor(); }
