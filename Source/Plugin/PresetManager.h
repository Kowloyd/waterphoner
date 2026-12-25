#pragma once
#include "Processor.h"

struct PresetEntry { juce::String name, category, tags; bool factory = true; int index = 0; juce::File file; };

// Message-thread only. Presets, favourites, A/B slots and snapshot-based undo.
class PresetManager : public juce::ChangeBroadcaster
{
public:
    explicit PresetManager (WaterphoneProcessor&);
    void scan(); const std::vector<PresetEntry>& all() const { return list; }
    void load (int i); void step (int delta); int current() const { return cur; }
    juce::String currentName() const { return name; } bool modified() const;
    bool save (const juce::String& name, const juce::String& category, const juce::String& tags);
    bool rename (int i, const juce::String& newName); bool remove (int i);
    bool favourite (const PresetEntry&) const; void toggleFavourite (const PresetEntry&);
    void pushUndo(); void undo(); void redo(); bool canUndo() const { return ! undoStack.empty(); } bool canRedo() const { return ! redoStack.empty(); }
    void flipAB(); bool isB() const { return b; } void copyAB();
    void randomise (uint32_t cats, float amount); void initPatch();
    bool savePattern (const juce::File&); bool loadPattern (const juce::File&);
    void setName (const juce::String& n) { name = n; loaded = p.snapshot(); sendChangeMessage(); }
    static juce::File root(); static juce::File presetDir(); static juce::File patternDir();
private:
    struct State { std::vector<float> v; juce::String name; int cur; };
    State now() const { return { p.snapshot(), name, cur }; } void apply (const State&);
    void saveFavourites(); static juce::String key (const PresetEntry& e) { return (e.factory ? "F:" : "U:") + e.name; }
    WaterphoneProcessor& p; std::vector<PresetEntry> list; juce::StringArray favs; juce::String name { "Classic Bowed Crown" }; int cur = 0;
    std::vector<float> loaded; std::vector<State> undoStack, redoStack; State slot; bool b = false;
};
