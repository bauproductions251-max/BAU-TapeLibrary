#pragma once

#include "EffectFactory.h"
#include <array>
#include <memory>

// Four serial slots. Every slot owns one pre-built engine per effect type, so changing a slot's type
// never allocates: it only switches which engine runs. A short crossfade hides the switch.
// All methods except prepare() are allocation-free and meant for the audio thread.
class EffectChain
{
public:
    static constexpr int kSlots = 4;
    static constexpr int kFadeSamples = 1024; // ~21 ms at 48 kHz

    void prepare (double sampleRate, int maxBlock, int numChannels)
    {
        maxBlockSize = juce::jmax (1, maxBlock);
        channels = juce::jmax (1, numChannels);

        for (auto& slot : engines)
            for (int t = 1; t < kNumEffectTypes; ++t)
            {
                slot[(size_t) t] = makeEffect ((EffectType) t);
                if (slot[(size_t) t] != nullptr)
                    slot[(size_t) t]->prepare (sampleRate, maxBlockSize, channels);
            }

        types.fill (EffectType::None);
        prevTypes.fill (EffectType::None);
        fadeLeft.fill (0);
        scratch.setSize (channels, maxBlockSize);
        scratch.clear();
        prepared = true;
    }

    // Out-of-range slots or types are ignored.
    void setSlot (int slot, EffectType type, const EffectParams& params)
    {
        if (! prepared || slot < 0 || slot >= kSlots || (int) type < 0 || (int) type >= kNumEffectTypes)
            return;

        const auto s = (size_t) slot;
        if (type != types[s])
        {
            prevTypes[s] = types[s];
            fadeLeft[s] = kFadeSamples;
            types[s] = type;
            if (auto* e = engineFor (s, type))
            {
                e->setParams (params);
                e->reset(); // clears state and snaps to the parameters just set
            }
            return;
        }

        if (auto* e = engineFor (s, type))
            e->setParams (params);
    }

    EffectType getSlotType (int slot) const
    {
        return (slot >= 0 && slot < kSlots) ? types[(size_t) slot] : EffectType::None;
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        if (! prepared)
            return;

        const int total = buffer.getNumSamples();
        const int chs = juce::jmin (buffer.getNumChannels(), channels);
        if (chs == 0)
            return;

        for (int start = 0; start < total; start += maxBlockSize)
        {
            const int len = juce::jmin (maxBlockSize, total - start);
            juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), start, len);

            for (size_t s = 0; s < (size_t) kSlots; ++s)
            {
                const bool fading = fadeLeft[s] > 0;

                if (fading)
                {
                    for (int ch = 0; ch < chs; ++ch)
                        scratch.copyFrom (ch, 0, view, ch, 0, len);

                    if (auto* old = engineFor (s, prevTypes[s]))
                    {
                        juce::AudioBuffer<float> oldView (scratch.getArrayOfWritePointers(), chs, 0, len);
                        old->process (oldView);
                    }
                }

                if (auto* e = engineFor (s, types[s]))
                    e->process (view);

                if (fading)
                {
                    for (int i = 0; i < len; ++i)
                    {
                        const int remaining = fadeLeft[s] - i;
                        const float w = remaining <= 0 ? 1.0f : 1.0f - (float) remaining / (float) kFadeSamples;
                        for (int ch = 0; ch < chs; ++ch)
                            view.setSample (ch, i, scratch.getSample (ch, i) * (1.0f - w) + view.getSample (ch, i) * w);
                    }
                    fadeLeft[s] = juce::jmax (0, fadeLeft[s] - len);
                }
            }
        }
    }

private:
    Effect* engineFor (size_t slot, EffectType t) const
    {
        const int ti = (int) t;
        return (ti > 0 && ti < kNumEffectTypes) ? engines[slot][(size_t) ti].get() : nullptr;
    }

    std::array<std::array<std::unique_ptr<Effect>, kNumEffectTypes>, kSlots> engines;
    std::array<EffectType, kSlots> types {}, prevTypes {};
    std::array<int, kSlots> fadeLeft {};
    juce::AudioBuffer<float> scratch;
    int maxBlockSize = 512;
    int channels = 2;
    bool prepared = false;
};
