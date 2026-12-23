#pragma once

#include "EffectTypes.h"
#include <juce_dsp/juce_dsp.h>
#include <cmath>

// Reverb built on juce::dsp::Reverb (Freeverb). The engine applies its own pre-delay and equal-power
// dry/wet mix so MIX = 0 is a bit-exact bypass.
//   p0 SIZE    -> pre-delay 0..60 ms on the wet path and stereo width 0.2..1.0
//   p1 DECAY   -> roomSize 0.2..0.98 (tail length)
//   p2 MIX     -> equal-power crossfade (cos/sin)
//   p3 DAMPING -> damping 0..1
// Only the first two channels are processed; any extra channels pass through untouched.
class ReverbEngine : public Effect
{
public:
    ReverbEngine() { setParams ({ { 0.5f, 0.5f, 0.3f, 0.5f } }); }

    void prepare (double sr, int maxBlock, int numChannels) override
    {
        sampleRate = sr;
        maxBlockSize = juce::jmax (1, maxBlock);
        channels = juce::jlimit (1, 2, numChannels);

        juce::dsp::ProcessSpec spec { sr, (juce::uint32) maxBlockSize, (juce::uint32) channels };
        reverb.prepare (spec);
        reverb.reset();
        reverb.setParameters (reverbParams); // keep the values across a sample-rate change

        wet.setSize (channels, maxBlockSize);
        wet.clear();
        preLength = (int) std::ceil (0.07 * sr) + 4;
        pre.setSize (channels, preLength);
        pre.clear();
        preWrite = 0;

        mixSmooth.reset (sr, 0.02);
        preSmooth.reset (sr, 0.05);
        applyTargets (true);
    }

    void reset() override
    {
        reverb.reset();
        pre.clear();
        wet.clear();
        preWrite = 0;
        applyTargets (true);
    }

    void setParams (const EffectParams& p) override
    {
        params = p;
        applyTargets (false);
    }

    void process (juce::AudioBuffer<float>& buffer) override
    {
        const int total = buffer.getNumSamples();
        const int chs = juce::jmin (buffer.getNumChannels(), channels);
        if (preLength == 0 || chs == 0)
            return;

        for (int start = 0; start < total; start += maxBlockSize)
        {
            const int len = juce::jmin (maxBlockSize, total - start);

            // 1) pre-delayed copy of the input into the wet buffer
            for (int i = 0; i < len; ++i)
            {
                const float preSamples = preSmooth.getNextValue();
                float readPos = (float) preWrite - preSamples;
                if (readPos < 0.0f)
                    readPos += (float) preLength;
                const int i0 = juce::jlimit (0, preLength - 1, (int) readPos);
                const float frac = readPos - (float) i0;
                const int i1 = (i0 + 1) % preLength;

                for (int ch = 0; ch < chs; ++ch)
                {
                    float* p = pre.getWritePointer (ch);
                    p[preWrite] = buffer.getSample (ch, start + i);
                    wet.setSample (ch, i, p[i0] * (1.0f - frac) + p[i1] * frac);
                }

                if (++preWrite >= preLength)
                    preWrite = 0;
            }

            // 2) reverb on the wet copy (dry level is zero inside the reverb)
            juce::dsp::AudioBlock<float> block (wet.getArrayOfWritePointers(), (size_t) chs, (size_t) len);
            reverb.process (juce::dsp::ProcessContextReplacing<float> (block));

            // 3) equal-power mix back into the buffer
            for (int i = 0; i < len; ++i)
            {
                const float mix = mixSmooth.getNextValue();
                const float dryGain = std::cos (mix * juce::MathConstants<float>::halfPi);
                const float wetGain = std::sin (mix * juce::MathConstants<float>::halfPi);

                for (int ch = 0; ch < chs; ++ch)
                {
                    float* data = buffer.getWritePointer (ch);
                    data[start + i] = data[start + i] * dryGain + wet.getSample (ch, i) * wetGain;
                }
            }
        }
    }

private:
    void applyTargets (bool snap)
    {
        const auto clamp01 = [] (float v) { return juce::jlimit (0.0f, 1.0f, v); };

        const float size = clamp01 (params.p[0]);
        const float decay = clamp01 (params.p[1]);
        const float mix = clamp01 (params.p[2]);
        const float damping = clamp01 (params.p[3]);

        reverbParams.roomSize = 0.2f + decay * 0.78f;
        reverbParams.damping = damping;
        reverbParams.width = 0.2f + size * 0.8f;
        reverbParams.wetLevel = 0.33f; // about unity gain inside juce::Reverb
        reverbParams.dryLevel = 0.0f;
        reverbParams.freezeMode = 0.0f;
        reverb.setParameters (reverbParams);

        const float preSamples = juce::jmin ((float) (preLength > 4 ? preLength - 4 : 0),
                                             size * 0.060f * (float) sampleRate);
        if (snap)
        {
            mixSmooth.setCurrentAndTargetValue (mix);
            preSmooth.setCurrentAndTargetValue (preSamples);
        }
        else
        {
            mixSmooth.setTargetValue (mix);
            preSmooth.setTargetValue (preSamples);
        }
    }

    EffectParams params;
    juce::dsp::Reverb reverb;
    juce::dsp::Reverb::Parameters reverbParams;
    double sampleRate = 44100.0;
    int maxBlockSize = 512;
    int channels = 2;
    int preLength = 0;
    int preWrite = 0;

    juce::AudioBuffer<float> wet, pre;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> mixSmooth, preSmooth;
};
