#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

enum class EffectType
{
    None = 0,
    Reverb,
    Delay,
    Chorus,
    Saturation,
    TapeWow,
    RadioFilter,
    Phaser,
    Flanger,
    EQ
};

constexpr int kNumEffectTypes = 10;

// Every effect exposes up to four normalized (0..1) parameters.
struct EffectParams
{
    float p[4] { 0.0f, 0.0f, 0.0f, 0.0f };
};

class Effect
{
public:
    virtual ~Effect() = default;

    // Allocates everything the effect needs. Never called from the audio thread's process path.
    virtual void prepare (double sampleRate, int maxBlock, int numChannels) = 0;
    virtual void reset() = 0;
    virtual void setParams (const EffectParams&) = 0;
    // In-place, any block size (including larger than maxBlock), no allocation.
    virtual void process (juce::AudioBuffer<float>&) = 0;
};

inline const char* effectName (EffectType t)
{
    switch (t)
    {
        case EffectType::Reverb:      return "REVERB";
        case EffectType::Delay:       return "DELAY";
        case EffectType::Chorus:      return "CHORUS";
        case EffectType::Saturation:  return "SATURATION";
        case EffectType::TapeWow:     return "TAPE WOW";
        case EffectType::RadioFilter: return "RADIO FILTER";
        case EffectType::Phaser:      return "PHASER";
        case EffectType::Flanger:     return "FLANGER";
        case EffectType::EQ:          return "EQ";
        case EffectType::None:        break;
    }
    return "EMPTY";
}

// Cassette number as printed on the label (EQ 09 only comes with presets).
inline int effectNumber (EffectType t)
{
    return t == EffectType::None ? 0 : (int) t;
}

inline const char* paramLabel (EffectType t, int index)
{
    static const char* const labels[kNumEffectTypes][4] = {
        { "", "", "", "" },                                  // None
        { "SIZE", "DECAY", "MIX", "DAMPING" },               // Reverb
        { "TIME", "FEEDBACK", "MIX", "FILTER" },             // Delay
        { "RATE", "DEPTH", "MIX", "" },                      // Chorus
        { "DRIVE", "TONE", "MIX", "" },                      // Saturation
        { "RATE", "DEPTH", "MIX", "" },                      // Tape Wow
        { "CENTER", "WIDTH", "MIX", "" },                    // Radio Filter
        { "RATE", "DEPTH", "FEEDBACK", "MIX" },              // Phaser
        { "RATE", "DEPTH", "FEEDBACK", "MIX" },              // Flanger
        { "LOW", "MID", "HIGH", "" }                         // EQ
    };

    const int ti = (int) t;
    if (ti < 0 || ti >= kNumEffectTypes || index < 0 || index > 3)
        return "";
    return labels[ti][index];
}
