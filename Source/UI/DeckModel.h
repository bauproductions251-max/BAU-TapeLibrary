#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/EffectTypes.h"
#include "Presets/PresetManager.h"
#include "ParamWrite.h"

// Musical starting values for a cassette that has just been dropped in (normalized, paramLabel() order).
inline EffectParams defaultParamsFor (EffectType type)
{
    EffectParams p;
    const auto set = [&p] (float a, float b, float c, float d) { p.p[0] = a; p.p[1] = b; p.p[2] = c; p.p[3] = d; };

    switch (type)
    {
        case EffectType::Reverb:      set (0.60f, 0.50f, 0.35f, 0.50f); break;
        case EffectType::Delay:       set (0.35f, 0.35f, 0.30f, 0.60f); break;
        case EffectType::Chorus:      set (0.30f, 0.50f, 0.50f, 0.50f); break;
        case EffectType::Saturation:  set (0.40f, 0.60f, 0.70f, 0.50f); break;
        case EffectType::TapeWow:     set (0.30f, 0.50f, 0.70f, 0.50f); break;
        case EffectType::RadioFilter: set (0.50f, 0.40f, 0.80f, 0.50f); break;
        case EffectType::Phaser:      set (0.30f, 0.60f, 0.40f, 0.50f); break;
        case EffectType::Flanger:     set (0.25f, 0.60f, 0.40f, 0.50f); break;
        case EffectType::EQ:          set (0.50f, 0.50f, 0.50f, 0.50f); break;
        case EffectType::None:        set (0.50f, 0.50f, 0.50f, 0.50f); break;
    }
    return p;
}

// What is in the deck: up to four tapes in a compact chain (no gaps), one of them selected.
// Pure logic, so the drag-and-drop rules can be tested without any UI.
struct DeckModel
{
    static constexpr int kBays = 4;

    EffectType slots[kBays] = { EffectType::None, EffectType::None, EffectType::None, EffectType::None };
    EffectParams params[kBays];
    int selected = 0;

    int count() const
    {
        int n = 0;
        while (n < kBays && slots[n] != EffectType::None)
            ++n;
        return n;
    }

    // targetBay: 0..3 for a specific bay, anything else (use -1) for the main bay.
    // Never rejects a tape. Returns the slot it landed in, or -1 when there was nothing to drop.
    //  - on an occupied bay: replaces that slot
    //  - on an empty bay or the main bay: first free slot; if the chain is full, replaces the selected slot
    int dropEffect (EffectType type, int targetBay)
    {
        if (type == EffectType::None)
            return -1;

        const int filled = count();
        int slot;

        if (targetBay >= 0 && targetBay < filled)
            slot = targetBay;
        else if (filled < kBays)
            slot = filled;
        else
            slot = juce::jlimit (0, kBays - 1, selected);

        slots[slot] = type;
        params[slot] = defaultParamsFor (type);
        selected = slot;
        return slot;
    }

    // Removes the selected tape; the chain closes up behind it. Returns false when the deck is empty.
    bool eject()
    {
        const int filled = count();
        if (filled == 0)
            return false;

        const int at = juce::jlimit (0, filled - 1, selected);
        for (int i = at; i < kBays - 1; ++i)
        {
            slots[i] = slots[i + 1];
            params[i] = params[i + 1];
        }
        slots[kBays - 1] = EffectType::None;
        params[kBays - 1] = defaultParamsFor (EffectType::None);

        selected = juce::jlimit (0, juce::jmax (0, count() - 1), selected);
        return true;
    }

    void dropPreset (const Preset& preset)
    {
        for (int i = 0; i < kBays; ++i)
        {
            const bool used = i < preset.numSlots;
            slots[i] = used ? preset.types[i] : EffectType::None;
            params[i] = used ? preset.params[i] : defaultParamsFor (EffectType::None);
        }
        selected = 0;
    }

    // Reads the chain from the plugin parameters. A chain with gaps (host automation, older state)
    // is closed up here; the parameters themselves are only rewritten by storeTo().
    void loadFrom (juce::AudioProcessorValueTreeState& apvts)
    {
        int out = 0;
        for (int i = 0; i < kBays; ++i)
        {
            const juce::String prefix = "slot" + juce::String (i + 1) + "_";
            const auto* typeValue = apvts.getRawParameterValue (prefix + "type");
            const int type = typeValue != nullptr ? juce::jlimit (0, kNumEffectTypes - 1, (int) std::lround (typeValue->load())) : 0;
            if (type == 0)
                continue;

            slots[out] = (EffectType) type;
            for (int k = 0; k < 4; ++k)
                if (const auto* v = apvts.getRawParameterValue (prefix + "p" + juce::String (k + 1)))
                    params[out].p[k] = v->load();
            ++out;
        }

        for (int i = out; i < kBays; ++i)
        {
            slots[i] = EffectType::None;
            params[i] = defaultParamsFor (EffectType::None);
        }

        selected = juce::jlimit (0, juce::jmax (0, count() - 1), selected);
    }

    // Writes only what differs from the parameters, each change in its own gesture, type last per slot.
    void storeTo (juce::AudioProcessorValueTreeState& apvts) const
    {
        for (int i = 0; i < kBays; ++i)
            paramwrite::writeSlot (apvts, i + 1, slots[i], params[i]);
    }
};
