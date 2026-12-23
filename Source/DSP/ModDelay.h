#pragma once

#include "EffectTypes.h"
#include <cmath>
#include <vector>

// Shared core of chorus, flanger and tape wow: a short delay line whose read position
// is modulated by a sine LFO (phase-offset per channel for stereo width).
struct ModConfig
{
    float baseMs;        // centre delay
    float depthMs;       // maximum modulation excursion (scaled by the DEPTH parameter)
    float rateMinHz;
    float rateMaxHz;
    float maxFeedback;   // 0 when the effect has no feedback
    int feedbackIndex;   // parameter index of FEEDBACK, or -1
    int mixIndex;        // parameter index of MIX
    double stereoPhase;  // LFO phase offset of channel 1 relative to channel 0, in cycles
};

class ModDelayEffect : public Effect
{
public:
    explicit ModDelayEffect (const ModConfig& c) : cfg (c)
    {
        EffectParams defaults;
        defaults.p[0] = 0.4f;
        defaults.p[1] = 0.5f;
        if (cfg.feedbackIndex >= 0) defaults.p[cfg.feedbackIndex] = 0.3f;
        defaults.p[cfg.mixIndex] = 0.5f;
        setParams (defaults);
    }

    void prepare (double sr, int /*maxBlock*/, int numChannels) override
    {
        sampleRate = sr;
        channels = juce::jmax (1, numChannels);
        lineLength = (int) std::ceil (0.05 * sr) + 4; // 50 ms covers base + depth for every config
        line.setSize (channels, lineLength);
        line.clear();
        writePos = 0;

        phase.assign ((size_t) channels, 0.0);
        for (int ch = 0; ch < channels; ++ch)
            phase[(size_t) ch] = std::fmod (cfg.stereoPhase * (double) ch, 1.0);

        depthSmooth.reset (sr, 0.02);
        mixSmooth.reset (sr, 0.02);
        feedbackSmooth.reset (sr, 0.02);
        applyTargets (true);
    }

    void reset() override
    {
        line.clear();
        writePos = 0;
        for (int ch = 0; ch < channels; ++ch)
            phase[(size_t) ch] = std::fmod (cfg.stereoPhase * (double) ch, 1.0);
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
        if (lineLength == 0 || chs == 0)
            return;

        const double phaseInc = rateHz / sampleRate;
        const float samplesPerMs = (float) (sampleRate * 0.001);

        for (int i = 0; i < n; ++i)
        {
            const float depthMs = depthSmooth.getNextValue() * cfg.depthMs;
            const float mix = mixSmooth.getNextValue();
            const float fb = feedbackSmooth.getNextValue();

            for (int ch = 0; ch < chs; ++ch)
            {
                float* data = buffer.getWritePointer (ch);
                float* l = line.getWritePointer (ch);

                const float lfo = (float) std::sin (juce::MathConstants<double>::twoPi * phase[(size_t) ch]);
                const float delaySamples = (cfg.baseMs + lfo * depthMs) * samplesPerMs;

                float readPos = (float) writePos - delaySamples;
                if (readPos < 0.0f)
                    readPos += (float) lineLength;
                const int i0 = juce::jlimit (0, lineLength - 1, (int) readPos);
                const float frac = readPos - (float) i0;
                const int i1 = (i0 + 1) % lineLength;
                const float delayed = l[i0] * (1.0f - frac) + l[i1] * frac;

                const float dry = data[i];
                l[writePos] = dry + delayed * fb;
                data[i] = dry * (1.0f - mix) + delayed * mix;

                phase[(size_t) ch] += phaseInc;
                if (phase[(size_t) ch] >= 1.0)
                    phase[(size_t) ch] -= 1.0;
            }

            if (++writePos >= lineLength)
                writePos = 0;
        }
    }

private:
    void applyTargets (bool snap)
    {
        const auto clamp01 = [] (float v) { return juce::jlimit (0.0f, 1.0f, v); };

        rateHz = (double) (cfg.rateMinHz + clamp01 (params.p[0]) * (cfg.rateMaxHz - cfg.rateMinHz));
        const float depth = clamp01 (params.p[1]);
        const float mix = clamp01 (params.p[cfg.mixIndex]);
        const float fb = cfg.feedbackIndex >= 0 ? clamp01 (params.p[cfg.feedbackIndex]) * cfg.maxFeedback : 0.0f;

        if (snap)
        {
            depthSmooth.setCurrentAndTargetValue (depth);
            mixSmooth.setCurrentAndTargetValue (mix);
            feedbackSmooth.setCurrentAndTargetValue (fb);
        }
        else
        {
            depthSmooth.setTargetValue (depth);
            mixSmooth.setTargetValue (mix);
            feedbackSmooth.setTargetValue (fb);
        }
    }

    ModConfig cfg;
    EffectParams params;
    double sampleRate = 44100.0;
    double rateHz = 1.0;
    int channels = 2;
    int lineLength = 0;
    int writePos = 0;

    juce::AudioBuffer<float> line;
    std::vector<double> phase;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> depthSmooth, mixSmooth, feedbackSmooth;
};
