#pragma once

#include "EffectTypes.h"
#include <cmath>
#include <vector>

// Tape-style soft clipper. p0 DRIVE 0..24 dB into tanh (makeup keeps the level of a moderate signal, about -12 dBFS, roughly constant),
// p1 TONE low-pass 1..16 kHz after the shaper, p2 MIX.
class SaturationEngine : public Effect
{
public:
    SaturationEngine() { setParams ({ { 0.4f, 0.7f, 0.6f, 0.0f } }); }

    void prepare (double sr, int /*maxBlock*/, int numChannels) override
    {
        sampleRate = sr;
        channels = juce::jmax (1, numChannels);
        lpState.assign ((size_t) channels, 0.0f);

        gainSmooth.reset (sr, 0.02);
        toneSmooth.reset (sr, 0.02);
        mixSmooth.reset (sr, 0.02);
        applyTargets (true);
    }

    void reset() override
    {
        std::fill (lpState.begin(), lpState.end(), 0.0f);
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

        for (int i = 0; i < n; ++i)
        {
            const float g = gainSmooth.getNextValue();
            const float a = toneSmooth.getNextValue();
            const float mix = mixSmooth.getNextValue();
            const float comp = kRef / std::tanh (g * kRef); // unity gain for a signal around kRef

            for (int ch = 0; ch < chs; ++ch)
            {
                float* data = buffer.getWritePointer (ch);
                const float dry = data[i];

                const float shaped = std::tanh (g * dry) * comp;
                lpState[(size_t) ch] += a * (shaped - lpState[(size_t) ch]);

                data[i] = dry * (1.0f - mix) + lpState[(size_t) ch] * mix;
            }
        }
    }

private:
    static constexpr float kRef = 0.25f; // reference level the makeup gain is matched to

    void applyTargets (bool snap)
    {
        const auto clamp01 = [] (float v) { return juce::jlimit (0.0f, 1.0f, v); };

        const float driveDb = clamp01 (params.p[0]) * 24.0f;
        const float g = std::pow (10.0f, driveDb / 20.0f);
        const float cutoff = 1000.0f * std::pow (16.0f, clamp01 (params.p[1]));
        const float a = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * cutoff / (float) sampleRate);
        const float mix = clamp01 (params.p[2]);

        if (snap)
        {
            gainSmooth.setCurrentAndTargetValue (g);
            toneSmooth.setCurrentAndTargetValue (a);
            mixSmooth.setCurrentAndTargetValue (mix);
        }
        else
        {
            gainSmooth.setTargetValue (g);
            toneSmooth.setTargetValue (a);
            mixSmooth.setTargetValue (mix);
        }
    }

    EffectParams params;
    double sampleRate = 44100.0;
    int channels = 2;
    std::vector<float> lpState;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gainSmooth, toneSmooth, mixSmooth;
};
