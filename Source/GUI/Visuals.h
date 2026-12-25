#pragma once
#include "Widgets.h"
namespace ui
{
struct Animated : juce::Component, juce::Timer { explicit Animated (WaterphoneProcessor& o) : p (o) { startTimerHz (30); } void timerCallback() override { if (isShowing()) { tick(); repaint(); } } virtual void tick() {} WaterphoneProcessor& p; };
struct WaterphoneView : Animated { using Animated::Animated; void paint (juce::Graphics&) override; void tick() override; float e[wp::kMaxRods] {}, wx = 0, wy = 0, phase = 0; };
struct SpectrumView : Animated { explicit SpectrumView (WaterphoneProcessor& o) : Animated (o) {} void paint (juce::Graphics&) override; void tick() override; juce::dsp::FFT fft { 12 }; std::vector<float> buf = std::vector<float> (8192); float mag[200] {}; };
struct WaterView    : Animated { using Animated::Animated; void paint (juce::Graphics&) override; void tick() override; float x = 0, y = 0; std::array<juce::Point<float>, 90> trail {}; int head = 0; };
struct NetworkView  : Animated { using Animated::Animated; void paint (juce::Graphics&) override; void tick() override; float e[wp::kMaxRods] {}; };
struct VoiceMeter   : Animated { using Animated::Animated; void paint (juce::Graphics&) override; void tick() override; float v[wp::kMaxVoices] {}, pk = 0; };
struct LfoView      : Animated { LfoView (WaterphoneProcessor& o, int n) : Animated (o), lfo (n) {} void paint (juce::Graphics&) override; int lfo; };
}
