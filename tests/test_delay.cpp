#include "TestHarness.h"
#include "TestUtil.h"
#include "DSP/DelayEngine.h"

namespace
{
EffectParams params (float a, float b, float c, float d)
{
    EffectParams p;
    p.p[0] = a; p.p[1] = b; p.p[2] = c; p.p[3] = d;
    return p;
}
}

TEST(delay_mix_zero_is_passthrough)
{
    DelayEngine e;
    e.setParams (params (0.5f, 0.5f, 0.0f, 0.5f)); // before prepare: prepare snaps smoothers
    e.prepare (48000.0, 512, 2);

    juce::AudioBuffer<float> in (2, 4096), out;
    tu::fillNoise (in, 0.5f);
    out.makeCopyOf (in);
    tu::processInBlocks (e, out, 512);

    CHECK (tu::maxDiff (in, out) < 1.0e-6f);
}

TEST(delay_impulse_echo_at_time)
{
    DelayEngine e;
    e.setParams (params (0.25f, 0.0f, 1.0f, 1.0f)); // TIME = 20 + 0.25*980 = 265 ms, no feedback, wet only
    e.prepare (48000.0, 512, 2);

    juce::AudioBuffer<float> b (2, 20000);
    b.clear();
    b.setSample (0, 0, 1.0f);
    b.setSample (1, 0, 1.0f);
    tu::processInBlocks (e, b, 512);

    int argmax = 0;
    float best = 0.0f;
    for (int i = 0; i < b.getNumSamples(); ++i)
        if (std::abs (b.getSample (0, i)) > best) { best = std::abs (b.getSample (0, i)); argmax = i; }

    const int expected = (int) std::lround (0.265 * 48000.0); // 12720
    CHECK (std::abs (argmax - expected) <= 2);
    CHECK (best > 0.9f);
}

TEST(delay_max_feedback_bounded)
{
    DelayEngine e;
    e.setParams (params (0.1f, 1.0f, 1.0f, 1.0f)); // FEEDBACK at 100%
    e.prepare (48000.0, 512, 2);

    juce::AudioBuffer<float> b (2, 48000 * 10);
    tu::fillNoise (b, 0.25f);
    tu::processInBlocks (e, b, 512);

    CHECK (tu::allFinite (b));
    CHECK (tu::peak (b) < 4.0f);
}

TEST(delay_mono_and_tiny_blocks)
{
    DelayEngine e;
    e.setParams (params (0.3f, 0.6f, 0.5f, 0.5f));
    e.prepare (44100.0, 256, 1);

    juce::AudioBuffer<float> a (1, 64);
    tu::fillNoise (a, 0.5f);
    tu::processInBlocks (e, a, 1); // 1-sample blocks
    CHECK (tu::allFinite (a));

    juce::AudioBuffer<float> big (1, 256 * 4); // larger than the prepared maximum
    tu::fillNoise (big, 0.5f, 7);
    e.process (big);
    CHECK (tu::allFinite (big));
}
