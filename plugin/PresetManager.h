#pragma once
#include "FactoryPresets.h"
#include "Randomizer.h"
#include <juce_data_structures/juce_data_structures.h>
class WoodwindsProcessor;

/// Factory and user presets, favourites, morphing and randomising. Message thread only.
class PresetManager : public juce::ChangeBroadcaster
{
public:
    struct Entry { juce::String name, category; int factory = -1; juce::File file; bool favourite = false; bool isUser() const { return factory < 0; } };
    explicit PresetManager (WoodwindsProcessor&);
    const std::vector<Entry>& entries() const { return list; }
    void rescan();
    juce::Result load (int index); void step (int delta);
    juce::Result saveAs (const juce::String& name, const juce::String& category, bool overwrite);
    juce::Result save();                                   ///< overwrites the current user preset
    juce::Result rename (int index, const juce::String&); juce::Result remove (int index);
    juce::Result importFile (const juce::File&); juce::Result exportFile (const juce::File&) const;
    void toggleFavourite (int index);
    int current() const; juce::String currentName() const { return name; } juce::String currentCategory() const { return category; } void setCurrent (const juce::String& n, const juce::String& c) { name = n; category = c; sendChangeMessage(); }
    bool modified() const;                                 ///< any parameter differs from the loaded preset
    void captureMorph (int slot); juce::String morphName (int slot) const { return morphNames[slot]; } bool morphReady() const { return morphSet[0] && morphSet[1]; } void morph (double position);
    void randomise (wwx::RandomScope, juce::int64 seed);   ///< uses randomAmount; every result has been test-rendered
    void undoRandom(); bool canUndo() const { return ! history.empty(); } ///< steps back through the sounds before each randomise
    double randomAmount = 0.35;
    static juce::File userFolder(); static void overrideUserFolder (const juce::File&); ///< the override is for tests
private:
    juce::File favouritesFile() const { return userFolder().getChildFile ("Favourites.json"); }
    static juce::Result write (const juce::File&, const wwx::PresetData&); static juce::Result read (const juce::File&, wwx::PresetData&);
    WoodwindsProcessor& processor; std::vector<Entry> list; juce::StringArray favourites; juce::String name { "Init" }, category; std::vector<double> loaded;
    struct Past { wwx::PresetData data; juce::String name, category; std::vector<double> loaded; }; std::vector<Past> history;
    wwx::PresetData morphs[2]; juce::String morphNames[2]; bool morphSet[2] {};
};
