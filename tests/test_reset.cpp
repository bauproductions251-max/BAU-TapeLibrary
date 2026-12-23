#include "TestHarness.h"
#include "TestUtil.h"
#include "DSP/EffectFactory.h"

namespace
{
EffectParams all (float v)
{
    EffectParams p;
    for (float& x : p.p)
        x = v;
    return p;
}
}

// A tape that has just been swapped in must sound as if it had been set up with its parameters from
// the start: reset() clears the state AND snaps every smoother to the current parameters. Otherwise
// delay time, filter cutoffs and the like sweep from stale values inside the crossfade.
// (Reverb is excluded: juce::dsp::Reverb smooths damping and feedback internally for ~10 ms and the
// API has no way to snap them; its pre-delay and mix are snapped.)
TEST(reset_snaps_engines_to_current_params)
{
    const EffectType types[] = { EffectType::Delay, EffectType::Chorus, EffectType::Flanger, EffectType::TapeWow,
                                 EffectType::Saturation, EffectType::RadioFilter, EffectType::Phaser, EffectType::EQ };

    for (EffectType type : types)
    {
        auto used = makeEffect (type);
        used->setParams (all (0.1f));
        used->prepare (48000.0, 512, 2);

        juce::AudioBuffer<float> warmup (2, 4096);
        tu::fillNoise (warmup, 0.3f, 1);
        tu::processInBlocks (*used, warmup, 512); // settle on the first parameter set, leave state behind

        used->setParams (all (0.9f));
        used->reset();

        auto fresh = makeEffect (type);
        fresh->setParams (all (0.9f));
        fresh->prepare (48000.0, 512, 2); // prepare() snaps to the parameters it was given

        juce::AudioBuffer<float> a (2, 4096), b;
        tu::fillNoise (a, 0.3f, 2);
        b.makeCopyOf (a);
        tu::processInBlocks (*used, a, 512);
        tu::processInBlocks (*fresh, b, 512);

        const bool same = tu::maxDiff (a, b) < 1.0e-5f;
        CHECK (same);
        if (! same) std::printf ("  engine: %s diff=%g\n", effectName (type), (double) tu::maxDiff (a, b));
    }
}
