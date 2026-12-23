#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::String slotId (int slot, const juce::String& suffix)
{
    return "slot" + juce::String (slot) + "_" + suffix;
}
}

juce::AudioProcessorValueTreeState::ParameterLayout BAUProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    juce::StringArray typeNames;
    for (int t = 0; t < kNumEffectTypes; ++t)
        typeNames.add (effectName ((EffectType) t));

    for (int n = 1; n <= EffectChain::kSlots; ++n)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { slotId (n, "type"), 1 }, "Slot " + juce::String (n) + " Tape", typeNames, 0));

        for (int k = 1; k <= 4; ++k)
            layout.add (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { slotId (n, "p" + juce::String (k)), 1 },
                "Slot " + juce::String (n) + " Control " + juce::String (k),
                juce::NormalisableRange<float> (0.0f, 1.0f), 0.5f));
    }

    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "play", 1 }, "Play", true));
    return layout;
}

BAUProcessor::BAUProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createParameterLayout())
{
    for (int n = 1; n <= EffectChain::kSlots; ++n)
    {
        auto& s = slots[(size_t) (n - 1)];
        s.type = apvts.getRawParameterValue (slotId (n, "type"));
        for (int k = 1; k <= 4; ++k)
            s.p[(size_t) (k - 1)] = apvts.getRawParameterValue (slotId (n, "p" + juce::String (k)));
    }
    playParam = apvts.getRawParameterValue ("play");
}

void BAUProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxBlock = juce::jmax (1, samplesPerBlock);
    numChannels = juce::jlimit (1, 2, juce::jmax (getMainBusNumInputChannels(), getMainBusNumOutputChannels()));

    chain.prepare (sampleRate, maxBlock, numChannels);
    dryBuffer.setSize (numChannels, maxBlock);
    dryBuffer.clear();

    playSmooth.reset (sampleRate, 0.02);
    playSmooth.setCurrentAndTargetValue (playParam->load() > 0.5f ? 1.0f : 0.0f);

    for (auto& s : slots)
        s.lastType = -1; // chain.prepare() cleared every slot, so push the parameters again
    prepared = true;
}

bool BAUProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono())
           && out == layouts.getMainInputChannelSet();
}

void BAUProcessor::syncChainFromParameters()
{
    for (size_t n = 0; n < slots.size(); ++n)
    {
        auto& s = slots[n];
        const int type = juce::jlimit (0, kNumEffectTypes - 1, (int) std::lround (s.type->load()));

        bool changed = (type != s.lastType);
        EffectParams params;
        for (size_t k = 0; k < 4; ++k)
        {
            params.p[k] = s.p[k]->load();
            if (! juce::exactlyEqual (params.p[k], s.last[k]))
                changed = true;
        }

        if (changed)
        {
            chain.setSlot ((int) n, (EffectType) type, params);
            s.lastType = type;
            for (size_t k = 0; k < 4; ++k)
                s.last[k] = params.p[k];
        }
    }
}

void BAUProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (! prepared)
        return;

    syncChainFromParameters();
    playSmooth.setTargetValue (playParam->load() > 0.5f ? 1.0f : 0.0f);

    const int total = buffer.getNumSamples();
    const int chs = juce::jmin (buffer.getNumChannels(), numChannels);

    for (int start = 0; start < total; start += maxBlock)
    {
        const int len = juce::jmin (maxBlock, total - start);
        juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), start, len);

        for (int ch = 0; ch < chs; ++ch)
            dryBuffer.copyFrom (ch, 0, view, ch, 0, len);

        chain.process (view); // always runs, so effect state stays live while STOP is engaged

        const bool smoothing = playSmooth.isSmoothing();
        const float steady = playSmooth.getTargetValue();

        if (! smoothing && steady >= 1.0f)
            continue;

        for (int i = 0; i < len; ++i)
        {
            const float g = playSmooth.getNextValue();
            for (int ch = 0; ch < chs; ++ch)
                view.setSample (ch, i, dryBuffer.getSample (ch, i) * (1.0f - g) + view.getSample (ch, i) * g);
        }
    }
}

juce::AudioProcessorEditor* BAUProcessor::createEditor()
{
    return new BAUEditor (*this);
}

void BAUProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void BAUProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    restoreState (data, sizeInBytes);
}

bool BAUProcessor::restoreState (const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return false;

    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;

    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    return true;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BAUProcessor();
}
