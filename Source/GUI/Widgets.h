#pragma once
#include "../Plugin/Processor.h"
#include "../Plugin/PresetManager.h"
namespace ui
{
namespace col
{
const juce::Colour bg { 0xff15171a }, panel { 0xff202327 }, panelHi { 0xff2a2e33 }, line { 0xff3b4047 }, steel { 0xffa9b0b7 }, steelHi { 0xffe3e7ea }, dim { 0xff8a9199 },
                   copper { 0xffc9814f }, copperHi { 0xfff0b184 }, red { 0xffa3282b }, redHi { 0xffd8494b }, ink { 0xff0d0e10 };
}
juce::Font font (float size, bool bold = false);
void drawText (juce::Graphics&, const juce::String&, juce::Rectangle<int>, float size, juce::Colour, juce::Justification, bool bold = false);

struct Look : juce::LookAndFeel_V4
{
    Look();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (12.5f); }
    juce::Font getPopupMenuFont() override { return font (13.5f); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
};

// Knob, menu or switch, chosen from the parameter's kind. Right-click: MIDI learn, lock, reset.
class Control : public juce::Component, public juce::SettableTooltipClient
{
public:
    Control (WaterphoneProcessor&, int param, juce::String label = {}); ~Control() override;
    void resized() override; void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override;
    static void showMenu (WaterphoneProcessor&, int param, juce::Component*);
    float weight() const { return box ? 1.45f : button ? 0.8f : 1.0f; }      // menus need more width than knobs
    const int index; int maxKnob = 82;
private:
    WaterphoneProcessor& p; juce::String label; std::unique_ptr<juce::Slider> slider; std::unique_ptr<juce::ComboBox> box; std::unique_ptr<juce::ToggleButton> button;
    std::unique_ptr<juce::SliderParameterAttachment> sa; std::unique_ptr<juce::ComboBoxParameterAttachment> ca; std::unique_ptr<juce::ButtonParameterAttachment> ba;
};

class Panel : public juce::Component
{
public:
    Panel (WaterphoneProcessor&, juce::String title, std::vector<int> params, int columns, juce::StringArray labels = {});
    void paint (juce::Graphics&) override; void resized() override;
private:
    juce::String title; int columns; std::vector<std::unique_ptr<Control>> items;
};

// Rows x columns of draggable bars bound directly to parameters (rod editor, step lanes, LFO shapes).
class LaneGrid : public juce::Component, private juce::Timer
{
public:
    struct Lane { juce::String name; std::function<int (int)> param; };
    LaneGrid (WaterphoneProcessor&, std::vector<Lane>, int columns, std::function<int()> playhead = {}, std::function<int()> enabled = {});
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override { hover = {}; repaint(); }
private:
    void timerCallback() override; void edit (const juce::MouseEvent&, bool first); juce::Rectangle<float> cell (int r, int c) const; bool hit (juce::Point<float>, int& r, int& c) const;
    WaterphoneProcessor& p; std::vector<Lane> lanes; int cols; std::function<int()> head, enabled; int row = -1; bool paintOn = false; std::vector<int> touched; std::vector<float> seen; int lastHead = -2; juce::String hover;
};
}
