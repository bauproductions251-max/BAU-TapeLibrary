#include "TestHarness.h"
#include "UI/DeckModel.h"
#include "Presets/PresetManager.h"
#include "PluginProcessor.h"

namespace
{
// Records what a host would see: every value change and every gesture start/end, in order.
struct HostSpy : juce::AudioProcessorParameter::Listener
{
    explicit HostSpy (BAUProcessor& p)
    {
        for (auto* param : p.getParameters())
        {
            param->addListener (this);
            spied.add (param);
        }
    }
    ~HostSpy() override
    {
        for (auto* param : spied)
            param->removeListener (this);
    }

    void parameterValueChanged (int index, float) override { log.add ("set " + name (index)); }
    void parameterGestureChanged (int index, bool starting) override { log.add ((starting ? "begin " : "end ") + name (index)); }

    juce::String name (int index) const
    {
        return static_cast<juce::AudioProcessorParameterWithID*> (spied[index])->paramID;
    }
    int countOf (const juce::String& s) const
    {
        int n = 0;
        for (auto& l : log)
            n += (l == s) ? 1 : 0;
        return n;
    }
    int indexOf (const juce::String& s) const { return log.indexOf (s); }

    juce::StringArray log;
    juce::Array<juce::AudioProcessorParameter*> spied;
};
}

TEST(store_with_nothing_changed_writes_nothing)
{
    BAUProcessor p;
    DeckModel m;
    m.loadFrom (p.apvts); // as the editor does before every edit
    m.dropEffect (EffectType::Delay, -1);
    m.storeTo (p.apvts);

    HostSpy spy (p);
    m.loadFrom (p.apvts);
    m.selected = 0; // selecting a bay changes no parameter
    m.storeTo (p.apvts);
    CHECK (spy.log.isEmpty());
}

TEST(store_wraps_each_change_in_a_gesture_and_writes_type_after_params)
{
    BAUProcessor p;
    HostSpy spy (p);

    DeckModel m;
    m.loadFrom (p.apvts); // as the editor does before every edit
    m.dropEffect (EffectType::Delay, -1);
    m.storeTo (p.apvts);

    const int beginType = spy.indexOf ("begin slot1_type");
    const int setType = spy.indexOf ("set slot1_type");
    const int endType = spy.indexOf ("end slot1_type");
    CHECK (beginType >= 0 && beginType < setType && setType < endType);

    // Every set is bracketed by begin/end of the same parameter.
    for (const auto& l : spy.log)
        if (l.startsWith ("set "))
        {
            const auto id = l.substring (4);
            CHECK (spy.indexOf ("begin " + id) >= 0 && spy.indexOf ("begin " + id) < spy.indexOf (l));
            CHECK (spy.indexOf ("end " + id) > spy.indexOf (l));
        }

    // The type comes after the four parameters it belongs with, so the audio thread never sees the
    // new type with the previous tape's parameters.
    for (int k = 1; k <= 4; ++k)
    {
        const int idx = spy.indexOf ("set slot1_p" + juce::String (k));
        if (idx >= 0)
            CHECK (idx < setType);
    }
}

TEST(store_only_writes_the_slots_that_changed)
{
    BAUProcessor p;
    DeckModel m;
    m.loadFrom (p.apvts); // as the editor does before every edit
    m.dropEffect (EffectType::Delay, -1);
    m.dropEffect (EffectType::Reverb, -1);
    m.storeTo (p.apvts);

    HostSpy spy (p);
    m.loadFrom (p.apvts);
    m.params[1].p[0] = 0.9f; // a knob on the second tape
    m.storeTo (p.apvts);

    CHECK (spy.countOf ("set slot2_p1") == 1);
    for (const auto& l : spy.log)
        CHECK (! l.contains ("slot1_") && ! l.contains ("slot3_") && ! l.contains ("slot4_"));
}

TEST(applyPreset_writes_params_before_type_inside_gestures)
{
    BAUProcessor p;
    HostSpy spy (p);
    applyPreset (p.apvts, presets()[0]); // MIDNIGHT

    for (int slot = 1; slot <= 2; ++slot)
    {
        const auto s = "slot" + juce::String (slot) + "_";
        const int setType = spy.indexOf ("set " + s + "type");
        CHECK (setType >= 0);
        CHECK (spy.indexOf ("begin " + s + "type") < setType);
        CHECK (spy.indexOf ("end " + s + "type") > setType);
        for (int k = 1; k <= 4; ++k)
        {
            const int idx = spy.indexOf ("set " + s + "p" + juce::String (k));
            if (idx >= 0)
                CHECK (idx < setType);
        }
    }
}

TEST(play_and_stop_go_through_a_gesture)
{
    BAUProcessor p;
    HostSpy spy (p);
    setPlayParam (p.apvts, false);

    const int b = spy.indexOf ("begin play"), s = spy.indexOf ("set play"), e = spy.indexOf ("end play");
    CHECK (b >= 0 && b < s && s < e);

    // Setting what it already is writes nothing.
    spy.log.clear();
    setPlayParam (p.apvts, false);
    CHECK (spy.log.isEmpty());
}
