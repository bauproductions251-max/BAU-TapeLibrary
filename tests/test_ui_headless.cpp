#include "TestHarness.h"
#include "UI/DragDescription.h"
#include "UI/LcdFormat.h"
#include "UI/Materials.h"
#include "UI/Cassette.h"
#include "UI/LCDDisplay.h"
#include "UI/CassetteBox.h"
#include "Presets/PresetManager.h"
#include <set>
#include <cstdlib>

namespace
{
// Renders a component offscreen (software renderer, no display needed) and returns the image.
juce::Image snapshot (juce::Component& c, int w, int h)
{
    c.setBounds (0, 0, w, h);
    juce::Image img (juce::Image::ARGB, w, h, true);
    juce::Graphics g (img);
    c.paintEntireComponent (g, true);
    return img;
}

int distinctColours (const juce::Image& img, int cap)
{
    std::set<juce::uint32> seen;
    for (int y = 0; y < img.getHeight(); ++y)
        for (int x = 0; x < img.getWidth(); ++x)
        {
            seen.insert (img.getPixelAt (x, y).getARGB());
            if ((int) seen.size() >= cap)
                return cap;
        }
    return (int) seen.size();
}

void maybeSave (const juce::Image& img, const juce::String& name)
{
    if (const char* dir = std::getenv ("BAU_PREVIEW_DIR"))
    {
        juce::File f = juce::File (dir).getChildFile (name + ".png");
        f.deleteFile();
        juce::FileOutputStream out (f);
        if (out.openedOk())
            juce::PNGImageFormat().writeImageToStream (img, out);
    }
}
}

TEST(drag_description_roundtrip)
{
    for (int t = 1; t < kNumEffectTypes; ++t)
    {
        const auto payload = parseDrag (makeEffectDrag ((EffectType) t));
        CHECK (payload.kind == DragPayload::Kind::Effect);
        CHECK (payload.value == t);
    }

    for (int i = 0; i < 8; ++i)
    {
        const auto payload = parseDrag (makePresetDrag (i));
        CHECK (payload.kind == DragPayload::Kind::Preset);
        CHECK (payload.value == i);
    }
}

TEST(drag_description_rejects_garbage)
{
    const char* bad[] = { "", "effect:", "effect:abc", "effect:0", "effect:99", "effect:-1",
                          "preset:-1", "preset:8", "preset:", "foo:1", "effect", "1", "effect:1:2" };
    for (const char* s : bad)
        CHECK (parseDrag (juce::var (juce::String (s))).kind == DragPayload::Kind::None);

    CHECK (parseDrag (juce::var()).kind == DragPayload::Kind::None);
    CHECK (parseDrag (juce::var (42)).kind == DragPayload::Kind::None);
}

TEST(lcd_counter_format)
{
    CHECK (lcdformat::counter (0) == "00:00");
    CHECK (lcdformat::counter (65) == "01:05");
    CHECK (lcdformat::counter (5999) == "99:59");
    CHECK (lcdformat::counter (6000) == "00:00"); // wraps like a mechanical counter
    CHECK (lcdformat::counter (-5) == "00:00");
}

TEST(lcd_fit_truncates_and_uppercases)
{
    CHECK (lcdformat::fit ("reverb", 12) == "REVERB");
    CHECK (lcdformat::fit ("radio filter", 12) == "RADIO FILTER");
    CHECK (lcdformat::fit ("a very long cassette name", 10) == "A VERY LO.");
    CHECK (lcdformat::fit ("", 10) == "");
    CHECK (lcdformat::fit ("abc", 0) == "");
}

TEST(fit_aspect_centres_and_keeps_ratio)
{
    const juce::Rectangle<float> wide (0.0f, 0.0f, 400.0f, 100.0f);
    const auto a = uilayout::fitAspect (wide, 2.0f);
    CHECK (std::abs (a.getWidth() / a.getHeight() - 2.0f) < 1.0e-4f);
    CHECK (wide.contains (a));
    CHECK (std::abs (a.getCentreX() - wide.getCentreX()) < 1.0e-4f);

    const juce::Rectangle<float> tall (10.0f, 20.0f, 100.0f, 400.0f);
    const auto b = uilayout::fitAspect (tall, 2.0f);
    CHECK (std::abs (b.getWidth() / b.getHeight() - 2.0f) < 1.0e-4f);
    CHECK (tall.contains (b));

    CHECK (uilayout::fitAspect (juce::Rectangle<float>(), 2.0f).isEmpty());
}

TEST(cassette_and_lcd_paint_offscreen)
{
    juce::ScopedJuceInitialiser_GUI gui;

    {
        Cassette reverb (EffectType::Reverb, 1);
        const auto img = snapshot (reverb, 316, 200);
        CHECK (distinctColours (img, 400) >= 400); // a real shaded object, not a flat fill
        maybeSave (img, "cassette_reverb");
    }

    {
        Cassette preset (presets()[0], 0);
        const auto img = snapshot (preset, 316, 200);
        CHECK (distinctColours (img, 400) >= 400);
        maybeSave (img, "cassette_preset_midnight");
    }

    {
        LCDDisplay lcd;
        lcd.setText ("REVERB 01", "ACTIVE", 65);
        const auto img = snapshot (lcd, 360, 96);
        CHECK (distinctColours (img, 200) >= 100);
        maybeSave (img, "lcd");
    }
}

TEST(every_effect_cassette_has_a_unique_colour)
{
    std::set<juce::uint32> colours;
    for (int t = 1; t < kNumEffectTypes; ++t)
        colours.insert (Cassette::colourFor ((EffectType) t).getARGB());
    CHECK ((int) colours.size() == kNumEffectTypes - 1);
}

TEST(cassette_box_closed_and_open_render_differently)
{
    juce::ScopedJuceInitialiser_GUI gui;

    auto makeTapes = []
    {
        std::vector<std::unique_ptr<Cassette>> tapes;
        for (int t = 1; t <= 8; ++t)
            tapes.push_back (std::make_unique<Cassette> ((EffectType) t, t));
        return tapes;
    };

    CassetteBox box ("EFFECTS", "8 TAPES", makeTapes());
    box.setBounds (0, 0, 300, 560);

    box.setOpen (false, false);
    const auto closed = snapshot (box, 300, 560);
    maybeSave (closed, "box_closed");

    box.setOpen (true, false);
    CHECK (box.isOpen());
    const auto opened = snapshot (box, 300, 560);
    maybeSave (opened, "box_open");

    int different = 0;
    for (int y = 0; y < 560; y += 4)
        for (int x = 0; x < 300; x += 4)
            if (closed.getPixelAt (x, y) != opened.getPixelAt (x, y))
                ++different;
    CHECK (different > 500); // opening the lid visibly changes the picture
}

#include "PluginEditor.h"

TEST(editor_paints_full_interface_offscreen)
{
    juce::ScopedJuceInitialiser_GUI gui;

    BAUProcessor proc;
    {
        BAUEditor editor (proc);
        editor.setSize (BAUEditor::kDesignWidth, BAUEditor::kDesignHeight);

        const auto empty = snapshot (editor, BAUEditor::kDesignWidth, BAUEditor::kDesignHeight);
        CHECK (distinctColours (empty, 3000) >= 3000);
        maybeSave (empty, "editor_empty");

        editor.setBoxesOpen (true, true, false);
        const auto opened = snapshot (editor, BAUEditor::kDesignWidth, BAUEditor::kDesignHeight);
        maybeSave (opened, "editor_boxes_open");
    }
}

TEST(editor_shows_loaded_chain_offscreen)
{
    juce::ScopedJuceInitialiser_GUI gui;

    BAUProcessor proc;
    applyPreset (proc.apvts, presets()[0]); // MIDNIGHT: Reverb + Delay
    {
        BAUEditor editor (proc);
        editor.setSize (BAUEditor::kDesignWidth, BAUEditor::kDesignHeight);
        editor.setBoxesOpen (true, true, false);

        const auto img = snapshot (editor, BAUEditor::kDesignWidth, BAUEditor::kDesignHeight);
        CHECK (distinctColours (img, 3000) >= 3000);
        maybeSave (img, "editor_midnight");
    }
}

TEST(deck_routes_drops_to_callbacks)
{
    juce::ScopedJuceInitialiser_GUI gui;

    BAUProcessor proc;
    TapeLookAndFeel laf;
    TapePlayer deck (proc.apvts, laf);
    deck.setBounds (0, 0, 420, 564);

    int effectCalls = 0, presetCalls = 0;
    EffectType lastType = EffectType::None;
    int lastBay = -99, lastPreset = -99;
    deck.onDropEffect = [&] (EffectType t, int bay) { ++effectCalls; lastType = t; lastBay = bay; };
    deck.onDropPreset = [&] (int index) { ++presetCalls; lastPreset = index; };

    const auto source = [&] (const juce::String& description, juce::Point<int> where)
    {
        return juce::DragAndDropTarget::SourceDetails (juce::var (description), &deck, where);
    };

    const auto onBay2 = deck.getBayBounds (2).getCentre();
    const auto inWell = juce::Point<int> (210, 300);

    CHECK (deck.isInterestedInDragSource (source (makeEffectDrag (EffectType::Phaser), onBay2)));
    CHECK (deck.isInterestedInDragSource (source (makePresetDrag (3), inWell)));
    CHECK (! deck.isInterestedInDragSource (source ("nonsense", inWell)));

    deck.itemDropped (source (makeEffectDrag (EffectType::Phaser), onBay2));
    CHECK (effectCalls == 1 && lastType == EffectType::Phaser && lastBay == 2);

    deck.itemDropped (source (makeEffectDrag (EffectType::Delay), inWell));
    CHECK (effectCalls == 2 && lastType == EffectType::Delay && lastBay == -1); // main well

    deck.itemDropped (source (makePresetDrag (3), inWell));
    CHECK (presetCalls == 1 && lastPreset == 3);

    deck.itemDropped (source ("effect:99", inWell)); // out of range: ignored, no crash
    deck.itemDropped (source ("garbage", inWell));
    CHECK (effectCalls == 2 && presetCalls == 1);
}
