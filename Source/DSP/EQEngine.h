#pragma once

#include "EffectTypes.h"
#include "Biquad.h"
#include <vector>

// Three-band EQ used by the OLD RADIO preset. p0 LOW shelf @200 Hz, p1 MID peak @1 kHz (Q 0.7),
// p2 HIGH shelf @4 kHz; each +-12 dB, 0.5 = flat.
class EQEngine : public Effect
{
public:
    EQEngine() { setParams ({ { 0.5f, 0.5f, 0.5f, 0.0f } }); }

    void prepare (double sr, int /*maxBlock*/, int numChannels) override
    {
        sampleRate = sr;
        channels = juce::jmax (1, numChannels);
        states.assign ((size_t) channels * 3, BiquadState());

        for (auto* s : { &lowSmooth, &midSmooth, &highSmooth })
            s->reset (sr, 0.03);
        applyTargets (true);
        updateCoeffs (lowSmooth.getTargetValue(), midSmooth.getTargetValue(), highSmooth.getTargetValue());
    }

    void reset() override
    {
        for (auto& s : states)
            s.reset();
        applyTargets (true);
        updateCoeffs (lowSmooth.getTargetValue(), midSmooth.getTargetValue(), highSmooth.getTargetValue());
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

            if (lowSmooth.isSmoothing() || midSmooth.isSmoothing() || highSmooth.isSmoothing())
                updateCoeffs (lowSmooth.skip (len), midSmooth.skip (len), highSmooth.skip (len));

            for (int ch = 0; ch < chs; ++ch)
            {
                float* data = buffer.getWritePointer (ch);
                BiquadState* st = &states[(size_t) ch * 3];
                for (int i = start; i < start + len; ++i)
                {
                    float x = data[i];
                    x = st[0].process (low, x);
                    x = st[1].process (mid, x);
                    x = st[2].process (high, x);
                    data[i] = x;
                }
            }
        }
    }

private:
    static float toDb (float p) { return (juce::jlimit (0.0f, 1.0f, p) - 0.5f) * 24.0f; }

    void applyTargets (bool snap)
    {
        const float l = toDb (params.p[0]), m = toDb (params.p[1]), h = toDb (params.p[2]);
        if (snap)
        {
            lowSmooth.setCurrentAndTargetValue (l);
            midSmooth.setCurrentAndTargetValue (m);
            highSmooth.setCurrentAndTargetValue (h);
        }
        else
        {
            lowSmooth.setTargetValue (l);
            midSmooth.setTargetValue (m);
            highSmooth.setTargetValue (h);
        }
    }

    void updateCoeffs (float lowDb, float midDb, float highDb)
    {
        low = rbj::lowShelf (sampleRate, 200.0, lowDb);
        mid = rbj::peaking (sampleRate, 1000.0, 0.7, midDb);
        high = rbj::highShelf (sampleRate, 4000.0, highDb);
    }

    EffectParams params;
    double sampleRate = 44100.0;
    int channels = 2;
    BiquadCoeffs low, mid, high;
    std::vector<BiquadState> states;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> lowSmooth, midSmooth, highSmooth;
};
