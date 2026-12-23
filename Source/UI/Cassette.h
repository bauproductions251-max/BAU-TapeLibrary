#pragma once

#include "Materials.h"
#include "DragDescription.h"
#include "Presets/PresetManager.h"
#include <functional>

// A cassette drawn like the real object: smoked polystyrene shell, printed paper label, a window with
// two hubs and the tape pack, screws in the corners. Hovering lifts it; dragging it carries either
// an effect or a whole preset (see DragDescription.h).
class Cassette : public juce::Component, private juce::Timer
{
public:
    static constexpr float kAspect = 1.58f; // a real compact cassette is 100.4 x 63.8 mm

    Cassette (EffectType type, int number)
        : numberText (juce::String (number).paddedLeft ('0', 2)),
          titleText (effectName (type)),
          subtitleText ("TYPE I  NORMAL BIAS"),
          colour (colourFor (type)),
          dragDescription (makeEffectDrag (type))
    {
    }

    Cassette (const Preset& preset, int presetIndex)
        : numberText ("P" + juce::String (presetIndex + 1)),
          titleText (preset.name),
          subtitleText (chainText (preset)),
          colour (colourForPreset (presetIndex)),
          dragDescription (makePresetDrag (presetIndex))
    {
    }

    ~Cassette() override { stopTimer(); }

    static juce::Colour colourFor (EffectType type)
    {
        switch (type)
        {
            case EffectType::Reverb:      return juce::Colour (0xff2f6bd8); // electric blue
            case EffectType::Delay:       return juce::Colour (0xff8a55d6); // violet
            case EffectType::Chorus:      return juce::Colour (0xff2fa3b4); // teal
            case EffectType::Saturation:  return juce::Colour (0xffd9803a); // muted orange
            case EffectType::TapeWow:     return juce::Colour (0xffc9a23a); // mustard
            case EffectType::RadioFilter: return juce::Colour (0xffb5493f); // brick
            case EffectType::Phaser:      return juce::Colour (0xffcf6a9b); // rose
            case EffectType::Flanger:     return juce::Colour (0xff6aa84f); // moss
            case EffectType::EQ:          return juce::Colour (0xff8f98a3); // graphite silver
            case EffectType::None:        break;
        }
        return juce::Colour (0xff6b7078);
    }

    static juce::Colour colourForPreset (int index)
    {
        static const juce::Colour palette[8] = {
            juce::Colour (0xff3b4fb8), juce::Colour (0xffc4793a), juce::Colour (0xff8a6bd0), juce::Colour (0xff3a3f4a),
            juce::Colour (0xff4a8f9c), juce::Colour (0xff2f6bd8), juce::Colour (0xff7e8794), juce::Colour (0xffb5493f)
        };
        return palette[(size_t) juce::jlimit (0, 7, index)];
    }

    juce::var getDragDescription() const { return dragDescription; }

    void setReelsSpinning (bool shouldSpin)
    {
        spinning = shouldSpin;
        if (spinning)
            startTimerHz (30);
    }

    std::function<void (Cassette&)> onClick;

    // The cassette's own footprint inside the component (the rest is margin for shadow and hover growth).
    juce::Rectangle<float> bodyBounds() const
    {
        const auto avail = getLocalBounds().toFloat().reduced ((float) getWidth() * 0.07f, (float) getHeight() * 0.10f);
        return uilayout::fitAspect (avail, kAspect);
    }

    // Only the cassette itself takes the mouse, so overlapping tapes in a box do not shadow each other's headers.
    bool hitTest (int px, int py) override { return bodyBounds().contains ((float) px, (float) py); }

    void paint (juce::Graphics& g) override
    {
        const auto body = bodyBounds();
        if (body.isEmpty())
            return;

        const float bx = body.getX(), by = body.getY(), bw = body.getWidth(), bh = body.getHeight();
        const float corner = bw * 0.035f;

        juce::Graphics::ScopedSaveState outer (g);
        const auto centre = body.getCentre();
        const float scale = 1.0f + 0.06f * hover;
        g.addTransform (juce::AffineTransform::scale (scale, scale, centre.x, centre.y)
                            .translated (0.0f, -bh * 0.05f * hover));

        materials::drawShadow (g, body, corner, 6.0f + 8.0f * hover, 0.50f,
                               { 0, juce::roundToInt (3.0f + 4.0f * hover) });

        // Shell: clear polystyrene with a trace of the cassette colour.
        const auto shellTint = juce::Colour (0xffa9b6c4).interpolatedWith (colour, 0.22f);
        materials::drawTranslucentPlastic (g, body, corner, shellTint, 0.94f);

        const float screwR = bw * 0.018f;
        const float sx = bw * 0.035f, sy = bh * 0.06f;
        materials::drawScrew (g, { bx + sx + screwR, by + sy + screwR }, screwR, 0.4f);
        materials::drawScrew (g, { bx + bw - sx - screwR, by + sy + screwR }, screwR, 1.2f);
        materials::drawScrew (g, { bx + sx + screwR, by + bh - sy - screwR }, screwR, 2.0f);
        materials::drawScrew (g, { bx + bw - sx - screwR, by + bh - sy - screwR }, screwR, 0.9f);

        paintLabel (g, { bx + bw * 0.075f, by + bh * 0.075f, bw * 0.85f, bh * 0.50f });
        paintWindow (g, { bx + bw * 0.20f, by + bh * 0.625f, bw * 0.60f, bh * 0.235f });
        paintBottomPlate (g, body);
    }

    void mouseEnter (const juce::MouseEvent&) override
    {
        hovered = true;
        startTimerHz (30);
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        hovered = false;
        startTimerHz (30);
    }

    void mouseDown (const juce::MouseEvent&) override { dragStarted = false; }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragStarted || e.getDistanceFromDragStart() < 6)
            return;

        if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
        {
            dragStarted = true;
            auto image = createComponentSnapshot (getLocalBounds(), true, 1.0f);
            image.multiplyAllAlphas (0.9f);
            container->startDragging (getDragDescription(), this, juce::ScaledImage (image));
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! dragStarted && onClick != nullptr && e.getDistanceFromDragStart() < 6)
            onClick (*this);
        dragStarted = false;
    }

private:
    static juce::String chainText (const Preset& preset)
    {
        juce::String text;
        for (int i = 0; i < preset.numSlots && i < 4; ++i)
            text << (i > 0 ? " + " : "") << effectName (preset.types[i]);
        return text;
    }

    void timerCallback() override
    {
        const float target = hovered ? 1.0f : 0.0f;
        hover += (target - hover) * 0.3f;

        if (spinning)
            reelAngle = std::fmod (reelAngle + 0.16f, juce::MathConstants<float>::twoPi);

        const bool settled = std::abs (hover - target) < 0.01f;
        if (settled)
            hover = target;
        if (settled && ! spinning)
            stopTimer();

        repaint();
    }

    void paintLabel (juce::Graphics& g, juce::Rectangle<float> lab) const
    {
        const float lw = lab.getWidth(), lh = lab.getHeight();
        const float corner = lw * 0.012f;

        // Paper, with a faint grain so it does not look like a flat fill.
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4eddc), lab.getX(), lab.getY(),
                                                 juce::Colour (0xffe1d6b8), lab.getX(), lab.getBottom(), false));
        g.fillRoundedRectangle (lab, corner);
        for (int row = (int) lab.getY(); row < (int) lab.getBottom(); row += 2)
        {
            g.setColour (juce::Colours::black.withAlpha (0.018f * materials::hash01 (row, 3)));
            g.fillRect (lab.getX(), (float) row, lw, 1.0f);
        }

        // Colour band with the cassette number and the side marker.
        const auto band = lab.removeFromTop (lh * 0.33f);
        g.setGradientFill (juce::ColourGradient (colour.brighter (0.15f), band.getX(), band.getY(),
                                                 colour.darker (0.25f), band.getX(), band.getBottom(), false));
        g.fillRoundedRectangle (band.withHeight (band.getHeight() + corner), corner);

        // Number and name share the coloured header: in a box only this strip of each tape shows.
        g.setColour (juce::Colours::white.withAlpha (0.96f));
        const auto numberFont = materials::font (band.getHeight() * 0.80f, true, 0.02f);
        const float numberWidth = juce::GlyphArrangement::getStringWidth (numberFont, numberText);
        const auto textArea = band.withTrimmedLeft (lw * 0.035f);
        g.setFont (numberFont);
        g.drawText (numberText, textArea, juce::Justification::centredLeft, false);
        g.setFont (materials::font (band.getHeight() * 0.58f, true, 0.06f).withHorizontalScale (0.92f));
        g.drawText (titleText, textArea.withTrimmedLeft (numberWidth + lw * 0.035f).withTrimmedRight (lw * 0.14f),
                    juce::Justification::centredLeft, true);

        const float badge = band.getHeight() * 0.62f;
        const auto badgeArea = juce::Rectangle<float> (badge, badge).withCentre ({ band.getRight() - lw * 0.05f - badge * 0.5f,
                                                                                    band.getCentreY() });
        g.setColour (juce::Colours::white.withAlpha (0.92f));
        g.fillEllipse (badgeArea);
        g.setColour (colour.darker (0.4f));
        g.setFont (materials::font (badge * 0.66f, true));
        g.drawText ("A", badgeArea, juce::Justification::centred, false);

        // Printed brand in dark ink, a ruled line, then the small print.
        const float titleHeight = lh * 0.25f;
        const auto titleArea = juce::Rectangle<float> (lab.getX() + lw * 0.035f, lab.getY() + lh * 0.04f,
                                                       lw * 0.93f, titleHeight);
        g.setColour (juce::Colour (0xff23262b));
        g.setFont (materials::font (titleHeight * 0.86f, true, 0.10f).withHorizontalScale (0.9f));
        g.drawText ("B.A.U", titleArea, juce::Justification::centredLeft, false);
        g.setFont (materials::font (titleHeight * 0.50f, true, 0.12f));
        g.drawText ("C60", titleArea, juce::Justification::centredRight, false);

        const float ruleY = titleArea.getBottom() + lh * 0.035f;
        g.setColour (juce::Colour (0xff3b5f9a).withAlpha (0.35f));
        g.drawHorizontalLine ((int) ruleY, lab.getX() + lw * 0.035f, lab.getRight() - lw * 0.035f);
        g.drawHorizontalLine ((int) (ruleY + lh * 0.13f), lab.getX() + lw * 0.035f, lab.getRight() - lw * 0.035f);

        g.setColour (juce::Colour (0xff5a5e66));
        g.setFont (materials::font (lh * 0.095f, false, 0.08f));
        g.drawText (subtitleText,
                    juce::Rectangle<float> (lab.getX() + lw * 0.035f, ruleY + lh * 0.015f, lw * 0.93f, lh * 0.11f),
                    juce::Justification::centredLeft, true);
    }

    void paintWindow (juce::Graphics& g, juce::Rectangle<float> win) const
    {
        const float corner = win.getHeight() * 0.28f;

        // Smoked window with an inset edge.
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1b1e24), win.getX(), win.getY(),
                                                 juce::Colour (0xff0b0c0f), win.getX(), win.getBottom(), false));
        g.fillRoundedRectangle (win, corner);

        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (win, corner);
            g.reduceClipRegion (clip);

            const float reel = win.getHeight() * 0.48f;
            const auto left = juce::Point<float> (win.getX() + win.getWidth() * 0.25f, win.getCentreY());
            const auto right = juce::Point<float> (win.getX() + win.getWidth() * 0.75f, win.getCentreY());

            // Tape: a brown strand between the packs and the two wound packs.
            g.setColour (juce::Colour (0xff4a3426));
            g.fillRect (left.x, win.getBottom() - win.getHeight() * 0.20f, right.x - left.x, win.getHeight() * 0.05f);
            paintTapePack (g, left, reel * 1.00f);
            paintTapePack (g, right, reel * 0.72f);
            paintHub (g, left, reel * 0.54f, reelAngle);
            paintHub (g, right, reel * 0.54f, reelAngle * 1.35f);
        }

        // Glass glare, then the sunken rim.
        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (win, corner);
            g.reduceClipRegion (clip);
            juce::Path glare;
            glare.startNewSubPath (win.getX(), win.getY());
            glare.lineTo (win.getX() + win.getWidth() * 0.62f, win.getY());
            glare.lineTo (win.getX() + win.getWidth() * 0.34f, win.getBottom());
            glare.lineTo (win.getX(), win.getBottom());
            glare.closeSubPath();
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.16f), win.getX(), win.getY(),
                                                     juce::Colours::white.withAlpha (0.0f), win.getCentreX(), win.getBottom(), false));
            g.fillPath (glare);
        }
        materials::drawBevel (g, win, corner, false);
    }

    static void paintTapePack (juce::Graphics& g, juce::Point<float> c, float r)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5b4232), c.x - r * 0.4f, c.y - r * 0.5f,
                                                 juce::Colour (0xff261a13), c.x + r, c.y + r, true));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawEllipse (c.x - r * 0.97f, c.y - r * 0.97f, r * 1.94f, r * 1.94f, 0.8f);
    }

    static void paintHub (juce::Graphics& g, juce::Point<float> c, float r, float angle)
    {
        g.setColour (juce::Colour (0xffe9ecee));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);

        const float hole = r * 0.64f;
        g.setColour (juce::Colour (0xff0d0e11));
        g.fillEllipse (c.x - hole, c.y - hole, hole * 2.0f, hole * 2.0f);

        // Six teeth pointing into the hole, rotating with the hub.
        g.setColour (juce::Colour (0xffe9ecee));
        for (int i = 0; i < 6; ++i)
        {
            juce::Path tooth;
            tooth.addRectangle (-r * 0.07f, -hole * 1.02f, r * 0.14f, r * 0.30f);
            g.fillPath (tooth, juce::AffineTransform::rotation (angle + (float) i * juce::MathConstants<float>::pi / 3.0f)
                                   .translated (c.x, c.y));
        }

        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 0.8f);
    }

    void paintBottomPlate (juce::Graphics& g, juce::Rectangle<float> body) const
    {
        const float bx = body.getX(), by = body.getY(), bw = body.getWidth(), bh = body.getHeight();

        juce::Path plate;
        plate.startNewSubPath (bx + bw * 0.14f, by + bh - bh * 0.012f);
        plate.lineTo (bx + bw * 0.86f, by + bh - bh * 0.012f);
        plate.lineTo (bx + bw * 0.80f, by + bh * 0.895f);
        plate.lineTo (bx + bw * 0.20f, by + bh * 0.895f);
        plate.closeSubPath();

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c3037), bx, by + bh * 0.895f,
                                                 juce::Colour (0xff111317), bx, by + bh, false));
        g.fillPath (plate);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.strokePath (plate, juce::PathStrokeType (1.0f));

        g.setColour (juce::Colour (0xff050608));
        for (const float f : { 0.30f, 0.70f })
            g.fillEllipse (bx + bw * f - bw * 0.022f, by + bh * 0.935f - bw * 0.022f, bw * 0.044f, bw * 0.044f);
        for (const float f : { 0.44f, 0.56f })
            g.fillRect (bx + bw * f - bw * 0.008f, by + bh * 0.925f, bw * 0.016f, bh * 0.032f);
    }

    juce::String numberText, titleText, subtitleText;
    juce::Colour colour;
    juce::String dragDescription;

    float hover = 0.0f;
    float reelAngle = 0.0f;
    bool hovered = false;
    bool spinning = false;
    bool dragStarted = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Cassette)
};
