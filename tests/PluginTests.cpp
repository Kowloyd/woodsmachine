// In-process host tests: state, presets, buses, precision and every editor page. Optional argument: folder for page screenshots.
#include "PluginEditor.h"
#include "StateIO.h"
#include <cstdio>
#include <set>
using namespace juce;
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
static int failures = 0;
#define CHECK(c) do { if (! (c)) { ++failures; std::printf ("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)
struct Host : AudioPlayHead { Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm (128.0); p.setPpqPosition (beat); p.setIsPlaying (true); return p; } double beat = 0; };
static float play (WoodwindsProcessor& p, int note, int blocks, int size = 512) { AudioBuffer<float> b (p.getTotalNumOutputChannels(), size); float pk = 0; for (int i = 0; i < blocks; ++i) { MidiBuffer m; if (i == 0 && note >= 0) m.addEvent (MidiMessage::noteOn (1, note, 0.8f), 3); b.clear(); p.processBlock (b, m); pk = jmax (pk, b.getMagnitude (0, size)); } return pk; }
static void pump (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }
int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui; const auto tmp = File::createTempFile ("wwx"); tmp.createDirectory(); PresetManager::overrideUserFolder (tmp);
    {
        std::unique_ptr<AudioProcessor> base (createPluginFilter()); auto& p = dynamic_cast<WoodwindsProcessor&> (*base); Host host; p.setPlayHead (&host); std::printf ("parameters: %d\n", p.getParameters().size()); CHECK (p.getParameters().size() == wwx::kNumParams);
        p.setPlayConfigDetails (0, 2, 48000, 512); p.prepareToPlay (48000, 512); CHECK (play (p, 60, 60) > 0.02f); play (p, -1, 5, 1500); // larger than announced
        { AudioBuffer<double> b (2, 512); MidiBuffer m; p.setProcessingPrecision (AudioProcessor::doublePrecision); p.prepareToPlay (48000, 512); m.addEvent (MidiMessage::noteOn (1, 60, 0.8f), 0); double pk = 0; for (int i = 0; i < 40; ++i) { p.processBlock (b, m); m.clear(); pk = jmax (pk, double (b.getMagnitude (0, 512))); } CHECK (pk > 0.02); p.setProcessingPrecision (AudioProcessor::singlePrecision); }
        AudioProcessor::BusesLayout mono; mono.outputBuses = { AudioChannelSet::mono(), AudioChannelSet::disabled(), AudioChannelSet::disabled(), AudioChannelSet::disabled(), AudioChannelSet::disabled() }; CHECK (p.setBusesLayout (mono)); p.prepareToPlay (44100, 256); CHECK (play (p, 60, 80, 256) > 0.01f);
        AudioProcessor::BusesLayout all; for (int i = 0; i < 5; ++i) all.outputBuses.add (AudioChannelSet::stereo()); CHECK (p.setBusesLayout (all)); p.prepareToPlay (48000, 512); { AudioBuffer<float> b (10, 512); MidiBuffer m; m.addEvent (MidiMessage::noteOn (1, 60, 0.8f), 0); float a = 0; for (int i = 0; i < 60; ++i) { p.processBlock (b, m); m.clear(); a = jmax (a, b.getMagnitude (2, 0, 512)); } CHECK (a > 0.01f); }
        AudioProcessor::BusesLayout stereo; stereo.outputBuses = { AudioChannelSet::stereo(), AudioChannelSet::disabled(), AudioChannelSet::disabled(), AudioChannelSet::disabled(), AudioChannelSet::disabled() }; CHECK (p.setBusesLayout (stereo)); p.prepareToPlay (48000, 512);

        // Every factory preset survives a full session round trip.
        auto& pm = p.presets(); int factory = 0; for (const auto& e : pm.entries()) factory += ! e.isUser(); CHECK (factory >= 100); std::unique_ptr<AudioProcessor> other (createPluginFilter()); auto& q = dynamic_cast<WoodwindsProcessor&> (*other); q.prepareToPlay (48000, 512);
        for (int i = 0; i < factory; ++i) { CHECK (pm.load (i).wasOk()); MemoryBlock mb; p.getStateInformation (mb); q.setStateInformation (mb.getData(), int (mb.getSize())); const auto a = p.snapshot(), b = q.snapshot(); bool same = true; for (size_t k = 0; k < a.values.size(); ++k) same = same && std::abs (a.values[k] - b.values[k]) <= 1e-4 * (1 + std::abs (a.values[k])); for (size_t s = 0; s < 32; ++s) { const auto& x = a.extra.pattern.steps[s]; const auto& y = b.extra.pattern.steps[s]; same = same && x.on == y.on && x.note == y.note && x.ratchet == y.ratchet && x.lockDest == y.lockDest && std::abs (x.vel - y.vel) < 1e-5 && std::abs (x.lane[2] - y.lane[2]) < 1e-5; } if (! same) std::printf ("  round trip differs: %s\n", pm.currentName().toRawUTF8()); for (size_t k = 0; k < a.values.size(); ++k) if (std::abs (a.values[k] - b.values[k]) > 1e-4 * (1 + std::abs (a.values[k]))) std::printf ("    %s %f %f\n", wwx::ParamTable::get()[int (k)].id.c_str(), a.values[k], b.values[k]); CHECK (same); CHECK (! pm.modified()); CHECK (q.presets().currentName() == pm.currentName()); }
        // Damaged and foreign state must be ignored
        const auto before = q.snapshot().values; q.setStateInformation ("garbage", 7); MemoryBlock mb; p.getStateInformation (mb); q.setStateInformation (mb.getData(), int (mb.getSize() / 2)); CHECK (q.snapshot().values == before);
        // Version 1 files (choice indices, missing fields, unknown ids) still open
        { wwx::PresetData d; String e; CHECK (wwx::io::fromVar (JSON::parse (R"({"format":"woodwinds-experimental-preset","version":1,"name":"Old","params":{"pInst":4,"pBreath":0.5,"removedParam":3,"vfCut":999999}})"), d, e)); CHECK (d.values[wwx::PInst] == 4 && d.values[wwx::PBreath] == 0.5 && d.values[wwx::VfCut] == 20000 && d.values[wwx::PReson] == 0.5); CHECK (! wwx::io::fromVar (JSON::parse ("{}"), d, e)); }
        // User preset life cycle
        pm.load (3); p.setValue (wwx::PBreath, 0.33); CHECK (pm.modified()); CHECK (pm.saveAs ("My Test", "Hybrid", false).wasOk()); CHECK (pm.saveAs ("My Test", "Hybrid", false).failed()); CHECK (! pm.modified()); int u = pm.current(); CHECK (u >= factory && pm.entries()[size_t (u)].isUser()); pm.toggleFavourite (u); CHECK (pm.rename (u, "Renamed").wasOk()); u = pm.current(); CHECK (pm.entries()[size_t (u)].name == "Renamed" && pm.entries()[size_t (u)].favourite); p.setValue (wwx::PBreath, 0.9); CHECK (pm.load (u).wasOk()); CHECK (std::abs (p.value (wwx::PBreath) - 0.33) < 1e-4); CHECK (pm.rename (0, "x").failed() && pm.remove (0).failed());
        const auto ex = tmp.getChildFile ("out").getChildFile ("Exported.wwxpreset"); CHECK (pm.exportFile (ex).wasOk()); CHECK (pm.importFile (ex).wasOk()); CHECK (pm.currentName() == "Exported"); const auto bad = tmp.getChildFile ("bad.txt"); bad.replaceWithText ("{ nope"); CHECK (pm.importFile (bad).failed()); CHECK (pm.remove (pm.current()).wasOk());
        // Preset morph and randomise
        pm.load (0); pm.captureMorph (0); const double a0 = p.value (wwx::PBreath); pm.load (6); pm.captureMorph (1); const double b0 = p.value (wwx::PBreath); pm.morph (0.5); CHECK (std::abs (p.value (wwx::PBreath) - 0.5 * (a0 + b0)) < 1e-3); pm.morph (0); CHECK (std::abs (p.value (wwx::PBreath) - a0) < 1e-4);
        for (int s = 0; s < 12; ++s) { pm.load (s * 9); pm.randomAmount = 0.6; pm.randomise (wwx::RandomScope::Musical, s); p.prepareToPlay (48000, 512); const float pk = play (p, 60, 200); CHECK (pk > 0.0005f && pk <= 1.0f); }
        // Undo walks back through several randomise steps to the exact sound
        { pm.load (5); const auto start = p.snapshot(); const auto n0 = pm.currentName(); while (pm.canUndo()) pm.undoRandom(); pm.load (5); pm.randomAmount = 1; pm.randomise (wwx::RandomScope::Everything, 7); const auto mid = p.snapshot().values; pm.randomise (wwx::RandomScope::Effects, 8); CHECK (p.snapshot().values != mid); pm.undoRandom(); CHECK (p.snapshot().values == mid); pm.undoRandom(); CHECK (p.snapshot().values == start.values && pm.currentName() == n0 && ! pm.canUndo()); }
        // MIDI learn
        pm.load (1); p.beginLearn (wwx::PBreath); { AudioBuffer<float> b (2, 64); MidiBuffer m; m.addEvent (MidiMessage::controllerEvent (1, 21, 127), 0); p.processBlock (b, m); } pump (120); CHECK (p.ccFor (wwx::PBreath) == 21); CHECK (p.value (wwx::PBreath) > 0.99); { MemoryBlock s; p.getStateInformation (s); q.setStateInformation (s.getData(), int (s.getSize())); CHECK (q.ccFor (wwx::PBreath) == 21); }
        // Latency reporting
        p.setValue (wwx::EngCOn, 1); p.setValue (wwx::SFft, 2); pump (120); CHECK (p.getLatencySamples() == 2048); p.setValue (wwx::EngCOn, 0); pump (120); CHECK (p.getLatencySamples() == 0);

        // Editor
        const auto shots = argc > 1 ? File::getCurrentWorkingDirectory().getChildFile (String (argv[1])) : File(); for (int i = 0; i < factory; ++i) if (pm.entries()[size_t (i)].name == "Evolving Ruins") pm.load (i); p.prepareToPlay (48000, 512);
        std::unique_ptr<AudioProcessorEditor> edBase (p.createEditor()); auto& ed = dynamic_cast<WoodwindsEditor&> (*edBase); ed.setVisible (true); CHECK (ed.getWidth() == 1200 && ed.getHeight() == 820);
        for (int page = 0; page < 9; ++page)
        {
            ed.showPage (page); { AudioBuffer<float> b (2, 512); for (int i = 0; i < 160; ++i) { MidiBuffer m; if (page == 0 && i == 0) for (int n : { 48, 60, 67 }) m.addEvent (MidiMessage::noteOn (1, n, 0.8f), 0); p.processBlock (b, m); if (i % 6 == 0) pump (page == 3 ? 34 : 4); } }
            pump (60); const auto img = ed.createComponentSnapshot (ed.getLocalBounds()); CHECK (img.isValid()); if (shots != File()) { shots.createDirectory(); auto f = shots.getChildFile ("page" + String (page + 1) + ".png"); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (img, o); }
        }
        // Every parameter must have a control somewhere in the editor
        std::set<int> bound; std::function<void (Component&)> walk = [&] (Component& c) { if (auto* pc = dynamic_cast<ParamControl*> (&c)) { bound.insert (pc->index()); CHECK (c.getWidth() > 8 && c.getHeight() > 8); } for (auto* k : c.getChildren()) walk (*k); }; walk (ed); int missing = 0; for (int i = 0; i < wwx::kNumParams; ++i) if (! bound.count (i)) { ++missing; std::printf ("  no control for %s\n", wwx::ParamTable::get()[i].id.c_str()); } CHECK (missing == 0);
        for (float s : { 0.5f, 1.5f, 1.0f }) { ed.setScale (s); CHECK (ed.getWidth() == roundToInt (1200 * s)); } ed.setScale (0.75f); MemoryBlock s; p.getStateInformation (s); q.setStateInformation (s.getData(), int (s.getSize())); CHECK (std::abs (q.editorScale - 0.75f) < 0.01f);
    }
    tmp.deleteRecursively(); std::printf ("%s, %d failures\n", failures ? "FAILED" : "plugin tests passed", failures); return failures ? 1 : 0;
}
