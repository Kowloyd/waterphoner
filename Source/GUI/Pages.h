#pragma once
#include "Visuals.h"
namespace ui
{
extern const juce::StringArray pageNames;
std::unique_ptr<juce::Component> createPage (WaterphoneProcessor&, int index);
struct Overlay : juce::Component { std::function<void()> close; };
std::unique_ptr<Overlay> createBrowser (WaterphoneProcessor&);
std::unique_ptr<Overlay> createSaveDialog (WaterphoneProcessor&);
std::unique_ptr<Overlay> createRandomiser (WaterphoneProcessor&, std::function<void()> onSave);
}
