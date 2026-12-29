#include "PresetManager.h"
#include "PluginProcessor.h"
#include "StateIO.h"
using namespace wwx; using juce::File; using juce::Result; using juce::String;
static constexpr const char* kExt = ".wwxpreset";
static File& folderOverride() { static File f; return f; }

PresetManager::PresetManager (WoodwindsProcessor& p) : processor (p) { rescan(); }
File PresetManager::userFolder() { if (folderOverride() != File()) return folderOverride(); return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Woodwinds Experimental").getChildFile ("Presets"); }
void PresetManager::overrideUserFolder (const File& f) { folderOverride() = f; }
Result PresetManager::write (const File& f, const PresetData& d) { if (const auto r = f.getParentDirectory().createDirectory(); r.failed()) return r; return f.replaceWithText (juce::JSON::toString (io::toVar (d))) ? Result::ok() : Result::fail ("Could not write " + f.getFullPathName()); }
Result PresetManager::read (const File& f, PresetData& d) { if (f.getSize() > 4 * 1024 * 1024) return Result::fail ("The file is too large to be a preset."); juce::var v; if (const auto r = juce::JSON::parse (f.loadFileAsString(), v); r.failed()) return Result::fail ("The file is damaged: " + r.getErrorMessage()); String e; return io::fromVar (v, d, e) ? Result::ok() : Result::fail (e); }

void PresetManager::rescan()
{
    favourites.clear(); if (const auto v = juce::JSON::parse (favouritesFile().loadFileAsString()); v.isArray()) for (const auto& x : *v.getArray()) favourites.add (x.toString());
    list.clear(); const auto& f = factoryPresets(); for (size_t i = 0; i < f.size(); ++i) list.push_back ({ f[i].name, f[i].category, int (i), {}, false });
    auto files = userFolder().findChildFiles (File::findFiles, false, String ("*") + kExt); files.sort();
    for (const auto& file : files) { PresetData d; if (read (file, d).wasOk()) list.push_back ({ file.getFileNameWithoutExtension(), d.category, -1, file, false }); }
    for (auto& e : list) e.favourite = favourites.contains ((e.isUser() ? "user/" : "factory/") + e.name);
    sendChangeMessage();
}
int PresetManager::current() const { for (size_t i = list.size(); i-- > 0;) if (list[i].name == name && list[i].category == category) return int (i); return -1; }
Result PresetManager::load (int i)
{
    if (! juce::isPositiveAndBelow (i, int (list.size()))) return Result::fail ("No such preset"); const auto e = list[size_t (i)]; PresetData d;
    if (e.isUser()) { if (const auto r = read (e.file, d); r.failed()) return r; } else d = loadFactoryPreset (size_t (e.factory));
    processor.apply (d); name = e.name; category = e.category; loaded = processor.snapshot().values; sendChangeMessage(); return Result::ok();
}
void PresetManager::step (int d) { const int n = int (list.size()), c = current(); load (c < 0 ? 0 : (c + d + n) % n); }
bool PresetManager::modified() const { if (loaded.empty()) return false; for (int i = 0; i < kNumParams; ++i) if (std::abs (processor.value (i) - loaded[size_t (i)]) > 1.0e-4 * (1.0 + std::abs (loaded[size_t (i)]))) return true; return false; }
Result PresetManager::saveAs (const String& n, const String& c, bool overwrite)
{
    const auto legal = File::createLegalFileName (n.trim()); if (legal.isEmpty()) return Result::fail ("Enter a preset name."); const auto f = userFolder().getChildFile (legal + kExt);
    if (f.existsAsFile() && ! overwrite) return Result::fail ("A user preset with this name already exists."); auto d = processor.snapshot(); d.name = legal.toStdString(); d.category = c.toStdString();
    if (const auto r = write (f, d); r.failed()) return r; name = legal; category = c; loaded = d.values; rescan(); return Result::ok();
}
Result PresetManager::save() { const int i = current(); if (i < 0 || ! list[size_t (i)].isUser()) return Result::fail ("Factory presets are read-only. Use Save As."); return saveAs (name, category, true); }
Result PresetManager::rename (int i, const String& n)
{
    if (! juce::isPositiveAndBelow (i, int (list.size())) || ! list[size_t (i)].isUser()) return Result::fail ("Only user presets can be renamed."); const auto e = list[size_t (i)]; const auto legal = File::createLegalFileName (n.trim()); if (legal.isEmpty()) return Result::fail ("Enter a preset name."); const auto to = userFolder().getChildFile (legal + kExt); if (to.existsAsFile()) return Result::fail ("A user preset with this name already exists.");
    PresetData d; if (const auto r = read (e.file, d); r.failed()) return r; d.name = legal.toStdString(); if (const auto r = write (to, d); r.failed()) return r; if (! e.file.deleteFile()) return Result::fail ("The old file could not be removed.");
    if (e.favourite) { favourites.removeString ("user/" + e.name); favourites.add ("user/" + legal); juce::Array<juce::var> a; for (const auto& s : favourites) a.add (s); favouritesFile().replaceWithText (juce::JSON::toString (a)); } if (name == e.name) name = legal; rescan(); return Result::ok();
}
Result PresetManager::remove (int i) { if (! juce::isPositiveAndBelow (i, int (list.size())) || ! list[size_t (i)].isUser()) return Result::fail ("Only user presets can be deleted."); if (! list[size_t (i)].file.moveToTrash() && ! list[size_t (i)].file.deleteFile()) return Result::fail ("The file could not be deleted."); rescan(); return Result::ok(); }
Result PresetManager::importFile (const File& f) { PresetData d; if (const auto r = read (f, d); r.failed()) return r; auto to = userFolder().getChildFile (f.getFileNameWithoutExtension() + kExt).getNonexistentSibling(); d.name = to.getFileNameWithoutExtension().toStdString(); if (const auto r = write (to, d); r.failed()) return r; rescan(); for (size_t i = 0; i < list.size(); ++i) if (list[i].file == to) return load (int (i)); return Result::ok(); }
Result PresetManager::exportFile (const File& f) const { auto d = processor.snapshot(); d.name = f.getFileNameWithoutExtension().toStdString(); d.category = category.toStdString(); return write (f.withFileExtension (kExt), d); }
void PresetManager::toggleFavourite (int i)
{
    if (! juce::isPositiveAndBelow (i, int (list.size()))) return; auto& e = list[size_t (i)]; const auto key = (e.isUser() ? "user/" : "factory/") + e.name; e.favourite = ! e.favourite; if (e.favourite) favourites.addIfNotAlreadyThere (key); else favourites.removeString (key);
    juce::Array<juce::var> a; for (const auto& s : favourites) a.add (s); userFolder().createDirectory(); favouritesFile().replaceWithText (juce::JSON::toString (a)); sendChangeMessage();
}
void PresetManager::captureMorph (int s) { morphs[s] = processor.snapshot(); morphNames[s] = name + (modified() ? "*" : ""); morphSet[s] = true; sendChangeMessage(); }
void PresetManager::morph (double t)
{
    if (! morphReady()) return; const auto& table = ParamTable::get(); PresetData d = morphs[t < 0.5 ? 0 : 1];
    for (int i = 0; i < kNumParams; ++i) { const auto k = size_t (i); if (table[i].kind == ParamKind::Linear || table[i].kind == ParamKind::Log) d.values[k] = table[i].fromNorm (lerp (table[i].toNorm (morphs[0].values[k]), table[i].toNorm (morphs[1].values[k]), t)); }
    // An engine that sounds in only one preset fades instead of switching.
    for (int on : { int (EngAOn), int (EngBOn), int (EngCOn), int (EngDOn) }) { const auto k = size_t (on); const bool a = morphs[0].values[k] > .5, b = morphs[1].values[k] > .5; if (a != b) { d.values[k] = (a ? t < 1 : t > 0) ? 1 : 0; const auto lv = k + 1; d.values[lv] = a ? morphs[0].values[lv] * (1 - t) : morphs[1].values[lv] * t; } }
    { const auto& a = morphs[0].extra; const auto& b = morphs[1].extra; for (size_t l = 0; l < 4; ++l) { for (size_t s = 0; s < 32; ++s) d.extra.pattern.steps[s].lane[l] = float (lerp (a.pattern.steps[s].lane[l], b.pattern.steps[s].lane[l], t)); for (size_t s = 0; s < size_t (kCurvePoints); ++s) d.extra.curves[l][s] = float (lerp (a.curves[l][s], b.curves[l][s], t)); } }
    processor.apply (d); name = morphNames[0] + " > " + morphNames[1]; loaded = d.values; sendChangeMessage();
}
void PresetManager::randomise (double amount, juce::int64 seed)
{
    juce::Random r (seed); const auto& table = ParamTable::get(); auto d = processor.snapshot();
    auto safe = [] (const std::string& id) { static const juce::StringArray fixed { "masterVol", "tune", "transpose", "polyphony", "pbRange", "mpeOn", "mpeRange", "tuning", "quality", "osPhys", "osFx", "keySwitch", "voicePitch", "voiceLevel", "voicePan", "steal", "sLatComp", "sFft", "sOver", "ccA", "ccB", "qBpm", "qClock", "qTrig", "revFreeze", "sFreeze", "fxFb", "engFb", "velSens", "glideTime", "glideMode", "voiceMode", "unison" }; return ! fixed.contains (String (id)); };
    for (int i = 0; i < kMat0; ++i)
    {
        const auto& t = table[i]; if (! safe (t.id)) continue; double& v = d.values[size_t (i)];
        if (t.kind == ParamKind::Linear || t.kind == ParamKind::Log) v = t.fromNorm (clamp (t.toNorm (v) + amount * 0.5 * (r.nextDouble() + r.nextDouble() - 1.0), 0.0, 1.0));
        else if (r.nextDouble() < amount * 0.35) v = t.min + std::floor (r.nextDouble() * (t.max - t.min + 1));
    }
    for (int on : { int (GdlOn), int (SdlOn), int (DstOn), int (FldOn) }) if (r.nextDouble() < 0.5) d.values[size_t (on)] = 0;
    if (d.values[EngAOn] + d.values[EngBOn] + d.values[EngDOn] < 0.5) d.values[EngAOn] = 1; if (d.values[EngAOn] > 0.5) d.values[EngALevel] = std::max (d.values[EngALevel], 0.4);
    d.values[size_t (env (0, eA))] = std::min (d.values[size_t (env (0, eA))], 1500.0); d.values[size_t (env (0, eS))] = std::max (d.values[size_t (env (0, eS))], 0.3);
    for (auto& s : d.extra.pattern.steps) if (r.nextDouble() < amount) { s.note = int (r.nextDouble() * 25) - 12; s.on = r.nextDouble() < 0.75; for (auto& l : s.lane) l = float (r.nextDouble() * 2 - 1); }
    processor.apply (d); name = "Random " + String (seed & 0xffff); category = "Experimental"; loaded = d.values; sendChangeMessage();
}
