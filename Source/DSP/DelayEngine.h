#pragma once

#include "EffectTypes.h"
#include <cmath>

// Stereo delay with a feedback path low-pass. p0 TIME 20..1000 ms, p1 FEEDBACK 0..0.95,
// p2 MIX, p3 FILTER (low-pass 500 Hz..12 kHz in the feedback path).
class DelayEngine : public Effect
{
public:
    DelayEngine() { setParams ({ { 0.4f, 0.4f, 0.35f, 0.7f } }); }

    void prepare (double sr, int /*maxBlock*/, int numChannels) override
    {
        sampleRate = sr;
        channels = juce::jmax (1, numChannels);
        lineLength = (int) std::ceil (sr * 1.2) + 4;
        line.setSize (channels, lineLength);
        line.clear();
        lpState.assign ((size_t) channels, 0.0f);
        writePos = 0;

        timeSmooth.reset (sr, 0.02);
        feedbackSmooth.reset (sr, 0.02);
        mixSmooth.reset (sr, 0.02);
        lpSmooth.reset (sr, 0.02);
        applyTargets (true);
    }

    void reset() override
    {
        line.clear();
        std::fill (lpState.begin(), lpState.end(), 0.0f);
        writePos = 0;
        applyTargets (true); // a fresh start also starts at the current parameters, no sweep from stale values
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
        if (lineLength == 0 || chs == 0)
            return;

        for (int i = 0; i < n; ++i)
        {
            const float timeSamples = timeSmooth.getNextValue();
            const float fb = feedbackSmooth.getNextValue();
            const float mix = mixSmooth.getNextValue();
            const float a = lpSmooth.getNextValue();

            double readPos = (double) writePos - (double) timeSamples;
            if (readPos < 0.0)
                readPos += (double) lineLength;
            const int i0 = (int) readPos;
            const float frac = (float) (readPos - (double) i0);
            const int i1 = (i0 + 1) % lineLength;

            for (int ch = 0; ch < chs; ++ch)
            {
                float* data = buffer.getWritePointer (ch);
                float* l = line.getWritePointer (ch);

                const float delayed = l[i0] * (1.0f - frac) + l[i1] * frac;
                lpState[(size_t) ch] += a * (delayed - lpState[(size_t) ch]);

                const float dry = data[i];
                l[writePos] = dry + lpState[(size_t) ch] * fb;
                data[i] = dry * (1.0f - mix) + delayed * mix;
            }

            if (++writePos >= lineLength)
                writePos = 0;
        }
    }

private:
    void applyTargets (bool snap)
    {
        const float timeMs = 20.0f + params.p[0] * 980.0f;
        const float fb = juce::jlimit (0.0f, 1.0f, params.p[1]) * 0.95f;
        const float mix = juce::jlimit (0.0f, 1.0f, params.p[2]);
        const float cutoff = 500.0f * std::pow (24.0f, juce::jlimit (0.0f, 1.0f, params.p[3])); // 500..12000 Hz
        const float a = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * cutoff / (float) sampleRate);

        const float timeSamples = juce::jmin ((float) (lineLength - 3), timeMs * 0.001f * (float) sampleRate);

        if (snap)
        {
            timeSmooth.setCurrentAndTargetValue (timeSamples);
            feedbackSmooth.setCurrentAndTargetValue (fb);
            mixSmooth.setCurrentAndTargetValue (mix);
            lpSmooth.setCurrentAndTargetValue (a);
        }
        else
        {
            timeSmooth.setTargetValue (timeSamples);
            feedbackSmooth.setTargetValue (fb);
            mixSmooth.setTargetValue (mix);
            lpSmooth.setTargetValue (a);
        }
    }

    EffectParams params;
    double sampleRate = 44100.0;
    int channels = 2;
    int lineLength = 0;
    int writePos = 0;

    juce::AudioBuffer<float> line;
    std::vector<float> lpState;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> timeSmooth, feedbackSmooth, mixSmooth, lpSmooth;
};
