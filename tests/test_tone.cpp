#include "TestHarness.h"
#include "TestUtil.h"
#include "DSP/SaturationEngine.h"
#include "DSP/RadioFilterEngine.h"
#include "DSP/PhaserEngine.h"
#include "DSP/EQEngine.h"

namespace
{
EffectParams params (float a, float b, float c, float d)
{
    EffectParams p;
    p.p[0] = a; p.p[1] = b; p.p[2] = c; p.p[3] = d;
    return p;
}

float sineRms (Effect& e, double freq, double sr)
{
    juce::AudioBuffer<float> b (2, (int) sr);
    tu::fillSine (b, freq, sr);
    tu::processInBlocks (e, b, 512);
    return tu::rms (b, (int) sr / 2); // skip the filter's settling
}

template <typename E>
void checkFiniteExtremes()
{
    const float values[] = { 0.0f, 1.0f };
    for (float v : values)
    {
        E e;
        e.setParams (params (v, v, v, v));
        e.prepare (96000.0, 256, 1); // mono at 96 kHz

        juce::AudioBuffer<float> b (1, 96000 * 2);
        tu::fillNoise (b, 0.5f, 11);
        tu::processInBlocks (e, b, 256);
        CHECK (tu::allFinite (b));
        CHECK (tu::peak (b) < 8.0f);
    }
}
}

TEST(saturation_adds_harmonics_and_bounds)
{
    SaturationEngine e;
    e.setParams (params (1.0f, 1.0f, 1.0f, 0.0f)); // DRIVE max, TONE open, MIX wet
    e.prepare (48000.0, 512, 2);

    juce::AudioBuffer<float> in (2, 48000), out;
    tu::fillSine (in, 1000.0, 48000.0, 0.5f);
    out.makeCopyOf (in);
    tu::processInBlocks (e, out, 512);

    CHECK (tu::maxDiff (in, out, 4800) > 0.1f); // waveform is reshaped
    CHECK (tu::peak (out) <= 1.5f);
    CHECK (tu::allFinite (out));
}

TEST(saturation_mix_zero_passthrough)
{
    SaturationEngine e;
    e.setParams (params (0.8f, 0.5f, 0.0f, 0.0f));
    e.prepare (48000.0, 512, 2);

    juce::AudioBuffer<float> in (2, 4096), out;
    tu::fillNoise (in, 0.5f);
    out.makeCopyOf (in);
    tu::processInBlocks (e, out, 512);
    CHECK (tu::maxDiff (in, out) < 1.0e-6f);
}

TEST(radio_attenuates_out_of_band)
{
    const float center = (float) std::log10 (1000.0 / 300.0); // CENTER = 1 kHz
    RadioFilterEngine low, mid;
    low.setParams (params (center, 0.5f, 1.0f, 0.0f));
    mid.setParams (params (center, 0.5f, 1.0f, 0.0f));
    low.prepare (48000.0, 512, 2);
    mid.prepare (48000.0, 512, 2);

    const float rmsLow = sineRms (low, 100.0, 48000.0);
    const float rmsMid = sineRms (mid, 1000.0, 48000.0);
    CHECK (rmsMid > 0.0f);
    CHECK (rmsLow * 3.98f < rmsMid); // at least 12 dB down
}

TEST(phaser_feedback_max_bounded)
{
    PhaserEngine e;
    e.setParams (params (0.6f, 1.0f, 1.0f, 1.0f));
    e.prepare (48000.0, 512, 2);

    juce::AudioBuffer<float> b (2, 48000 * 10);
    tu::fillNoise (b, 0.25f);
    tu::processInBlocks (e, b, 512);
    CHECK (tu::allFinite (b));
    CHECK (tu::peak (b) < 4.0f);
}

TEST(eq_flat_is_transparent)
{
    EQEngine e;
    e.setParams (params (0.5f, 0.5f, 0.5f, 0.0f));
    e.prepare (48000.0, 512, 2);

    juce::AudioBuffer<float> in (2, 48000), out;
    tu::fillNoise (in, 0.5f, 5);
    out.makeCopyOf (in);
    tu::processInBlocks (e, out, 512);
    CHECK (tu::maxDiff (in, out, 4800) < 1.0e-3f);
}

TEST(saturation_finite_at_96k_and_mono) { checkFiniteExtremes<SaturationEngine>(); }
TEST(radio_finite_at_96k_and_mono)      { checkFiniteExtremes<RadioFilterEngine>(); }
TEST(phaser_finite_at_96k_and_mono)     { checkFiniteExtremes<PhaserEngine>(); }
TEST(eq_finite_at_96k_and_mono)         { checkFiniteExtremes<EQEngine>(); }

// DRIVE adds grit, not volume: a moderate-level signal keeps roughly its level at any drive.
TEST(saturation_keeps_moderate_level_at_any_drive)
{
    for (float drive : { 0.0f, 0.5f, 1.0f })
    {
        SaturationEngine e;
        e.setParams (params (drive, 1.0f, 1.0f, 0.0f)); // TONE open, MIX wet
        e.prepare (48000.0, 512, 2);

        juce::AudioBuffer<float> b (2, 48000);
        tu::fillSine (b, 1000.0, 48000.0, 0.25f);
        const float inRms = tu::rms (b, 24000);
        tu::processInBlocks (e, b, 512);

        const float ratio = tu::rms (b, 24000) / inRms;
        CHECK (ratio > 0.7f && ratio < 1.6f); // within about -3 dB .. +4 dB
    }
}
