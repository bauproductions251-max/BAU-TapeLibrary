#pragma once

#include "Cassette.h"
#include "LCDDisplay.h"
#include "EffectControls.h"
#include "DeckModel.h"
#include "DragDescription.h"
#include <array>
#include <functional>
#include <memory>

// A transport key. The key sits proud of the panel and sinks when pressed or latched.
class TransportButton : public juce::Button
{
public:
    enum class Icon { Play, Stop, Eject };

    TransportButton (const juce::String& name, Icon iconToDraw) : juce::Button (name), icon (iconToDraw) {}

    void paintButton (juce::Graphics& g, bool isOver, bool isDown) override
    {
        const bool pressed = isDown || getToggleState();

        auto all = getLocalBounds().toFloat();
        const auto labelArea = all.removeFromBottom (all.getHeight() * 0.26f);
        auto key = all.reduced (3.0f, 2.0f);
        if (pressed)
            key.translate (0.0f, 2.0f);

        materials::drawShadow (g, key, 5.0f, pressed ? 2.0f : 5.0f, 0.5f, { 0, pressed ? 1 : 3 });
        materials::drawBrushedMetal (g, key, 5.0f,
                                     pressed ? juce::Colour (0xff8d949c) : (isOver ? juce::Colour (0xffd3d9df) : juce::Colour (0xffc3c9cf)));
        materials::drawBevel (g, key, 5.0f, ! pressed);

        const auto ic = key.withSizeKeepingCentre (key.getHeight() * 0.44f, key.getHeight() * 0.44f);
        juce::Path p;
        switch (icon)
        {
            case Icon::Play:
                p.addTriangle (ic.getX() + ic.getWidth() * 0.12f, ic.getY(), ic.getX() + ic.getWidth() * 0.12f, ic.getBottom(),
                               ic.getRight(), ic.getCentreY());
                break;
            case Icon::Stop:
                p.addRectangle (ic.reduced (ic.getWidth() * 0.08f));
                break;
            case Icon::Eject:
                p.addTriangle (ic.getX(), ic.getY() + ic.getHeight() * 0.62f, ic.getRight(), ic.getY() + ic.getHeight() * 0.62f,
                               ic.getCentreX(), ic.getY());
                p.addRectangle (ic.getX(), ic.getY() + ic.getHeight() * 0.74f, ic.getWidth(), ic.getHeight() * 0.26f);
                break;
        }
        g.setColour (juce::Colour (0xff20242a));
        g.fillPath (p);

        if (icon == Icon::Play)
        {
            const float d = key.getHeight() * 0.10f;
            const auto led = juce::Rectangle<float> (d, d).withCentre ({ key.getRight() - d * 1.6f, key.getY() + d * 1.6f });
            g.setColour (getToggleState() ? juce::Colour (0xffd9803a) : juce::Colour (0xff20242a).withAlpha (0.35f));
            g.fillEllipse (led);
        }

        g.setColour (juce::Colour (0xffd5dae0));
        g.setFont (materials::font (labelArea.getHeight() * 0.60f, true, 0.16f));
        g.drawText (getName(), labelArea, juce::Justification::centred, false);
    }

private:
    Icon icon;
};

// The cassette well. The selected tape slides in from the slot at the top; ejecting slides it back out.
class Compartment : public juce::Component, private juce::Timer
{
public:
    Compartment() { setInterceptsMouseClicks (false, false); }
    ~Compartment() override { stopTimer(); }

    void setTape (EffectType type, bool animate)
    {
        if (type == current && (tape != nullptr || type == EffectType::None))
            return;

        current = type;

        if (type == EffectType::None)
        {
            if (tape != nullptr && animate)
            {
                leaving = std::move (tape);
                leavingT = 1.0f;
                startTimerHz (60);
            }
            tape.reset();
            if (! animate)
                leaving.reset();
        }
        else
        {
            leaving.reset();
            tape = std::make_unique<Cassette> (type, effectNumber (type));
            tape->setInterceptsMouseClicks (false, false);
            tape->setReelsSpinning (spinning);
            addAndMakeVisible (*tape);
            insertT = animate ? 0.0f : 1.0f;
            if (animate)
                startTimerHz (60);
        }

        layoutTapes();
        repaint();
    }

    void setSpinning (bool shouldSpin)
    {
        spinning = shouldSpin;
        if (tape != nullptr)
            tape->setReelsSpinning (spinning);
    }

    void setDropHighlight (bool on)
    {
        if (highlight != on)
        {
            highlight = on;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff07080a), r.getX(), r.getY(),
                                                 juce::Colour (0xff1b1e23), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 8.0f);

        if (tape == nullptr && leaving == nullptr)
        {
            // Dashed outline where the cassette will sit, with the instruction inside it.
            const auto outline = uilayout::fitAspect (r.reduced (r.getWidth() * 0.18f, r.getHeight() * 0.16f), Cassette::kAspect);
            g.setColour (juce::Colour (0xff6d7580));
            g.setFont (materials::font (r.getHeight() * 0.085f, true, 0.20f));
            g.drawText ("INSERT TAPE", outline, juce::Justification::centred, false);
            juce::Path pth;
            pth.addRoundedRectangle (outline, 6.0f);
            juce::Path dashed;
            const float pattern[] = { 6.0f, 5.0f };
            juce::PathStrokeType (1.2f).createDashedStroke (dashed, pth, pattern, 2);
            g.setColour (juce::Colour (0xff59616b));
            g.fillPath (dashed);
        }
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();

        // The slot lip at the top, so the tape reads as going in behind it.
        const auto lip = r.withHeight (juce::jmax (8.0f, r.getHeight() * 0.06f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3f454d), lip.getX(), lip.getY(),
                                                 juce::Colour (0xff0d0f12), lip.getX(), lip.getBottom(), false));
        g.fillRoundedRectangle (lip.withBottom (lip.getBottom() + 2.0f), 6.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.55f), 0.0f, lip.getBottom(),
                                                 juce::Colours::transparentBlack, 0.0f, lip.getBottom() + 14.0f, false));
        g.fillRect (r.withTop (lip.getBottom()).withHeight (14.0f));

        // Smoked door glass.
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.10f), r.getX(), r.getY(),
                                                 juce::Colours::white.withAlpha (0.0f), r.getCentreX(), r.getBottom(), false));
        juce::Path glare;
        glare.startNewSubPath (r.getX(), r.getY());
        glare.lineTo (r.getX() + r.getWidth() * 0.55f, r.getY());
        glare.lineTo (r.getX() + r.getWidth() * 0.20f, r.getBottom());
        glare.lineTo (r.getX(), r.getBottom());
        glare.closeSubPath();
        g.fillPath (glare);

        materials::drawBevel (g, r, 8.0f, false);

        if (highlight)
        {
            g.setColour (juce::Colour (0xff3d7bff).withAlpha (0.28f));
            g.drawRoundedRectangle (r.reduced (1.0f), 8.0f, 6.0f);
            g.setColour (juce::Colour (0xff6fa0ff));
            g.drawRoundedRectangle (r.reduced (2.0f), 8.0f, 2.0f);
        }
    }

    void resized() override { layoutTapes(); }

private:
    juce::Rectangle<int> tapeSize() const
    {
        const auto r = getLocalBounds().reduced (6, 4);
        const int h = juce::jmin (r.getHeight(), juce::roundToInt ((float) r.getWidth() * kCassetteHeight));
        const int w = juce::roundToInt ((float) h / uilayout::kCassetteCompHeightPerWidth);
        return juce::Rectangle<int> (w, h).withCentre (r.getCentre());
    }

    static float ease (float t) { const float u = 1.0f - juce::jlimit (0.0f, 1.0f, t); return 1.0f - u * u * u; }

    void layoutTapes()
    {
        const auto home = tapeSize();
        if (tape != nullptr)
            tape->setBounds (home.translated (0, juce::roundToInt ((ease (insertT) - 1.0f) * (float) (home.getBottom() + 10))));
        if (leaving != nullptr)
            leaving->setBounds (home.translated (0, juce::roundToInt ((ease (leavingT) - 1.0f) * (float) (home.getBottom() + 10))));
    }

    void timerCallback() override
    {
        bool busy = false;

        if (tape != nullptr && insertT < 1.0f)
        {
            insertT = juce::jmin (1.0f, insertT + 0.055f);
            busy = busy || insertT < 1.0f;
        }
        if (leaving != nullptr)
        {
            leavingT -= 0.07f;
            if (leavingT <= 0.0f)
                leaving.reset();
            else
                busy = true;
        }

        layoutTapes();
        repaint();
        if (! busy)
            stopTimer();
    }

    static constexpr float kCassetteHeight = 0.78f; // cassette component height as a share of the well width, upper bound

    std::unique_ptr<Cassette> tape, leaving;
    EffectType current = EffectType::None;
    float insertT = 1.0f, leavingT = 0.0f;
    bool spinning = false;
    bool highlight = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Compartment)
};

class TapePlayer : public juce::Component, public juce::DragAndDropTarget
{
public:
    TapePlayer (juce::AudioProcessorValueTreeState& apvts, juce::LookAndFeel& laf)
        : controls (apvts, laf),
          playButton ("PLAY", TransportButton::Icon::Play),
          stopButton ("STOP", TransportButton::Icon::Stop),
          ejectButton ("EJECT", TransportButton::Icon::Eject)
    {
        addAndMakeVisible (lcd);
        addAndMakeVisible (compartment);
        addAndMakeVisible (controls);
        for (auto* b : { &playButton, &stopButton, &ejectButton })
            addAndMakeVisible (*b);

        playButton.onClick = [this] { if (onPlay) onPlay(); };
        stopButton.onClick = [this] { if (onStop) onStop(); };
        ejectButton.onClick = [this] { if (onEject) onEject(); };
    }

    std::function<void (EffectType, int)> onDropEffect;
    std::function<void (int)> onDropPreset;
    std::function<void (int)> onSelectBay;
    std::function<void()> onPlay, onStop, onEject;

    // Shows the chain. `counterSeconds` drives the tape counter on the LCD.
    void setChain (const EffectType* slotTypes, int selectedSlot, bool isPlaying, int counterSeconds, bool animate)
    {
        for (int i = 0; i < DeckModel::kBays; ++i)
            chain[(size_t) i] = slotTypes[i];

        filled = 0;
        while (filled < DeckModel::kBays && chain[(size_t) filled] != EffectType::None)
            ++filled;

        selected = juce::jlimit (0, juce::jmax (0, filled - 1), selectedSlot);
        playing = isPlaying;

        const EffectType tapeType = filled > 0 ? chain[(size_t) selected] : EffectType::None;
        compartment.setTape (tapeType, animate);
        compartment.setSpinning (playing && tapeType != EffectType::None);
        controls.setSlot (selected, tapeType);

        playButton.setToggleState (playing, juce::dontSendNotification);
        stopButton.setToggleState (! playing, juce::dontSendNotification);

        setCounter (counterSeconds);
        repaint();
    }

    void setCounter (int counterSeconds)
    {
        const EffectType tapeType = filled > 0 ? chain[(size_t) selected] : EffectType::None;
        const juce::String name = tapeType == EffectType::None
                                      ? juce::String()
                                      : juce::String (effectName (tapeType)) + " " + juce::String (effectNumber (tapeType)).paddedLeft ('0', 2);
        const juce::String status = tapeType == EffectType::None ? "STANDBY" : (playing ? "ACTIVE" : "BYPASS");
        lcd.setText (name, status, counterSeconds);
    }

    void paint (juce::Graphics& g) override
    {
        const auto body = getLocalBounds().toFloat();
        materials::drawShadow (g, body.reduced (2.0f), 12.0f, 14.0f, 0.6f, { 0, 5 });
        materials::drawBrushedMetal (g, body.reduced (2.0f), 12.0f, juce::Colour (0xffb9c0c8));
        materials::drawBevel (g, body.reduced (2.0f), 12.0f, true);

        for (const auto& corner : { juce::Point<float> (14.0f, 14.0f), { body.getRight() - 14.0f, 14.0f },
                                    { 14.0f, body.getBottom() - 14.0f }, { body.getRight() - 14.0f, body.getBottom() - 14.0f } })
            materials::drawScrew (g, corner, 4.6f, corner.x * 0.013f);

        // Chain bays: four slots, each holding a mini cassette when occupied.
        for (int i = 0; i < DeckModel::kBays; ++i)
            paintBay (g, bayRects[(size_t) i].toFloat(), i);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (22, 20);

        lcd.setBounds (area.removeFromTop (84));
        area.removeFromTop (10);

        auto bays = area.removeFromTop (54);
        const int gap = 8;
        const int bayW = (bays.getWidth() - gap * 3) / 4;
        for (int i = 0; i < DeckModel::kBays; ++i)
            bayRects[(size_t) i] = juce::Rectangle<int> (bays.getX() + i * (bayW + gap), bays.getY(), bayW, bays.getHeight());
        area.removeFromTop (10);

        auto transport = area.removeFromBottom (72);
        area.removeFromBottom (10);
        controls.setBounds (area.removeFromBottom (104));
        area.removeFromBottom (10);
        compartment.setBounds (area);

        const int keyGap = 12;
        const int keyW = (transport.getWidth() - keyGap * 2) / 3;
        playButton.setBounds (transport.removeFromLeft (keyW));
        transport.removeFromLeft (keyGap);
        stopButton.setBounds (transport.removeFromLeft (keyW));
        transport.removeFromLeft (keyGap);
        ejectButton.setBounds (transport.removeFromLeft (keyW));
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        const int bay = bayAt (e.getPosition());
        if (bay >= 0 && bay < filled && onSelectBay != nullptr)
            onSelectBay (bay);
    }

    // Drag and drop: effect tapes go to a bay or the main well; presets replace the whole chain.
    bool isInterestedInDragSource (const SourceDetails& details) override
    {
        return parseDrag (details.description).kind != DragPayload::Kind::None;
    }

    void itemDragEnter (const SourceDetails& details) override { updateDrag (details); }
    void itemDragMove (const SourceDetails& details) override { updateDrag (details); }
    void itemDragExit (const SourceDetails&) override { clearDrag(); }

    void itemDropped (const SourceDetails& details) override
    {
        const auto payload = parseDrag (details.description);
        const int bay = bayAt (details.localPosition);
        clearDrag();

        if (payload.kind == DragPayload::Kind::Effect && onDropEffect != nullptr)
            onDropEffect ((EffectType) payload.value, bay);
        else if (payload.kind == DragPayload::Kind::Preset && onDropPreset != nullptr)
            onDropPreset (payload.value);
    }

    // For tests: where the bays sit.
    juce::Rectangle<int> getBayBounds (int i) const { return bayRects[(size_t) juce::jlimit (0, 3, i)]; }

private:
    int bayAt (juce::Point<int> p) const
    {
        for (int i = 0; i < DeckModel::kBays; ++i)
            if (bayRects[(size_t) i].contains (p))
                return i;
        return -1;
    }

    void updateDrag (const SourceDetails& details)
    {
        const auto payload = parseDrag (details.description);
        const int bay = bayAt (details.localPosition);
        const bool wholeChain = payload.kind == DragPayload::Kind::Preset;

        dragBay = (payload.kind == DragPayload::Kind::Effect) ? bay : -1;
        compartment.setDropHighlight (wholeChain || (payload.kind == DragPayload::Kind::Effect && bay < 0));
        repaint();
    }

    void clearDrag()
    {
        dragBay = -1;
        compartment.setDropHighlight (false);
        repaint();
    }

    void paintBay (juce::Graphics& g, juce::Rectangle<float> r, int index) const
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff101215), r.getX(), r.getY(),
                                                 juce::Colour (0xff23272d), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 6.0f);
        materials::drawBevel (g, r, 6.0f, false);

        const bool occupied = index < filled;
        const bool isSelected = occupied && index == selected;

        if (! occupied)
        {
            g.setColour (juce::Colour (0xff535b65));
            g.setFont (materials::font (r.getHeight() * 0.30f, true, 0.10f));
            g.drawText (juce::String (index + 1), r, juce::Justification::centred, false);
        }
        else
        {
            paintMini (g, r.reduced (5.0f, 4.0f), chain[(size_t) index], isSelected);
        }

        if (isSelected || dragBay == index)
        {
            g.setColour (juce::Colour (0xff3d7bff).withAlpha (0.30f));
            g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 4.0f);
            g.setColour (juce::Colour (0xff6fa0ff));
            g.drawRoundedRectangle (r.reduced (1.5f), 6.0f, 1.6f);
        }
    }

    static void paintMini (juce::Graphics& g, juce::Rectangle<float> area, EffectType type, bool isSelected)
    {
        const auto body = uilayout::fitAspect (area, Cassette::kAspect);
        const auto colour = Cassette::colourFor (type);
        const float corner = body.getWidth() * 0.06f;

        materials::drawTranslucentPlastic (g, body, corner, juce::Colour (0xffa9b6c4).interpolatedWith (colour, 0.22f),
                                           isSelected ? 0.98f : 0.80f);

        const auto band = body.reduced (body.getWidth() * 0.07f, body.getHeight() * 0.09f).withHeight (body.getHeight() * 0.34f);
        g.setColour (colour);
        g.fillRoundedRectangle (band, 1.5f);
        g.setColour (juce::Colours::white);
        g.setFont (materials::font (band.getHeight() * 0.82f, true, 0.04f));
        g.drawText (juce::String (effectNumber (type)).paddedLeft ('0', 2), band.withTrimmedLeft (3.0f),
                    juce::Justification::centredLeft, false);

        const auto win = juce::Rectangle<float> (body.getWidth() * 0.56f, body.getHeight() * 0.27f)
                             .withCentre ({ body.getCentreX(), body.getY() + body.getHeight() * 0.70f });
        g.setColour (juce::Colour (0xff0e1013));
        g.fillRoundedRectangle (win, win.getHeight() * 0.4f);
        g.setColour (juce::Colour (0xffe9ecee));
        const float hub = win.getHeight() * 0.30f;
        g.fillEllipse (win.getX() + win.getWidth() * 0.25f - hub, win.getCentreY() - hub, hub * 2.0f, hub * 2.0f);
        g.fillEllipse (win.getX() + win.getWidth() * 0.75f - hub, win.getCentreY() - hub, hub * 2.0f, hub * 2.0f);
    }

    LCDDisplay lcd;
    Compartment compartment;
    EffectControls controls;
    TransportButton playButton, stopButton, ejectButton;

    std::array<EffectType, DeckModel::kBays> chain { EffectType::None, EffectType::None, EffectType::None, EffectType::None };
    std::array<juce::Rectangle<int>, DeckModel::kBays> bayRects {};
    int filled = 0;
    int selected = 0;
    int dragBay = -1;
    bool playing = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TapePlayer)
};
