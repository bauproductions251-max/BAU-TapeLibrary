#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/EffectTypes.h"

// Writes to host-visible parameters from the message thread the way hosts expect: each change is
// wrapped in a gesture (so it records as one automation/undo step) and nothing is written when the
// value is already the one requested (so a click that changes nothing never fights host automation).
namespace paramwrite
{
inline void set (juce::RangedAudioParameter* p, float normalized)
{
    if (p == nullptr)
        return;

    normalized = juce::jlimit (0.0f, 1.0f, normalized);
    if (juce::exactlyEqual (p->getValue(), normalized))
        return;

    p->beginChangeGesture();
    p->setValueNotifyingHost (normalized);
    p->endChangeGesture();
}

inline void setChoice (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, int index)
{
    if (auto* p = apvts.getParameter (id))
        set (p, p->convertTo0to1 ((float) index));
}

// One slot: the four parameters first, the type last, so a block that sees the new type also sees
// the parameters that belong to it.
inline void writeSlot (juce::AudioProcessorValueTreeState& apvts, int slot1Based, EffectType type, const EffectParams& params)
{
    const juce::String prefix = "slot" + juce::String (slot1Based) + "_";
    for (int k = 0; k < 4; ++k)
        set (apvts.getParameter (prefix + "p" + juce::String (k + 1)), params.p[k]);
    setChoice (apvts, prefix + "type", (int) type);
}
}

inline void setPlayParam (juce::AudioProcessorValueTreeState& apvts, bool playing)
{
    paramwrite::set (apvts.getParameter ("play"), playing ? 1.0f : 0.0f);
}
