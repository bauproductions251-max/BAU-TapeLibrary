#pragma once

#include <juce_core/juce_core.h>
#include "DSP/EffectTypes.h"
#include "Presets/PresetManager.h"

// What a dragged cassette carries: "effect:<EffectType index>" or "preset:<preset index>".
struct DragPayload
{
    enum class Kind { None, Effect, Preset };
    Kind kind = Kind::None;
    int value = -1;
};

inline juce::String makeEffectDrag (EffectType type) { return "effect:" + juce::String ((int) type); }
inline juce::String makePresetDrag (int index)       { return "preset:" + juce::String (index); }

// Anything that is not a well-formed, in-range description parses to Kind::None.
inline DragPayload parseDrag (const juce::var& description)
{
    if (! description.isString())
        return {};

    const juce::String text = description.toString();
    const int colon = text.indexOfChar (':');
    if (colon < 0)
        return {};

    const juce::String head = text.substring (0, colon);
    const juce::String tail = text.substring (colon + 1);

    const int value = tail.getIntValue();
    if (juce::String (value) != tail) // rejects "", "abc", "1:2", "01" and anything else that is not a plain integer
        return {};

    DragPayload payload;
    payload.value = value;

    if (head == "effect" && value >= 1 && value < kNumEffectTypes)
        payload.kind = DragPayload::Kind::Effect;
    else if (head == "preset" && value >= 0 && value < (int) presets().size())
        payload.kind = DragPayload::Kind::Preset;
    else
        return {};

    return payload;
}
