#include "TestHarness.h"
#include "TestUtil.h"
#include "DSP/EffectFactory.h"

namespace
{
const EffectType kAll[] = { EffectType::Reverb, EffectType::Delay, EffectType::Chorus, EffectType::Saturation,
                            EffectType::TapeWow, EffectType::RadioFilter, EffectType::Phaser, EffectType::Flanger,
                            EffectType::EQ };
const double kRates[] = { 44100.0, 48000.0, 96000.0 };
const int kBlocks[] = { 1, 7, 512 };

EffectParams all (float v)
{
    EffectParams p;
    for (float& x : p.p)
        x = v;
    return p;
}

// Index of the MIX parameter, or -1 for the EQ (which has none).
int mixIndex (EffectType t)
{
    switch (t)
    {
        case EffectType::Phaser:
        case EffectType::Flanger: return 3;
        case EffectType::EQ:
        case EffectType::None:    return -1;
        case EffectType::Reverb:
        case EffectType::Delay:
        case EffectType::Chorus:
        case EffectType::Saturation:
        case EffectType::TapeWow:
        case EffectType::RadioFilter: return 2;
    }
    return -1;
}
}

TEST(every_effect_is_finite_and_bounded_in_every_configuration)
{
    int runs = 0;
    for (EffectType type : kAll)
        for (double sr : kRates)
            for (int channels : { 1, 2 })
                for (int block : kBlocks)
                    for (float v : { 0.0f, 1.0f })
                    {
                        auto e = makeEffect (type);
                        e->setParams (all (v));
                        e->prepare (sr, 512, channels);

                        juce::AudioBuffer<float> b (channels, 4096);
                        tu::fillNoise (b, 0.25f, 3);
                        tu::processInBlocks (*e, b, block);

                        const bool ok = tu::allFinite (b) && tu::peak (b) < 4.0f;
                        CHECK (ok);
                        if (! ok)
                            std::printf ("  config: %s sr=%g ch=%d block=%d params=%g\n", effectName (type), sr, channels, block, (double) v);
                        ++runs;
                    }
    CHECK (runs == 9 * 3 * 2 * 3 * 2);
}

TEST(every_effect_with_mix_zero_is_passthrough_in_every_configuration)
{
    int runs = 0;
    for (EffectType type : kAll)
    {
        const int mix = mixIndex (type);
        if (mix < 0)
            continue;

        for (double sr : kRates)
            for (int channels : { 1, 2 })
                for (int block : kBlocks)
                {
                    auto e = makeEffect (type);
                    EffectParams p = all (0.5f);
                    p.p[mix] = 0.0f;
                    e->setParams (p);
                    e->prepare (sr, 512, channels);

                    juce::AudioBuffer<float> in (channels, 4096), out;
                    tu::fillNoise (in, 0.5f, 4);
                    out.makeCopyOf (in);
                    tu::processInBlocks (*e, out, block);

                    const bool ok = tu::maxDiff (in, out) < 1.0e-6f;
                    CHECK (ok);
                    if (! ok)
                        std::printf ("  config: %s sr=%g ch=%d block=%d\n", effectName (type), sr, channels, block);
                    ++runs;
                }
    }
    CHECK (runs == 8 * 3 * 2 * 3);
}
