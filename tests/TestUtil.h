#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

namespace tu
{
inline void fillNoise (juce::AudioBuffer<float>& b, float amp, int seed = 1)
{
    juce::Random r (seed);
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
            b.setSample (ch, i, (r.nextFloat() * 2.0f - 1.0f) * amp);
}

inline void fillSine (juce::AudioBuffer<float>& b, double freq, double sampleRate, float amp = 0.5f)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
            b.setSample (ch, i, amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * freq * i / sampleRate));
}

inline bool allFinite (const juce::AudioBuffer<float>& b)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (ch, i)))
                return false;
    return true;
}

inline float peak (const juce::AudioBuffer<float>& b)
{
    return b.getMagnitude (0, b.getNumSamples());
}

inline float rms (const juce::AudioBuffer<float>& b, int start = 0, int len = -1)
{
    if (len < 0) len = b.getNumSamples() - start;
    double acc = 0.0;
    int n = 0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = start; i < start + len; ++i, ++n)
            acc += (double) b.getSample (ch, i) * b.getSample (ch, i);
    return (float) std::sqrt (acc / juce::jmax (1, n));
}

inline float maxDiff (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, int start = 0)
{
    float d = 0.0f;
    for (int ch = 0; ch < a.getNumChannels(); ++ch)
        for (int i = start; i < a.getNumSamples(); ++i)
            d = juce::jmax (d, std::abs (a.getSample (ch, i) - b.getSample (ch, i)));
    return d;
}

// Runs an effect over a buffer in blocks of `blockSize` samples (last block may be shorter).
template <typename E>
void processInBlocks (E& effect, juce::AudioBuffer<float>& buffer, int blockSize)
{
    const int total = buffer.getNumSamples();
    for (int start = 0; start < total; start += blockSize)
    {
        const int len = juce::jmin (blockSize, total - start);
        juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), start, len);
        effect.process (view);
    }
}
} // namespace tu
