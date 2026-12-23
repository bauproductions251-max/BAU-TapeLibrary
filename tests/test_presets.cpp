#include "TestHarness.h"
#include "TestUtil.h"
#include "Presets/PresetManager.h"
#include "PluginProcessor.h"
#include <cstring>

namespace
{
struct Expected
{
    const char* name;
    EffectType a, b;
};

const Expected kExpected[8] = {
    { "MIDNIGHT",      EffectType::Reverb,     EffectType::Delay },
    { "OLD RADIO",     EffectType::Saturation, EffectType::EQ },
    { "DREAM",         EffectType::Chorus,     EffectType::Reverb },
    { "DARK VOCAL",    EffectType::Delay,      EffectType::Saturation },
    { "LOST MEMORY",   EffectType::TapeWow,    EffectType::Reverb },
    { "BLUE HOUR",     EffectType::Chorus,     EffectType::Delay },
    { "EMPTY ROOM",    EffectType::Reverb,     EffectType::RadioFilter },
    { "BROKEN SIGNAL", EffectType::Saturation, EffectType::RadioFilter },
};

int typeOf (BAUProcessor& p, int slot)
{
    return (int) p.apvts.getRawParameterValue ("slot" + juce::String (slot) + "_type")->load();
}

float paramOf (BAUProcessor& p, int slot, int k)
{
    return p.apvts.getRawParameterValue ("slot" + juce::String (slot) + "_p" + juce::String (k))->load();
}
}

TEST(eight_presets_with_spec_names_and_chains)
{
    const auto& all = presets();
    CHECK (all.size() == 8);

    for (size_t i = 0; i < 8; ++i)
    {
        CHECK (std::strcmp (all[i].name, kExpected[i].name) == 0);
        CHECK (all[i].numSlots == 2);
        CHECK (all[i].types[0] == kExpected[i].a);
        CHECK (all[i].types[1] == kExpected[i].b);
        CHECK (all[i].types[2] == EffectType::None);
        CHECK (all[i].types[3] == EffectType::None);

        for (int s = 0; s < 4; ++s)
            for (int k = 0; k < 4; ++k)
                CHECK (all[i].params[s].p[k] >= 0.0f && all[i].params[s].p[k] <= 1.0f);
    }
}

TEST(apply_preset_sets_apvts_and_clears_rest)
{
    BAUProcessor p;

    // Fill all four slots first, so clearing is observable.
    for (int n = 1; n <= 4; ++n)
    {
        auto* t = p.apvts.getParameter ("slot" + juce::String (n) + "_type");
        t->setValueNotifyingHost (t->convertTo0to1 ((float) EffectType::Flanger));
    }

    applyPreset (p.apvts, presets()[0]); // MIDNIGHT: Reverb + Delay
    CHECK (typeOf (p, 1) == (int) EffectType::Reverb);
    CHECK (typeOf (p, 2) == (int) EffectType::Delay);
    CHECK (typeOf (p, 3) == (int) EffectType::None);
    CHECK (typeOf (p, 4) == (int) EffectType::None);
    CHECK (std::abs (paramOf (p, 1, 1) - presets()[0].params[0].p[0]) < 1.0e-4f);
    CHECK (std::abs (paramOf (p, 2, 3) - presets()[0].params[1].p[2]) < 1.0e-4f);

    applyPreset (p.apvts, presets()[2]); // DREAM: Chorus + Reverb replaces the whole chain
    CHECK (typeOf (p, 1) == (int) EffectType::Chorus);
    CHECK (typeOf (p, 2) == (int) EffectType::Reverb);
    CHECK (typeOf (p, 3) == (int) EffectType::None);
    CHECK (typeOf (p, 4) == (int) EffectType::None);
}

TEST(applying_every_preset_makes_audible_finite_output)
{
    for (size_t i = 0; i < 8; ++i)
    {
        BAUProcessor p;
        p.prepareToPlay (48000.0, 512);
        applyPreset (p.apvts, presets()[i]);

        juce::MidiBuffer midi;
        juce::AudioBuffer<float> in, out;
        for (int block = 0; block < 60; ++block)
        {
            in.setSize (2, 512);
            tu::fillNoise (in, 0.3f, block + 1);
            out.makeCopyOf (in);
            p.processBlock (out, midi);
        }

        CHECK (tu::allFinite (out));
        CHECK (tu::peak (out) < 4.0f);
        CHECK (tu::maxDiff (in, out) > 0.001f); // the preset really changes the sound
    }
}
