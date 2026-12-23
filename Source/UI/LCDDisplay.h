#pragma once

#include "Materials.h"
#include "LcdFormat.h"

// The deck's backlit LCD: cassette name, status with an indicator lamp, and a seven-segment tape counter
// that shows its unlit segments faintly, like a real liquid-crystal panel. Text changes cross-fade.
class LCDDisplay : public juce::Component, private juce::Timer
{
public:
    LCDDisplay() = default;
    ~LCDDisplay() override { stopTimer(); }

    void setText (const juce::String& name, const juce::String& status, int counterSeconds)
    {
        const auto newName = lcdformat::fit (name, 16);
        const auto newStatus = lcdformat::fit (status, 10);
        const auto newCounter = lcdformat::counter (counterSeconds);

        const bool textChanged = (newName != nameText) || (newStatus != statusText);
        if (textChanged)
        {
            previousName = nameText;
            previousStatus = statusText;
            nameText = newName;
            statusText = newStatus;
            fade = 0.0f;
            startTimerHz (30);
        }

        if (textChanged || newCounter != counterText)
        {
            counterText = newCounter;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto outer = getLocalBounds().toFloat().reduced (1.0f);
        const float corner = outer.getHeight() * 0.09f;

        // Graphite bezel, then the glass sunk into it.
        materials::drawBrushedMetal (g, outer, corner, juce::Colour (0xff3b4048));
        const auto glass = outer.reduced (outer.getHeight() * 0.10f, outer.getHeight() * 0.12f);
        const float glassCorner = corner * 0.5f;

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffcfe6f0), glass.getCentreX(), glass.getY(),
                                                 juce::Colour (0xff9cc4d9), glass.getCentreX(), glass.getBottom(), false));
        g.fillRoundedRectangle (glass, glassCorner);

        // Backlight falling off toward the edges.
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.28f), glass.getCentreX(), glass.getCentreY(),
                                                 juce::Colours::transparentWhite, glass.getX(), glass.getY(), true));
        g.fillRoundedRectangle (glass, glassCorner);

        const auto ink = juce::Colour (0xff11263b);
        const float gh = glass.getHeight(), gw = glass.getWidth();

        // Left: name and status.
        const auto left = glass.reduced (gh * 0.10f, gh * 0.08f).withWidth (gw * 0.52f);
        const auto nameArea = left.withHeight (gh * 0.46f);
        const auto statusArea = left.withTop (nameArea.getBottom() + gh * 0.04f).withHeight (gh * 0.26f);

        // Shrinks a name that is too long for the panel instead of cutting it off.
        const auto fitted = [&nameArea] (const juce::String& text)
        {
            auto f = materials::font (nameArea.getHeight() * 0.78f, true, 0.04f, true);
            const float width = juce::GlyphArrangement::getStringWidth (f, text);
            if (width > nameArea.getWidth() && width > 0.0f)
                f = f.withHeight (f.getHeight() * nameArea.getWidth() / width);
            return f;
        };

        const juce::String shownName = nameText.isEmpty() ? juce::String ("NO TAPE") : nameText;
        g.setFont (fitted (previousName));
        g.setColour (ink.withAlpha (previousName.isEmpty() ? 1.0f : 1.0f - fade));
        g.drawText (previousName, nameArea, juce::Justification::centredLeft, false);
        g.setFont (fitted (shownName));
        g.setColour (ink.withAlpha (previousName.isEmpty() ? 1.0f : fade));
        g.drawText (shownName, nameArea, juce::Justification::centredLeft, false);

        const float lamp = statusArea.getHeight() * 0.46f;
        const auto lampArea = juce::Rectangle<float> (lamp, lamp).withCentre ({ statusArea.getX() + lamp * 0.5f, statusArea.getCentreY() });
        const bool active = statusText == "ACTIVE";
        g.setColour (active ? juce::Colour (0xffd9803a) : juce::Colour (0xff11263b).withAlpha (0.18f));
        g.fillEllipse (lampArea);
        if (active)
        {
            g.setColour (juce::Colour (0xffd9803a).withAlpha (0.35f));
            g.fillEllipse (lampArea.expanded (lamp * 0.45f));
        }

        g.setFont (materials::font (statusArea.getHeight() * 0.74f, true, 0.10f, true));
        g.setColour (ink.withAlpha (0.88f));
        g.drawText (statusText.isEmpty() ? juce::String ("STANDBY") : statusText,
                    statusArea.withTrimmedLeft (lamp * 1.8f), juce::Justification::centredLeft, false);

        // Right: tape counter in seven segments.
        const auto right = glass.reduced (gh * 0.10f, gh * 0.10f).withTrimmedLeft (gw * 0.52f);
        g.setFont (materials::font (gh * 0.115f, true, 0.12f));
        g.setColour (ink.withAlpha (0.65f));
        g.drawText ("COUNTER", right.withHeight (gh * 0.16f), juce::Justification::centredRight, false);

        const auto digitsArea = right.withTrimmedTop (gh * 0.20f);
        paintCounter (g, digitsArea, ink);

        // Glass reflection over everything.
        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (glass, glassCorner);
            g.reduceClipRegion (clip);
            juce::Path glare;
            glare.startNewSubPath (glass.getX(), glass.getY());
            glare.lineTo (glass.getRight(), glass.getY());
            glare.lineTo (glass.getRight(), glass.getY() + gh * 0.22f);
            glare.quadraticTo (glass.getCentreX(), glass.getY() + gh * 0.50f, glass.getX(), glass.getY() + gh * 0.30f);
            glare.closeSubPath();
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.30f), glass.getX(), glass.getY(),
                                                     juce::Colours::white.withAlpha (0.02f), glass.getX(), glass.getY() + gh * 0.5f, false));
            g.fillPath (glare);
        }

        materials::drawBevel (g, glass, glassCorner, false);
        materials::drawBevel (g, outer, corner, true);
    }

private:
    void timerCallback() override
    {
        fade = juce::jmin (1.0f, fade + 0.12f);
        if (fade >= 1.0f)
        {
            previousName.clear();
            previousStatus.clear();
            stopTimer();
        }
        repaint();
    }

    void paintCounter (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour ink) const
    {
        // Four digits and a colon: digit cells of width 1, the colon 0.45.
        const float unit = area.getWidth() / (4.0f + 0.45f + 0.2f);
        const float digitH = juce::jmin (area.getHeight(), unit * 1.9f);
        const float top = area.getCentreY() - digitH * 0.5f;
        float x = area.getRight() - (4.0f + 0.45f) * unit - unit * 0.05f;

        const juce::String digits = counterText.isEmpty() ? juce::String ("00:00") : counterText;
        for (int i = 0; i < digits.length(); ++i)
        {
            const juce::juce_wchar ch = digits[i];
            if (ch == ':')
            {
                const float dot = unit * 0.13f;
                g.setColour (ink);
                g.fillRect (x + unit * 0.16f, top + digitH * 0.30f, dot, dot);
                g.fillRect (x + unit * 0.16f, top + digitH * 0.66f, dot, dot);
                x += unit * 0.45f;
            }
            else
            {
                paintDigit (g, { x + unit * 0.08f, top, unit * 0.78f, digitH }, (int) (ch - '0'), ink);
                x += unit;
            }
        }
    }

    // Segment bits: a(top) b(top-right) c(bottom-right) d(bottom) e(bottom-left) f(top-left) g(middle).
    static void paintDigit (juce::Graphics& g, juce::Rectangle<float> cell, int value, juce::Colour ink)
    {
        static const int masks[10] = { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };
        const int mask = (value >= 0 && value <= 9) ? masks[value] : 0;

        const float t = cell.getWidth() * 0.17f;
        const float x0 = cell.getX(), x1 = cell.getRight();
        const float y0 = cell.getY(), y1 = cell.getBottom(), ym = cell.getCentreY();
        const float gap = t * 0.14f;

        auto horizontal = [t, gap] (float xa, float xb, float yc)
        {
            juce::Path p;
            p.startNewSubPath (xa + gap, yc);
            p.lineTo (xa + gap + t * 0.5f, yc - t * 0.5f);
            p.lineTo (xb - gap - t * 0.5f, yc - t * 0.5f);
            p.lineTo (xb - gap, yc);
            p.lineTo (xb - gap - t * 0.5f, yc + t * 0.5f);
            p.lineTo (xa + gap + t * 0.5f, yc + t * 0.5f);
            p.closeSubPath();
            return p;
        };

        auto vertical = [t, gap] (float xc, float ya, float yb)
        {
            juce::Path p;
            p.startNewSubPath (xc, ya + gap);
            p.lineTo (xc + t * 0.5f, ya + gap + t * 0.5f);
            p.lineTo (xc + t * 0.5f, yb - gap - t * 0.5f);
            p.lineTo (xc, yb - gap);
            p.lineTo (xc - t * 0.5f, yb - gap - t * 0.5f);
            p.lineTo (xc - t * 0.5f, ya + gap + t * 0.5f);
            p.closeSubPath();
            return p;
        };

        const juce::Path segments[7] = {
            horizontal (x0 + t * 0.5f, x1 - t * 0.5f, y0 + t * 0.5f),
            vertical (x1 - t * 0.5f, y0 + t * 0.5f, ym),
            vertical (x1 - t * 0.5f, ym, y1 - t * 0.5f),
            horizontal (x0 + t * 0.5f, x1 - t * 0.5f, y1 - t * 0.5f),
            vertical (x0 + t * 0.5f, ym, y1 - t * 0.5f),
            vertical (x0 + t * 0.5f, y0 + t * 0.5f, ym),
            horizontal (x0 + t * 0.5f, x1 - t * 0.5f, ym)
        };

        // Italic slant, anchored at the baseline.
        const auto slant = juce::AffineTransform::translation (0.0f, -y1)
                               .followedBy (juce::AffineTransform::shear (-0.10f, 0.0f))
                               .followedBy (juce::AffineTransform::translation (0.0f, y1));

        for (int s = 0; s < 7; ++s)
        {
            const bool lit = (mask & (1 << s)) != 0;
            g.setColour (lit ? ink : ink.withAlpha (0.07f));
            g.fillPath (segments[s], slant);
        }
    }

    juce::String nameText, statusText, counterText;
    juce::String previousName, previousStatus;
    float fade = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LCDDisplay)
};
