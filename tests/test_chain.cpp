#include "TestHarness.h"
#include "TestUtil.h"
#include "DSP/EffectChain.h"

namespace
{
EffectParams params (float a, float b, float c, float d)
{
    EffectParams p;
    p.p[0] = a; p.p[1] = b; p.p[2] = c; p.p[3] = d;
    return p;
}
}

TEST(empty_chain_is_passthrough)
{
    EffectChain chain;
    chain.prepare (48000.0, 512, 2);

    juce::AudioBuffer<float> in (2, 4096), out;
    tu::fillNoise (in, 0.5f);
    out.makeCopyOf (in);
    tu::processInBlocks (chain, out, 512);
    CHECK (tu::maxDiff (in, out) <= 0.0f); // bit-exact
}

TEST(chain_runs_slot_zero_first)
{
    // Dry + echo (MIX 0.5): saturating the sum differs from summing two saturated signals,
    // so the order of the two effects is audible.
    const EffectParams delay = params (0.05f, 0.0f, 0.5f, 1.0f);
    const EffectParams sat = params (1.0f, 1.0f, 1.0f, 0.0f);

    juce::AudioBuffer<float> input (2, 24000);
    tu::fillSine (input, 330.0, 48000.0, 0.2f);

    // Reference chains run by hand, one engine after the other.
    juce::AudioBuffer<float> delayThenSat, satThenDelay;
    delayThenSat.makeCopyOf (input);
    satThenDelay.makeCopyOf (input);
    {
        DelayEngine d;
        SaturationEngine s;
        d.setParams (delay);
        s.setParams (sat);
        d.prepare (48000.0, 512, 2);
        s.prepare (48000.0, 512, 2);
        tu::processInBlocks (d, delayThenSat, 512);
        tu::processInBlocks (s, delayThenSat, 512);
    }
    {
        DelayEngine d;
        SaturationEngine s;
        d.setParams (delay);
        s.setParams (sat);
        d.prepare (48000.0, 512, 2);
        s.prepare (48000.0, 512, 2);
        tu::processInBlocks (s, satThenDelay, 512);
        tu::processInBlocks (d, satThenDelay, 512);
    }

    EffectChain chain;
    chain.prepare (48000.0, 512, 2);
    chain.setSlot (0, EffectType::Delay, delay);
    chain.setSlot (1, EffectType::Saturation, sat);

    juce::AudioBuffer<float> out;
    out.makeCopyOf (input);
    tu::processInBlocks (chain, out, 512);

    // Skip the first 4096 samples: the new tapes fade in over ~1024 samples.
    CHECK (tu::maxDiff (out, delayThenSat, 4096) < 1.0e-4f);
    CHECK (tu::maxDiff (out, satThenDelay, 4096) > 0.01f);
}

TEST(type_swap_after_fade_is_click_free)
{
    const EffectType types[] = { EffectType::Reverb, EffectType::Delay, EffectType::Chorus,
                                 EffectType::Saturation, EffectType::TapeWow, EffectType::RadioFilter,
                                 EffectType::Phaser, EffectType::Flanger, EffectType::EQ };

    EffectChain chain;
    chain.prepare (48000.0, 512, 2);

    juce::AudioBuffer<float> b (2, 512);
    float last = 0.0f, maxJump = 0.0f;
    bool finite = true;
    long long n = 0;

    for (int block = 0; block < 108; ++block)
    {
        if (block % 4 == 0) // a new tape every 2048 samples: each fade has finished before the next swap
            chain.setSlot (0, types[(block / 4) % 9], params (0.5f, 0.5f, 0.5f, 0.5f));

        for (int i = 0; i < 512; ++i, ++n)
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, 0.25f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * (double) n / 48000.0));

        chain.process (b);
        finite = finite && tu::allFinite (b);

        for (int i = 0; i < 512; ++i)
        {
            const float s = b.getSample (0, i);
            maxJump = juce::jmax (maxJump, std::abs (s - last));
            last = s;
        }
    }

    CHECK (finite);
    CHECK (maxJump < 0.15f); // a 220 Hz sine at 0.25 moves at most ~0.007 per sample; a hard switch would jump 0.1+
}

TEST(rapid_type_swaps_stay_finite_and_bounded)
{
    const EffectType types[] = { EffectType::Reverb, EffectType::Delay, EffectType::Chorus,
                                 EffectType::Saturation, EffectType::TapeWow, EffectType::RadioFilter,
                                 EffectType::Phaser, EffectType::Flanger, EffectType::EQ };

    EffectChain chain;
    chain.prepare (48000.0, 512, 2);

    juce::AudioBuffer<float> b (2, 512);
    bool finite = true;
    float peak = 0.0f;

    for (int block = 0; block < 200; ++block) // a swap on every block, faster than a fade
    {
        chain.setSlot (0, types[block % 9], params (0.5f, 0.5f, 0.5f, 0.5f));
        tu::fillNoise (b, 0.25f, block + 1);
        chain.process (b);
        finite = finite && tu::allFinite (b);
        peak = juce::jmax (peak, tu::peak (b));
    }

    CHECK (finite);
    CHECK (peak < 4.0f);
}

TEST(fifth_effect_and_bad_indices_never_crash)
{
    EffectChain chain;
    chain.prepare (48000.0, 512, 2);

    chain.setSlot (4, EffectType::Reverb, params (1, 1, 1, 1));
    chain.setSlot (-1, EffectType::Delay, params (1, 1, 1, 1));
    chain.setSlot (99, EffectType::Chorus, params (1, 1, 1, 1));

    juce::AudioBuffer<float> in (2, 2048), out;
    tu::fillNoise (in, 0.5f);
    out.makeCopyOf (in);
    tu::processInBlocks (chain, out, 512);
    CHECK (tu::maxDiff (in, out) <= 0.0f); // the rejected calls changed nothing
}
