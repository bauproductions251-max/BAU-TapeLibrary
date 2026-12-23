#include "PluginEditor.h"

namespace
{
constexpr int kMargin = 20;
constexpr int kHeaderHeight = 56;
constexpr int kColumnWidth = 300;
constexpr int kGap = 20;

std::vector<std::unique_ptr<Cassette>> makeEffectTapes()
{
    std::vector<std::unique_ptr<Cassette>> tapes;
    for (int t = (int) EffectType::Reverb; t <= (int) EffectType::Flanger; ++t)
        tapes.push_back (std::make_unique<Cassette> ((EffectType) t, t));
    return tapes;
}

std::vector<std::unique_ptr<Cassette>> makePresetTapes()
{
    std::vector<std::unique_ptr<Cassette>> tapes;
    for (size_t i = 0; i < presets().size(); ++i)
        tapes.push_back (std::make_unique<Cassette> (presets()[i], (int) i));
    return tapes;
}
}

void BAUEditor::Content::paint (juce::Graphics& g)
{
    const auto all = getLocalBounds().toFloat();

    // Panel: dark graphite, finely grained, darker toward the corners.
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3f47), all.getCentreX(), all.getY(),
                                             juce::Colour (0xff1b1e23), all.getCentreX(), all.getBottom(), false));
    g.fillRect (all);
    for (int row = 0; row < getHeight(); row += 2)
    {
        g.setColour (juce::Colours::white.withAlpha (0.018f * materials::hash01 (row, 21)));
        g.fillRect (0.0f, (float) row, all.getWidth(), 1.0f);
    }
    g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, all.getCentreX(), all.getCentreY(),
                                             juce::Colours::black.withAlpha (0.45f), all.getX(), all.getY(), true));
    g.fillRect (all);

    // Title plate across the top.
    const auto plate = juce::Rectangle<float> ((float) kMargin, 12.0f, all.getWidth() - 2.0f * (float) kMargin, (float) kHeaderHeight - 12.0f);
    materials::drawShadow (g, plate, 8.0f, 8.0f, 0.5f, { 0, 3 });
    materials::drawBrushedMetal (g, plate, 8.0f, juce::Colour (0xffb2b9c1));
    materials::drawBevel (g, plate, 8.0f, true);

    const auto brand = plate.withTrimmedLeft (22.0f);
    g.setColour (juce::Colour (0xff1c2027));
    g.setFont (materials::font (plate.getHeight() * 0.74f, true, 0.18f).withHorizontalScale (0.9f));
    g.drawText ("B.A.U", brand, juce::Justification::centredLeft, false);

    g.setColour (juce::Colour (0xff2a3039));
    g.setFont (materials::font (plate.getHeight() * 0.40f, true, 0.42f));
    g.drawText ("TAPE LIBRARY", plate, juce::Justification::centred, false);

    g.setColour (juce::Colour (0xff3d4550));
    g.setFont (materials::font (plate.getHeight() * 0.26f, false, 0.20f));
    g.drawText ("STEREO CASSETTE FX", plate.withTrimmedRight (24.0f), juce::Justification::centredRight, false);

    // Electric-blue edge light under the plate: the one accent the whole panel leans on.
    g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, plate.getX(), plate.getBottom() + 3.0f,
                                             juce::Colour (0xff3d7bff).withAlpha (0.65f), plate.getCentreX(), plate.getBottom() + 3.0f, false));
    g.fillRect (plate.getX(), plate.getBottom() + 3.0f, plate.getWidth() * 0.5f, 1.5f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8a55d6).withAlpha (0.65f), plate.getCentreX(), plate.getBottom() + 3.0f,
                                             juce::Colours::transparentBlack, plate.getRight(), plate.getBottom() + 3.0f, false));
    g.fillRect (plate.getCentreX(), plate.getBottom() + 3.0f, plate.getWidth() * 0.5f, 1.5f);
}

BAUEditor::BAUEditor (BAUProcessor& p)
    : AudioProcessorEditor (&p),
      proc (p),
      effectsBox ("EFFECTS", "8 TAPES", makeEffectTapes()),
      deck (p.apvts, lookAndFeel),
      presetsBox ("PRESETS", "8 TAPES", makePresetTapes())
{
    addAndMakeVisible (content);
    content.addAndMakeVisible (effectsBox);
    content.addAndMakeVisible (deck);
    content.addAndMakeVisible (presetsBox);

    deck.onDropEffect = [this] (EffectType type, int bay) { apply ([type, bay] (DeckModel& m) { m.dropEffect (type, bay); }); };
    deck.onDropPreset = [this] (int index)
    {
        if (index >= 0 && index < (int) presets().size())
            apply ([index] (DeckModel& m) { m.dropPreset (presets()[(size_t) index]); });
    };
    deck.onSelectBay = [this] (int bay) { apply ([bay] (DeckModel& m) { if (bay < m.count()) m.selected = bay; }); };
    deck.onEject = [this] { apply ([] (DeckModel& m) { m.eject(); }); };
    deck.onPlay = [this] { setPlayParam (proc.apvts, true); };
    deck.onStop = [this] { setPlayParam (proc.apvts, false); };

    content.setSize (kDesignWidth, kDesignHeight);

    const int top = kHeaderHeight + kGap;
    const int height = kDesignHeight - top - kMargin;
    const int deckWidth = kDesignWidth - 2 * kMargin - 2 * kColumnWidth - 2 * kGap;
    effectsBox.setBounds (kMargin, top, kColumnWidth, height);
    deck.setBounds (kMargin + kColumnWidth + kGap, top, deckWidth, height);
    presetsBox.setBounds (kMargin + kColumnWidth + kGap + deckWidth + kGap, top, kColumnWidth, height);

    constrainer.setFixedAspectRatio ((double) kDesignWidth / (double) kDesignHeight);
    constrainer.setSizeLimits (kDesignWidth * 4 / 5, kDesignHeight * 4 / 5, kDesignWidth * 2, kDesignHeight * 2);
    setConstrainer (&constrainer);
    setResizable (true, true);
    setSize (kDesignWidth, kDesignHeight);

    model.loadFrom (proc.apvts);
    lastTick = juce::Time::getMillisecondCounter();
    refreshFromState (false);
    startTimerHz (15);
}

BAUEditor::~BAUEditor()
{
    stopTimer();
}

void BAUEditor::resized()
{
    const float scale = (float) getWidth() / (float) kDesignWidth;
    content.setTransform (juce::AffineTransform::scale (scale));
    content.setBounds (0, 0, kDesignWidth, kDesignHeight);
}

void BAUEditor::setBoxesOpen (bool effects, bool presetsOpen, bool animate)
{
    effectsBox.setOpen (effects, animate);
    presetsBox.setOpen (presetsOpen, animate);
}

// Brings the model up to date with the parameters (the host may have changed them), applies the edit,
// writes the result back and refreshes the display.
void BAUEditor::apply (const std::function<void (DeckModel&)>& edit)
{
    model.loadFrom (proc.apvts);
    edit (model);
    model.storeTo (proc.apvts);
    refreshFromState (true);
}

void BAUEditor::refreshFromState (bool animate)
{
    model.loadFrom (proc.apvts);

    const auto* playValue = proc.apvts.getRawParameterValue ("play");
    const bool playing = playValue != nullptr && playValue->load() > 0.5f;

    const EffectType current = model.count() > 0 ? model.slots[model.selected] : EffectType::None;
    const EffectType before = (shownSelected >= 0 && shownSelected < DeckModel::kBays) ? shownChain[(size_t) shownSelected] : EffectType::None;
    if (current != before || shownSelected < 0)
    {
        counterMs = 0.0; // a new tape starts at 00:00, like a real counter reset
        shownCounter = -1;
    }

    deck.setChain (model.slots, model.selected, playing, (int) (counterMs / 1000.0), animate);

    for (int i = 0; i < DeckModel::kBays; ++i)
        shownChain[(size_t) i] = model.slots[i];
    shownSelected = model.selected;
    shownPlaying = playing;
}

void BAUEditor::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounter();
    const auto elapsed = (double) (now - lastTick);
    lastTick = now;

    // Pick up changes made outside the UI: host automation, a restored project, another editor.
    DeckModel latest = model;
    latest.loadFrom (proc.apvts);
    const auto* playValue = proc.apvts.getRawParameterValue ("play");
    const bool playing = playValue != nullptr && playValue->load() > 0.5f;

    bool changed = playing != shownPlaying || latest.selected != shownSelected;
    for (int i = 0; i < DeckModel::kBays; ++i)
        changed = changed || latest.slots[i] != shownChain[(size_t) i];

    if (changed)
    {
        model = latest;
        refreshFromState (true);
        return;
    }

    if (playing && model.count() > 0)
        counterMs += elapsed;

    const int seconds = (int) (counterMs / 1000.0);
    if (seconds != shownCounter)
    {
        shownCounter = seconds;
        deck.setCounter (seconds);
    }
}
