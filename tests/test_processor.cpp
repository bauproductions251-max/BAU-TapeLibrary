#include "TestHarness.h"
#include "TestUtil.h"
#include "PluginProcessor.h"

namespace
{
void setChoice (BAUProcessor& p, const juce::String& id, int index)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 ((float) index));
}

void setNormalized (BAUProcessor& p, const juce::String& id, float v)
{
    p.apvts.getParameter (id)->setValueNotifyingHost (v);
}

// Runs `blocks` blocks of noise through the processor and returns the last block's input and output.
void run (BAUProcessor& p, int blocks, juce::AudioBuffer<float>& lastIn, juce::AudioBuffer<float>& lastOut)
{
    juce::MidiBuffer midi;
    for (int i = 0; i < blocks; ++i)
    {
        lastIn.setSize (2, 512);
        tu::fillNoise (lastIn, 0.5f, i + 1);
        lastOut.makeCopyOf (lastIn);
        p.processBlock (lastOut, midi);
    }
}
}

TEST(processor_has_expected_parameter_ids)
{
    BAUProcessor p;
    for (int n = 1; n <= 4; ++n)
    {
        CHECK (p.apvts.getParameter ("slot" + juce::String (n) + "_type") != nullptr);
        for (int k = 1; k <= 4; ++k)
            CHECK (p.apvts.getParameter ("slot" + juce::String (n) + "_p" + juce::String (k)) != nullptr);
    }
    CHECK (p.apvts.getParameter ("play") != nullptr);
    CHECK (p.apvts.getRawParameterValue ("play")->load() > 0.5f); // starts in PLAY
}

TEST(processor_play_applies_chain)
{
    BAUProcessor p;
    p.prepareToPlay (48000.0, 512);
    setChoice (p, "slot1_type", (int) EffectType::Saturation);
    setNormalized (p, "slot1_p1", 1.0f); // DRIVE
    setNormalized (p, "slot1_p2", 1.0f); // TONE
    setNormalized (p, "slot1_p3", 1.0f); // MIX

    juce::AudioBuffer<float> in, out;
    run (p, 20, in, out);
    CHECK (tu::maxDiff (in, out) > 0.05f);
    CHECK (tu::allFinite (out));
}

TEST(processor_stop_is_passthrough)
{
    BAUProcessor p;
    p.prepareToPlay (48000.0, 512);
    setChoice (p, "slot1_type", (int) EffectType::Saturation);
    setNormalized (p, "slot1_p1", 1.0f);
    setNormalized (p, "slot1_p3", 1.0f);
    setNormalized (p, "play", 0.0f);

    juce::AudioBuffer<float> in, out;
    run (p, 20, in, out); // the 20 ms crossfade has long finished
    CHECK (tu::maxDiff (in, out) < 1.0e-6f);
}

TEST(processor_handles_a_real_mono_bus_and_odd_block_sizes)
{
    BAUProcessor p;

    juce::AudioProcessor::BusesLayout mono;
    mono.inputBuses.add (juce::AudioChannelSet::mono());
    mono.outputBuses.add (juce::AudioChannelSet::mono());
    CHECK (p.setBusesLayout (mono));
    CHECK (p.getMainBusNumInputChannels() == 1);

    p.prepareToPlay (44100.0, 256);
    setChoice (p, "slot1_type", (int) EffectType::Saturation);
    setNormalized (p, "slot1_p1", 1.0f);
    setNormalized (p, "slot1_p3", 1.0f);
    setChoice (p, "slot2_type", (int) EffectType::Reverb);
    setNormalized (p, "slot2_p3", 1.0f);

    juce::MidiBuffer midi;
    float changed = 0.0f;
    for (int size : { 1, 7, 256, 1000, 1 })
    {
        juce::AudioBuffer<float> b (1, size), before;
        tu::fillNoise (b, 0.5f);
        before.makeCopyOf (b);
        p.processBlock (b, midi);
        CHECK (tu::allFinite (b));
        changed = juce::jmax (changed, tu::maxDiff (before, b));
    }
    CHECK (changed > 0.01f); // the chain really processed the mono channel
}

namespace
{
// Largest sample-to-sample step of the processor output for a 220 Hz sine, optionally toggling PLAY.
float maxStep (bool toggle)
{
    BAUProcessor p;
    p.prepareToPlay (48000.0, 512);
    setChoice (p, "slot1_type", (int) EffectType::Saturation);
    setNormalized (p, "slot1_p1", 0.5f); // DRIVE
    setNormalized (p, "slot1_p2", 1.0f); // TONE
    setNormalized (p, "slot1_p3", 1.0f); // MIX: wet differs clearly from dry (0.46 apart at the peaks)

    juce::MidiBuffer midi;
    juce::AudioBuffer<float> b (2, 512);
    float last = 0.0f, worst = 0.0f;
    long long n = 0;

    for (int block = 0; block < 30; ++block)
    {
        if (toggle && block == 10) setNormalized (p, "play", 0.0f); // STOP
        if (toggle && block == 20) setNormalized (p, "play", 1.0f); // PLAY again

        for (int i = 0; i < 512; ++i, ++n)
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, 0.5f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * (double) n / 48000.0));

        p.processBlock (b, midi);

        for (int i = 0; i < 512; ++i)
        {
            const float s = b.getSample (0, i);
            if (block > 0 || i > 0)
                worst = juce::jmax (worst, std::abs (s - last));
            last = s;
        }
    }
    return worst;
}
}

TEST(processor_play_stop_transitions_have_no_click)
{
    const float steady = maxStep (false);
    const float toggled = maxStep (true);

    // A hard switch between dry and wet would add a step of 0.2+ on top of the signal's own slope.
    CHECK (toggled < steady + 0.05f);
}

namespace
{
juce::MemoryBlock xmlBlob (const juce::String& xml)
{
    // Same layout as AudioProcessor::copyXmlToBinary: magic, length, UTF-8 text, terminator.
    const auto length = (int) xml.getNumBytesAsUTF8();
    juce::MemoryBlock block ((size_t) length + 9, true);
    auto* d = static_cast<char*> (block.getData());
    juce::ByteOrder::littleEndianInt (d); // (documenting the offsets below)
    const juce::uint32 magic = 0x21324356u;
    for (int i = 0; i < 4; ++i)
    {
        d[i] = (char) ((magic >> (8 * i)) & 0xffu);
        d[4 + i] = (char) (((juce::uint32) length >> (8 * i)) & 0xffu);
    }
    xml.copyToUTF8 (d + 8, (size_t) length + 1);
    return block;
}
}

TEST(restore_junk_leaves_the_current_state_untouched)
{
    BAUProcessor p;
    setChoice (p, "slot1_type", (int) EffectType::Chorus);
    setNormalized (p, "slot1_p1", 0.8f);

    const char junk[] = "this is not a valid plugin state";
    CHECK (! p.restoreState (nullptr, 0));
    CHECK (! p.restoreState (junk, (int) sizeof (junk)));

    const auto wrongTag = xmlBlob ("<OTHER><PARAM id=\"slot1_type\" value=\"5\"/></OTHER>");
    CHECK (! p.restoreState (wrongTag.getData(), (int) wrongTag.getSize()));

    CHECK ((int) p.apvts.getRawParameterValue ("slot1_type")->load() == (int) EffectType::Chorus);
    CHECK (std::abs (p.apvts.getRawParameterValue ("slot1_p1")->load() - 0.8f) < 1.0e-4f);
}

TEST(restore_sparse_state_resets_the_missing_parameters_to_defaults)
{
    BAUProcessor p; // a reused instance: it already has a chain loaded
    setChoice (p, "slot2_type", (int) EffectType::Delay);
    setNormalized (p, "slot2_p1", 0.9f);

    const auto sparse = xmlBlob ("<STATE><PARAM id=\"play\" value=\"0\"/></STATE>");
    CHECK (p.restoreState (sparse.getData(), (int) sparse.getSize()));

    CHECK (p.apvts.getRawParameterValue ("play")->load() < 0.5f);                                // what the state said
    CHECK ((int) p.apvts.getRawParameterValue ("slot2_type")->load() == (int) EffectType::None); // what it did not say
    CHECK (std::abs (p.apvts.getRawParameterValue ("slot2_p1")->load() - 0.5f) < 1.0e-4f);
}

TEST(restore_out_of_range_values_are_clamped)
{
    BAUProcessor p;
    const auto wild = xmlBlob ("<STATE><PARAM id=\"slot1_type\" value=\"99\"/><PARAM id=\"slot2_p1\" value=\"7.5\"/></STATE>");
    CHECK (p.restoreState (wild.getData(), (int) wild.getSize()));

    const int type = (int) p.apvts.getRawParameterValue ("slot1_type")->load();
    CHECK (type >= 0 && type < kNumEffectTypes);
    const float v = p.apvts.getRawParameterValue ("slot2_p1")->load();
    CHECK (v >= 0.0f && v <= 1.0f);
}

TEST(state_roundtrip_restores_chain)
{
    BAUProcessor a;
    setChoice (a, "slot2_type", (int) EffectType::Chorus);
    setNormalized (a, "slot2_p1", 0.25f);
    juce::MemoryBlock state;
    a.getStateInformation (state);
    CHECK (state.getSize() > 0);

    BAUProcessor b;
    CHECK (b.restoreState (state.getData(), (int) state.getSize()));
    CHECK ((int) b.apvts.getRawParameterValue ("slot2_type")->load() == (int) EffectType::Chorus);
    CHECK (std::abs (b.apvts.getRawParameterValue ("slot2_p1")->load() - 0.25f) < 1.0e-4f);
}
