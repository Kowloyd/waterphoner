#pragma once
#include "Pages.h"
class WaterphoneEditor final : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit WaterphoneEditor (WaterphoneProcessor&); ~WaterphoneEditor() override;
    void resized() override; void paint (juce::Graphics& g) override { g.fillAll (ui::col::bg); }
    void showPage (int); void showOverlay (std::unique_ptr<ui::Overlay>); void openRandomiser(); void openBrowser() { showOverlay (ui::createBrowser (p)); }
    static constexpr int kW = 1200, kH = 800;
private:
    struct Canvas : juce::Component { void paint (juce::Graphics&) override; juce::Rectangle<int> pageArea { 8, 104, 1184, 588 }; } canvas;
    void timerCallback() override; void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); } void refresh();
    WaterphoneProcessor& p; ui::Look look; std::vector<std::unique_ptr<juce::TextButton>> tabs; std::unique_ptr<juce::Component> page; std::unique_ptr<ui::Overlay> overlay; int current = -1;
    juce::TextButton prev { "<" }, next { ">" }, name, fav { "FAV" }, save { "SAVE" }, ab { "A" }, copy { "COPY" }, undo { "UNDO" }, redo { "REDO" }, dice { "RANDOMIZE" }, init { "INIT" }, zoom { "100%" };
    juce::ComboBox qual; std::unique_ptr<juce::ComboBoxParameterAttachment> qa; ui::VoiceMeter meter; juce::MidiKeyboardComponent keys; juce::TooltipWindow tips { this, 700 };
};
