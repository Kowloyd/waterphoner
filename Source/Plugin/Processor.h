#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "../Core/Engine.h"
#include "../Presets/FactoryPresets.h"
#include "../Presets/Randomiser.h"

// One class covers every parameter: value is a single atomic, so audio, host and GUI threads never block each other.
class WpParam final : public juce::RangedAudioParameter
{
public:
    WpParam (int idx, const wp::ParamDef& d);
    float real() const noexcept { return v.load (std::memory_order_relaxed); }
    void setRealFromAudioThread (float x) noexcept { v.store (x, std::memory_order_relaxed); }
    const wp::ParamDef& def; const int index;
    const juce::NormalisableRange<float>& getNormalisableRange() const override { return range; }
    float getValue() const override { return def.toNorm (real()); }
    void setValue (float n) override { v.store (def.fromNorm (n), std::memory_order_relaxed); }
    float getDefaultValue() const override { return def.toNorm (def.def); }
    juce::String getText (float n, int) const override;
    float getValueForText (const juce::String&) const override;
    int getNumSteps() const override { return def.discrete() ? (int) (def.max - def.min) + 1 : juce::AudioProcessor::getDefaultNumParameterSteps(); }
    bool isDiscrete() const override { return def.discrete(); }
    bool isBoolean() const override { return def.kind == wp::Kind::B; }
private:
    std::atomic<float> v; juce::NormalisableRange<float> range;
};

class PresetManager;
class WaterphoneProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    WaterphoneProcessor(); ~WaterphoneProcessor() override;
    void prepareToPlay (double, int) override; void releaseResources() override {} void reset() override { resetPending = true; }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    juce::AudioProcessorEditor* createEditor() override; bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Waterphone"; }
    bool acceptsMidi() const override { return true; } bool producesMidi() const override { return false; } bool supportsMPE() const override { return true; }
    double getTailLengthSeconds() const override { return engine.tailSeconds(); }
    int getNumPrograms() override { return 1; } int getCurrentProgram() override { return 0; } void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; } void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override; void setStateInformation (const void*, int) override;

    WpParam& param (int i) const { return *params[(size_t) i]; }
    std::vector<float> snapshot() const; void restore (const float*);      // message thread; notifies the host
    void set (int i, float real);                                          // one gesture-wrapped edit
    // MIDI learn
    std::atomic<int> learnTarget { -1 }; std::array<std::atomic<int>, 128> ccMap; int ccFor (int param) const;
    bool locks[wp::kNumParams] {};
    wp::Engine engine; juce::MidiKeyboardState keyboard; std::unique_ptr<PresetManager> presets;
    double uiScale = 1.0;
private:
    void timerCallback() override;
    std::vector<WpParam*> params; std::array<std::atomic<bool>, wp::kNumParams> ccDirty; std::atomic<bool> resetPending { false };
    std::vector<wp::Event> events; std::vector<float> scratch, values;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaterphoneProcessor)
};
