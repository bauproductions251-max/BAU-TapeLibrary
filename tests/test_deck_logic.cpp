#include "TestHarness.h"
#include "UI/DeckModel.h"
#include "UI/Materials.h"
#include "PluginProcessor.h"

namespace
{
using E = EffectType;

void fill (DeckModel& d, std::initializer_list<EffectType> types)
{
    for (auto t : types)
        d.dropEffect (t, -1);
}

void setParam (BAUProcessor& p, const juce::String& id, float normalized)
{
    p.apvts.getParameter (id)->setValueNotifyingHost (normalized);
}
}

TEST(drop_on_main_fills_first_free)
{
    DeckModel d;
    CHECK (d.dropEffect (E::Reverb, -1) == 0);
    CHECK (d.dropEffect (E::Delay, -1) == 1);
    CHECK (d.slots[0] == E::Reverb);
    CHECK (d.slots[1] == E::Delay);
    CHECK (d.count() == 2);
    CHECK (d.selected == 1); // the tape that just went in is the selected one
}

TEST(drop_on_full_replaces_selected)
{
    DeckModel d;
    fill (d, { E::Reverb, E::Delay, E::Chorus, E::Saturation });
    CHECK (d.count() == 4);

    d.selected = 1;
    CHECK (d.dropEffect (E::Phaser, -1) == 1); // a fifth effect is never rejected
    CHECK (d.slots[0] == E::Reverb);
    CHECK (d.slots[1] == E::Phaser);
    CHECK (d.slots[2] == E::Chorus);
    CHECK (d.slots[3] == E::Saturation);
    CHECK (d.count() == 4);
    CHECK (d.selected == 1);
}

TEST(drop_on_bay_replaces_that_slot)
{
    DeckModel d;
    fill (d, { E::Reverb, E::Delay });

    CHECK (d.dropEffect (E::Chorus, 0) == 0);
    CHECK (d.slots[0] == E::Chorus);
    CHECK (d.slots[1] == E::Delay);
    CHECK (d.selected == 0);
}

TEST(drop_on_empty_bay_appends_keeping_chain_compact)
{
    DeckModel d;
    fill (d, { E::Reverb });

    CHECK (d.dropEffect (E::Delay, 3) == 1); // bay 3 is empty: the tape goes to the first free slot
    CHECK (d.slots[1] == E::Delay);
    CHECK (d.slots[2] == E::None);
    CHECK (d.slots[3] == E::None);
}

TEST(drop_on_invalid_bay_acts_like_main)
{
    DeckModel d;
    CHECK (d.dropEffect (E::Reverb, 9) == 0);
    CHECK (d.dropEffect (E::Delay, -5) == 1);
    CHECK (d.count() == 2);
}

TEST(drop_same_twice_is_allowed)
{
    DeckModel d;
    CHECK (d.dropEffect (E::Reverb, -1) == 0);
    CHECK (d.dropEffect (E::Reverb, -1) == 1);
    CHECK (d.slots[0] == E::Reverb);
    CHECK (d.slots[1] == E::Reverb);
    CHECK (d.count() == 2);
}

TEST(drop_none_is_ignored)
{
    DeckModel d;
    CHECK (d.dropEffect (E::None, -1) == -1);
    CHECK (d.count() == 0);
}

TEST(eject_compacts_and_clamps_selected)
{
    DeckModel d;
    fill (d, { E::Reverb, E::Delay, E::Chorus });

    d.selected = 0;
    CHECK (d.eject());
    CHECK (d.slots[0] == E::Delay);
    CHECK (d.slots[1] == E::Chorus);
    CHECK (d.slots[2] == E::None);
    CHECK (d.selected == 0);

    d.selected = 1;
    CHECK (d.eject()); // removes Chorus, the last one: selection must follow it back
    CHECK (d.slots[0] == E::Delay);
    CHECK (d.slots[1] == E::None);
    CHECK (d.selected == 0);

    CHECK (d.eject());
    CHECK (d.count() == 0);
    CHECK (d.selected == 0);
}

TEST(eject_on_empty_is_noop)
{
    DeckModel d;
    CHECK (! d.eject());
    CHECK (d.count() == 0);
    CHECK (d.selected == 0);
}

TEST(eject_moves_params_with_their_slot)
{
    DeckModel d;
    fill (d, { E::Reverb, E::Delay });
    d.params[1].p[0] = 0.123f;
    d.params[1].p[3] = 0.987f;

    d.selected = 0;
    CHECK (d.eject());
    CHECK (d.slots[0] == E::Delay);
    CHECK (std::abs (d.params[0].p[0] - 0.123f) < 1.0e-6f);
    CHECK (std::abs (d.params[0].p[3] - 0.987f) < 1.0e-6f);
}

TEST(preset_replaces_chain_and_selects_first)
{
    DeckModel d;
    fill (d, { E::Reverb, E::Delay, E::Chorus, E::Phaser });
    d.selected = 3;

    d.dropPreset (presets()[1]); // OLD RADIO: Saturation + EQ
    CHECK (d.slots[0] == E::Saturation);
    CHECK (d.slots[1] == E::EQ);
    CHECK (d.slots[2] == E::None);
    CHECK (d.slots[3] == E::None);
    CHECK (d.selected == 0);
    CHECK (std::abs (d.params[0].p[0] - presets()[1].params[0].p[0]) < 1.0e-6f);
    CHECK (std::abs (d.params[1].p[2] - presets()[1].params[1].p[2]) < 1.0e-6f);
}

TEST(default_params_in_range_for_every_type)
{
    for (int t = 0; t < kNumEffectTypes; ++t)
    {
        const auto p = defaultParamsFor ((EffectType) t);
        for (float v : p.p)
            CHECK (v >= 0.0f && v <= 1.0f);
    }
}

TEST(new_effect_gets_its_default_params)
{
    DeckModel d;
    d.dropEffect (E::Delay, -1);
    const auto expected = defaultParamsFor (E::Delay);
    for (int k = 0; k < 4; ++k)
        CHECK (std::abs (d.params[0].p[k] - expected.p[k]) < 1.0e-6f);
}

TEST(model_store_and_load_roundtrip)
{
    BAUProcessor proc;

    DeckModel a;
    fill (a, { E::Delay, E::Chorus });
    a.params[1].p[1] = 0.25f;
    a.storeTo (proc.apvts);

    DeckModel b;
    b.loadFrom (proc.apvts);
    CHECK (b.slots[0] == E::Delay);
    CHECK (b.slots[1] == E::Chorus);
    CHECK (b.slots[2] == E::None);
    CHECK (b.count() == 2);
    CHECK (std::abs (b.params[1].p[1] - 0.25f) < 1.0e-4f);
}

TEST(model_load_compacts_gappy_state)
{
    BAUProcessor proc;
    auto* t2 = proc.apvts.getParameter ("slot2_type");
    t2->setValueNotifyingHost (t2->convertTo0to1 ((float) (int) E::Delay));
    setParam (proc, "slot2_p1", 0.9f);
    // slot 1 stays empty, e.g. after host automation or an older saved state

    DeckModel d;
    d.loadFrom (proc.apvts);
    CHECK (d.slots[0] == E::Delay);
    CHECK (d.slots[1] == E::None);
    CHECK (d.count() == 1);
    CHECK (std::abs (d.params[0].p[0] - 0.9f) < 1.0e-4f);
}

TEST(stack_rows_fit_inside_area)
{
    const juce::Rectangle<int> areas[] = { { 0, 0, 280, 440 }, { 10, 20, 300, 300 }, { 0, 0, 120, 500 }, { 5, 5, 400, 200 } };

    for (const auto& area : areas)
    {
        CHECK (uilayout::stackRows (area, 0).empty());

        for (int count = 1; count <= 8; ++count)
        {
            const auto rows = uilayout::stackRows (area, count);
            CHECK ((int) rows.size() == count);

            for (size_t i = 0; i < rows.size(); ++i)
            {
                CHECK (area.contains (rows[i]));
                CHECK (rows[i].getWidth() == rows[0].getWidth());
                if (i > 0)
                    CHECK (rows[i].getY() > rows[i - 1].getY());
            }
            CHECK (rows[0].getY() == area.getY());
        }
    }
}
