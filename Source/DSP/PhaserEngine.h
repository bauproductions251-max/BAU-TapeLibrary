#pragma once

#include "EffectTypes.h"
#include <cmath>
#include <vector>

// Six first-order all-pass stages swept by a sine LFO.
// p0 RATE 0.05..3 Hz, p1 DEPTH (sweep of +-2.5 octaves around 700 Hz), p2 FEEDBACK (max 0.85), p3 MIX.
class PhaserEngine : public Effect
{
public:
    static constexpr int kStages = 6;

    PhaserEngine() { setParams ({ { 0.3f, 0.6f, 0.4f, 0.5f } }); }

    void prepare (double sr, int /*maxBlock*/, int numChannels) override
    {
        sampleRate = sr;
        channels = juce::jmax (1, numChannels);
        z.assign ((size_t) (channels * kStages), 0.0f);
        fbState.assign ((size_t) channels, 0.0f);
        coef.assign ((size_t) channels, 0.0f);
        phase.assign ((size_t) channels, 0.0);
        for (int ch = 0; ch < channels; ++ch)
            phase[(size_t) ch] = 0.25 * ch;

        depthSmooth.reset (sr, 0.02);
        fbSmooth.reset (sr, 0.02);
        mixSmooth.reset (sr, 0.02);
        applyTargets (true);
    }

    void reset() override
    {
        std::fill (z.begin(), z.end(), 0.0f);
        std::fill (fbState.begin(), fbState.end(), 0.0f);
        for (int ch = 0; ch < channels; ++ch)
            phase[(size_t) ch] = 0.25 * ch;
        applyTargets (true);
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
        constexpr int chunk = 8;
        const double phaseInc = rateHz / sampleRate;

        for (int start = 0; start < n; start += chunk)
        {
            const int len = juce::jmin (chunk, n - start);
            const float depth = depthSmooth.skip (len);

            for (int ch = 0; ch < chs; ++ch)
            {
                const float lfo = (float) std::sin (2.0 * 3.14159265358979323846 * phase[(size_t) ch]);
                float f = 700.0f * std::exp2 (lfo * depth * 2.5f);
                f = juce::jlimit (30.0f, (float) (sampleRate * 0.45), f);
                const float t = std::tan (3.14159265f * f / (float) sampleRate);
                coef[(size_t) ch] = (t - 1.0f) / (t + 1.0f);

                phase[(size_t) ch] += phaseInc * len;
                phase[(size_t) ch] -= std::floor (phase[(size_t) ch]);
            }

            for (int i = start; i < start + len; ++i)
            {
                const float fb = fbSmooth.getNextValue();
                const float mix = mixSmooth.getNextValue();

                for (int ch = 0; ch < chs; ++ch)
                {
                    float* data = buffer.getWritePointer (ch);
                    float* zc = &z[(size_t) (ch * kStages)];
                    const float a = coef[(size_t) ch];

                    const float dry = data[i];
                    float x = dry + fbState[(size_t) ch] * fb;
                    for (int s = 0; s < kStages; ++s)
                    {
                        const float y = a * x + zc[s];
                        zc[s] = x - a * y;
                        x = y;
                    }

                    fbState[(size_t) ch] = x;
                    data[i] = dry * (1.0f - mix) + x * mix;
                }
            }
        }
    }

private:
    void applyTargets (bool snap)
    {
        const auto clamp01 = [] (float v) { return juce::jlimit (0.0f, 1.0f, v); };

        rateHz = 0.05 + (double) clamp01 (params.p[0]) * 2.95;
        const float depth = clamp01 (params.p[1]);
        const float fb = clamp01 (params.p[2]) * 0.85f;
        const float mix = clamp01 (params.p[3]);

        if (snap)
        {
            depthSmooth.setCurrentAndTargetValue (depth);
            fbSmooth.setCurrentAndTargetValue (fb);
            mixSmooth.setCurrentAndTargetValue (mix);
        }
        else
        {
            depthSmooth.setTargetValue (depth);
            fbSmooth.setTargetValue (fb);
            mixSmooth.setTargetValue (mix);
        }
    }

    EffectParams params;
    double sampleRate = 44100.0;
    double rateHz = 0.5;
    int channels = 2;
    std::vector<float> z, fbState, coef;
    std::vector<double> phase;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> depthSmooth, fbSmooth, mixSmooth;
};
