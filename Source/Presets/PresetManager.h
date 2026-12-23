#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "ParamWrite.h"
#include "DSP/EffectTypes.h"
#include <array>

// A preset is a complete chain: up to four effects with all their parameter values (normalized 0..1,
// in the order of paramLabel()).
struct Preset
{
    const char* name;
    int numSlots;
    EffectType types[4];
    EffectParams params[4];
};

namespace presetdetail
{
inline EffectParams P (float a, float b, float c, float d = 0.5f)
{
    EffectParams p;
    p.p[0] = a; p.p[1] = b; p.p[2] = c; p.p[3] = d;
    return p;
}
}

inline const std::array<Preset, 8>& presets()
{
    using presetdetail::P;
    using E = EffectType;
    const EffectParams none = P (0.5f, 0.5f, 0.5f, 0.5f);

    static const std::array<Preset, 8> all = {{
        // Reverb: SIZE DECAY MIX DAMPING | Delay: TIME FEEDBACK MIX FILTER
        { "MIDNIGHT", 2, { E::Reverb, E::Delay, E::None, E::None },
          { P (0.75f, 0.70f, 0.40f, 0.45f), P (0.35f, 0.35f, 0.25f, 0.45f), none, none } },

        // Saturation: DRIVE TONE MIX | EQ: LOW MID HIGH (narrow, mid-heavy "small speaker")
        { "OLD RADIO", 2, { E::Saturation, E::EQ, E::None, E::None },
          { P (0.55f, 0.35f, 0.85f), P (0.30f, 0.75f, 0.25f), none, none } },

        // Chorus: RATE DEPTH MIX
        { "DREAM", 2, { E::Chorus, E::Reverb, E::None, E::None },
          { P (0.25f, 0.65f, 0.55f), P (0.85f, 0.80f, 0.50f, 0.35f), none, none } },

        { "DARK VOCAL", 2, { E::Delay, E::Saturation, E::None, E::None },
          { P (0.30f, 0.40f, 0.30f, 0.25f), P (0.45f, 0.45f, 0.60f), none, none } },

        // Tape Wow: RATE DEPTH MIX
        { "LOST MEMORY", 2, { E::TapeWow, E::Reverb, E::None, E::None },
          { P (0.30f, 0.70f, 0.85f), P (0.70f, 0.75f, 0.45f, 0.60f), none, none } },

        { "BLUE HOUR", 2, { E::Chorus, E::Delay, E::None, E::None },
          { P (0.35f, 0.50f, 0.50f), P (0.45f, 0.45f, 0.30f, 0.55f), none, none } },

        // Radio Filter: CENTER WIDTH MIX
        { "EMPTY ROOM", 2, { E::Reverb, E::RadioFilter, E::None, E::None },
          { P (0.55f, 0.45f, 0.35f, 0.70f), P (0.60f, 0.25f, 0.50f), none, none } },

        { "BROKEN SIGNAL", 2, { E::Saturation, E::RadioFilter, E::None, E::None },
          { P (0.90f, 0.30f, 0.90f), P (0.45f, 0.55f, 0.85f), none, none } },
    }};

    return all;
}

// Replaces the whole chain: slots beyond the preset become empty with neutral parameters.
// Goes through the parameters (setValueNotifyingHost) so hosts record it as automation/undo.
inline void applyPreset (juce::AudioProcessorValueTreeState& apvts, const Preset& preset)
{
    for (int i = 0; i < 4; ++i)
    {
        EffectParams neutral;
        for (float& v : neutral.p)
            v = 0.5f;
        const bool used = i < preset.numSlots;
        paramwrite::writeSlot (apvts, i + 1, used ? preset.types[i] : EffectType::None, used ? preset.params[i] : neutral);
    }
}
