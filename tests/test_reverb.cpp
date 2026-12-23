#include "TestHarness.h"
#include "TestUtil.h"
#include "DSP/ReverbEngine.h"

namespace
{
EffectParams params (float size, float decay, float mix, float damping)
{
    EffectParams p;
    p.p[0] = size; p.p[1] = decay; p.p[2] = mix; p.p[3] = damping;
    return p;
}
}

TEST(reverb_has_tail)
{
    ReverbEngine e;
    e.setParams (params (0.5f, 0.6f, 1.0f, 0.3f));
    e.prepare (48000.0, 512, 2);

    juce::AudioBuffer<float> b (2, 48000);
    b.clear();
    b.setSample (0, 0, 1.0f);
    b.setSample (1, 0, 1.0f);
    tu::processInBlocks (e, b, 512);

    double tailEnergy = 0.0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 24000; i < b.getNumSamples(); ++i)
            tailEnergy += (double) b.getSample (ch, i) * b.getSample (ch, i);

    CHECK (tailEnergy > 1.0e-6);
    CHECK (tu::allFinite (b));
}

TEST(reverb_mix_zero_passthrough)
{
    ReverbEngine e;
    e.setParams (params (0.7f, 0.7f, 0.0f, 0.5f));
    e.prepare (48000.0, 512, 2);

    juce::AudioBuffer<float> in (2, 8192), out;
    tu::fillNoise (in, 0.5f);
    out.makeCopyOf (in);
    tu::processInBlocks (e, out, 512);
    CHECK (tu::maxDiff (in, out) < 1.0e-6f);
}

TEST(reverb_max_settings_bounded)
{
    ReverbEngine e;
    e.setParams (params (1.0f, 1.0f, 1.0f, 0.0f)); // SIZE and DECAY at maximum, no damping
    e.prepare (48000.0, 512, 2);

    juce::AudioBuffer<float> b (2, 48000 * 10);
    tu::fillNoise (b, 0.25f);
    tu::processInBlocks (e, b, 512);
    CHECK (tu::allFinite (b));
    CHECK (tu::peak (b) < 4.0f);
}

TEST(reverb_reprepare_rates_and_odd_blocks)
{
    ReverbEngine e;
    e.setParams (params (0.6f, 0.8f, 0.7f, 0.4f));

    for (double sr : { 44100.0, 96000.0, 48000.0 })
    {
        e.prepare (sr, 256, 2);
        juce::AudioBuffer<float> b (2, 256 * 3 + 17); // not a multiple of the block size, larger than maxBlock
        tu::fillNoise (b, 0.5f, 9);
        e.process (b);
        CHECK (tu::allFinite (b));

        juce::AudioBuffer<float> one (2, 1);
        one.clear();
        e.process (one);
        CHECK (tu::allFinite (one));
    }
}
