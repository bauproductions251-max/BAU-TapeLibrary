#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/EffectChain.h"
#include <array>
#include <atomic>

// Parameter IDs: slot1_type..slot4_type (choice, index = EffectType), slot{n}_p1..p4 (0..1), play (bool).
class BAUProcessor : public juce::AudioProcessor
{
public:
    BAUProcessor();
    ~BAUProcessor() override = default;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock; // keep the double-precision overload visible

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "B.A.U TAPE LIBRARY"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Returns false (and leaves the current values untouched) for empty, corrupt or foreign data.
    bool restoreState (const void* data, int sizeInBytes);

    juce::AudioProcessorValueTreeState apvts;

private:
    struct SlotParams
    {
        std::atomic<float>* type = nullptr;
        std::array<std::atomic<float>*, 4> p {};
        int lastType = -1;
        std::array<float, 4> last {};
    };

    void syncChainFromParameters();

    EffectChain chain;
    std::array<SlotParams, EffectChain::kSlots> slots;
    std::atomic<float>* playParam = nullptr;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> playSmooth;
    juce::AudioBuffer<float> dryBuffer;
    int maxBlock = 512;
    int numChannels = 2;
    bool prepared = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BAUProcessor)
};
