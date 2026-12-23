#include "TestHarness.h"
#include "TestUtil.h"
#include "DSP/ChorusEngine.h"
#include "DSP/FlangerEngine.h"
#include "DSP/TapeWowEngine.h"

namespace
{
const double kRates[] = { 44100.0, 48000.0, 96000.0 };

// Builds params for any modulated-delay engine: rate, depth, feedback (ignored if the engine has none), mix.
template <typename E>
EffectParams makeParams (float rate, float depth, float feedback, float mix)
{
    EffectParams p;
    p.p[0] = rate;
    p.p[1] = depth;
    if (E::kFeedbackIndex >= 0) p.p[E::kFeedbackIndex] = feedback;
    p.p[E::kMixIndex] = mix;
    return p;
}

template <typename E>
void checkMixZeroIsPassthrough()
{
    for (double sr : kRates)
    {
        E e;
        e.setParams (makeParams<E> (0.5f, 1.0f, 0.5f, 0.0f));
        e.prepare (sr, 512, 2);

        juce::AudioBuffer<float> in (2, 8192), out;
        tu::fillNoise (in, 0.5f);
        out.makeCopyOf (in);
        tu::processInBlocks (e, out, 512);
        CHECK (tu::maxDiff (in, out) < 1.0e-6f);
    }
}

template <typename E>
void checkFiniteAndBounded()
{
    for (double sr : kRates)
    {
        E e;
        e.setParams (makeParams<E> (1.0f, 1.0f, 1.0f, 1.0f));
        e.prepare (sr, 512, 2);

        juce::AudioBuffer<float> b (2, (int) sr * 10);
        tu::fillNoise (b, 0.25f);
        tu::processInBlocks (e, b, 512);
        CHECK (tu::allFinite (b));
        CHECK (tu::peak (b) < 4.0f);
    }
}

template <typename E>
void checkModulationChangesSignal()
{
    for (double sr : kRates)
    {
        E e;
        e.setParams (makeParams<E> (0.5f, 1.0f, 0.0f, 1.0f));
        e.prepare (sr, 512, 2);

        const int n = (int) sr;
        juce::AudioBuffer<float> in (2, n), out;
        tu::fillSine (in, 1000.0, sr);
        out.makeCopyOf (in);
        tu::processInBlocks (e, out, 512);

        CHECK (tu::maxDiff (in, out, n / 5) > 0.05f);
        const float ratio = tu::rms (out, n / 2) / tu::rms (in, n / 2);
        CHECK (ratio > 0.5f && ratio < 1.5f);
    }
}

template <typename E>
void checkReprepareDifferentRates()
{
    E e;
    e.setParams (makeParams<E> (0.7f, 0.8f, 0.6f, 0.7f));

    for (double sr : { 44100.0, 96000.0, 48000.0 })
    {
        e.prepare (sr, 256, 2);
        juce::AudioBuffer<float> b (2, 8192);
        tu::fillNoise (b, 0.5f, 3);
        tu::processInBlocks (e, b, 256);
        CHECK (tu::allFinite (b));
    }
}
}

TEST(chorus_mix_zero_is_passthrough)       { checkMixZeroIsPassthrough<ChorusEngine>(); }
TEST(chorus_output_finite_and_bounded)     { checkFiniteAndBounded<ChorusEngine>(); }
TEST(chorus_modulation_changes_signal)     { checkModulationChangesSignal<ChorusEngine>(); }
TEST(chorus_reprepare_different_rate_is_finite) { checkReprepareDifferentRates<ChorusEngine>(); }

TEST(flanger_mix_zero_is_passthrough)      { checkMixZeroIsPassthrough<FlangerEngine>(); }
TEST(flanger_output_finite_and_bounded)    { checkFiniteAndBounded<FlangerEngine>(); }
TEST(flanger_modulation_changes_signal)    { checkModulationChangesSignal<FlangerEngine>(); }
TEST(flanger_reprepare_different_rate_is_finite) { checkReprepareDifferentRates<FlangerEngine>(); }

TEST(wow_mix_zero_is_passthrough)          { checkMixZeroIsPassthrough<TapeWowEngine>(); }
TEST(wow_output_finite_and_bounded)        { checkFiniteAndBounded<TapeWowEngine>(); }
TEST(wow_modulation_changes_signal)        { checkModulationChangesSignal<TapeWowEngine>(); }
TEST(wow_reprepare_different_rate_is_finite) { checkReprepareDifferentRates<TapeWowEngine>(); }
