#pragma once

#include "EffectTypes.h"
#include "Biquad.h"
#include <vector>

// Band-pass "small radio" colour. p0 CENTER 300..3000 Hz (log), p1 WIDTH, p2 MIX.
// WIDTH maps straight to Q = 0.4 + p1 * 3.6, so higher values give a narrower, more resonant band.
class RadioFilterEngine : public Effect
{
public:
    RadioFilterEngine() { setParams ({ { 0.5f, 0.4f, 0.8f, 0.0f } }); }

    void prepare (double sr, int /*maxBlock*/, int numChannels) override
    {
        sampleRate = sr;
        channels = juce::jmax (1, numChannels);
        states.assign ((size_t) channels, BiquadState());

        freqSmooth.reset (sr, 0.03);
        qSmooth.reset (sr, 0.03);
        mixSmooth.reset (sr, 0.02);
        applyTargets (true);
        coeffs = rbj::bandpass (sampleRate, freqSmooth.getTargetValue(), qSmooth.getTargetValue());
    }

    void reset() override
    {
        for (auto& s : states)
            s.reset();
        applyTargets (true);
        coeffs = rbj::bandpass (sampleRate, freqSmooth.getTargetValue(), qSmooth.getTargetValue());
    }

    void setParams (const EffectParams& p) override
    {
        params = p;
        applyTargets (false);
    }

    void process (juce::AudioBuffer<float>& buffer) override
    {
        const int n = buffer.getNumSamples();
        const int chs = juce::jmin (buffer.getNumChannels(), channels);
        constexpr int chunk = 16;

        for (int start = 0; start < n; start += chunk)
        {
            const int len = juce::jmin (chunk, n - start);

            if (freqSmooth.isSmoothing() || qSmooth.isSmoothing())
            {
                const float f = freqSmooth.skip (len);
                const float q = qSmooth.skip (len);
                coeffs = rbj::bandpass (sampleRate, f, q);
            }

            for (int i = start; i < start + len; ++i)
            {
                const float mix = mixSmooth.getNextValue();
                for (int ch = 0; ch < chs; ++ch)
                {
                    float* data = buffer.getWritePointer (ch);
                    const float dry = data[i];
                    const float wet = states[(size_t) ch].process (coeffs, dry);
                    data[i] = dry * (1.0f - mix) + wet * mix;
                }
            }
        }
    }

private:
    void applyTargets (bool snap)
    {
        const auto clamp01 = [] (float v) { return juce::jlimit (0.0f, 1.0f, v); };

        const float f = 300.0f * std::pow (10.0f, clamp01 (params.p[0])); // 300..3000 Hz
        const float q = 0.4f + clamp01 (params.p[1]) * 3.6f;
        const float mix = clamp01 (params.p[2]);

        if (snap)
        {
            freqSmooth.setCurrentAndTargetValue (f);
            qSmooth.setCurrentAndTargetValue (q);
            mixSmooth.setCurrentAndTargetValue (mix);
        }
        else
        {
            freqSmooth.setTargetValue (f);
            qSmooth.setTargetValue (q);
            mixSmooth.setTargetValue (mix);
        }
    }

    EffectParams params;
    double sampleRate = 44100.0;
    int channels = 2;
    BiquadCoeffs coeffs;
    std::vector<BiquadState> states;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> freqSmooth, qSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> mixSmooth;
};
