#pragma once

#include "Cassette.h"
#include <memory>
#include <vector>

// A cassette storage case. Closed, a frosted lid with a latch covers the tapes; click the lid or the
// brass header and it swings up on its hinge, revealing the tapes standing in a stack. Only the
// coloured header of each tape shows; hover lifts one, drag takes it out.
class CassetteBox : public juce::Component, private juce::Timer
{
public:
    CassetteBox (const juce::String& boxTitle, const juce::String& boxSubtitle,
                 std::vector<std::unique_ptr<Cassette>> tapes)
        : title (boxTitle), subtitle (boxSubtitle), cassettes (std::move (tapes))
    {
        for (auto& c : cassettes)
        {
            addChildComponent (*c); // hidden until the lid is up
            c->setVisible (false);
        }
    }

    ~CassetteBox() override { stopTimer(); }

    bool isOpen() const { return open; }

    // animate = false jumps straight to the end state (used when restoring the UI and in tests).
    void setOpen (bool shouldOpen, bool animate = true)
    {
        open = shouldOpen;
        if (! animate)
        {
            lid = open ? 1.0f : 0.0f;
            stopTimer();
            updateChildVisibility();
            repaint();
            return;
        }
        startTimerHz (60);
    }

    void paint (juce::Graphics& g) override
    {
        const auto all = getLocalBounds().toFloat().reduced (3.0f);
        const float corner = 10.0f;

        materials::drawShadow (g, all, corner, 10.0f, 0.55f, { 0, 4 });

        // Outer shell: dark smoked polystyrene.
        materials::drawTranslucentPlastic (g, all, corner, juce::Colour (0xff3a404a), 0.97f);

        // Inside of the case, below the header: dark felt.
        const auto well = interior().toFloat().expanded (8.0f, 6.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0e1013), well.getX(), well.getY(),
                                                 juce::Colour (0xff1c2026), well.getX(), well.getBottom(), false));
        g.fillRoundedRectangle (well, 6.0f);
        for (int row = (int) well.getY(); row < (int) well.getBottom(); row += 2)
        {
            g.setColour (juce::Colours::white.withAlpha (0.02f * materials::hash01 (row, 11)));
            g.fillRect (well.getX(), (float) row, well.getWidth(), 1.0f);
        }
        materials::drawBevel (g, well, 6.0f, false);

        paintHeader (g);
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        if (lid <= 0.001f)
        {
            paintLid (g, 0.0f);
            return;
        }
        if (lid < 0.999f)
            paintLid (g, lid);
        else
            paintRaisedLid (g);
    }

    void resized() override
    {
        const auto rows = uilayout::stackRows (interior().withTrimmedTop (stackInset), (int) cassettes.size());
        for (size_t i = 0; i < cassettes.size(); ++i)
            if (i < rows.size())
                cassettes[i]->setBounds (rows[i]);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.getDistanceFromDragStart() > 5)
            return;

        // The header and the lid toggle the case; the tapes handle their own clicks.
        if (headerArea().contains (e.getPosition()) || (lid < 0.9f && interior().contains (e.getPosition())))
            setOpen (! open);
    }

    juce::MouseCursor getMouseCursor() override
    {
        return juce::MouseCursor::PointingHandCursor;
    }

private:
    juce::Rectangle<int> headerArea() const { return getLocalBounds().reduced (6).removeFromTop (46); }

    juce::Rectangle<int> interior() const
    {
        auto r = getLocalBounds().reduced (6);
        r.removeFromTop (54);
        return r.reduced (8, 6);
    }

    void timerCallback() override
    {
        const float target = open ? 1.0f : 0.0f;
        lid += (target - lid) * 0.16f;
        if (std::abs (lid - target) < 0.004f)
        {
            lid = target;
            stopTimer();
        }
        updateChildVisibility();
        repaint();
    }

    void updateChildVisibility()
    {
        const bool show = lid > 0.02f;
        for (auto& c : cassettes)
            if (c->isVisible() != show)
                c->setVisible (show);
    }

    void paintHeader (juce::Graphics& g) const
    {
        const auto head = headerArea().toFloat();
        materials::drawBrushedMetal (g, head, 6.0f, juce::Colour (0xffb7bec6));
        materials::drawBevel (g, head, 6.0f, true);

        g.setColour (juce::Colour (0xff1d2128));
        g.setFont (materials::font (head.getHeight() * 0.44f, true, 0.12f).withHorizontalScale (0.92f));
        g.drawText (title, head.withTrimmedLeft (16.0f).withHeight (head.getHeight() * 0.62f),
                    juce::Justification::bottomLeft, false);
        g.setColour (juce::Colour (0xff3c424b));
        g.setFont (materials::font (head.getHeight() * 0.24f, false, 0.14f));
        g.drawText (subtitle, head.withTrimmedLeft (16.0f).withTrimmedTop (head.getHeight() * 0.64f),
                    juce::Justification::topLeft, false);

        // Latch indicator: lit orange when open.
        const float d = head.getHeight() * 0.26f;
        const auto lamp = juce::Rectangle<float> (d, d).withCentre ({ head.getRight() - 20.0f, head.getCentreY() });
        g.setColour (open ? juce::Colour (0xffd9803a) : juce::Colour (0xff1d2128).withAlpha (0.35f));
        g.fillEllipse (lamp);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawEllipse (lamp, 1.0f);
    }

    // Lid hinged at the top of the case. `progress` 0 = shut flat over the tapes; as it opens it
    // foreshortens toward the hinge and its far edge narrows, like a lid tilting back.
    void paintLid (juce::Graphics& g, float progress) const
    {
        const auto in = interior().toFloat().expanded (8.0f, 6.0f);
        const float height = in.getHeight() * (1.0f - progress) + 8.0f * progress; // open: a thin strip at the hinge
        if (height < 2.0f)
            return;

        const float inset = in.getWidth() * 0.06f * progress;
        const juce::Rectangle<float> lidBounds (in.getX(), in.getY(), in.getWidth(), height);

        juce::Path p;
        p.startNewSubPath (lidBounds.getX(), lidBounds.getY());
        p.lineTo (lidBounds.getRight(), lidBounds.getY());
        p.lineTo (lidBounds.getRight() - inset, lidBounds.getBottom());
        p.lineTo (lidBounds.getX() + inset, lidBounds.getBottom());
        p.closeSubPath();

        // Shadow the lid throws on the tapes below it.
        if (progress > 0.0f)
        {
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (in.toNearestInt());
            const float reach = 6.0f + 20.0f * (1.0f - progress); // the shadow shortens as the lid stands up
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.50f), 0.0f, lidBounds.getBottom(),
                                                     juce::Colours::transparentBlack, 0.0f, lidBounds.getBottom() + reach, false));
            g.fillRect (in.withTop (lidBounds.getBottom()).withHeight (reach));
        }

        // Frosted clear plastic.
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc8d3de).withAlpha (0.93f), lidBounds.getX(), lidBounds.getY(),
                                                 juce::Colour (0xff8896a6).withAlpha (0.93f), lidBounds.getX(), lidBounds.getBottom(), false));
        g.fillPath (p);

        {
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (p);
            for (int row = (int) lidBounds.getY(); row < (int) lidBounds.getBottom(); row += 2)
            {
                g.setColour (juce::Colours::white.withAlpha (0.05f * materials::hash01 (row, 5)));
                g.fillRect (lidBounds.getX(), (float) row, lidBounds.getWidth(), 1.0f);
            }

            juce::Path sheen;
            sheen.startNewSubPath (lidBounds.getX(), lidBounds.getY());
            sheen.lineTo (lidBounds.getX() + lidBounds.getWidth() * 0.55f, lidBounds.getY());
            sheen.lineTo (lidBounds.getX() + lidBounds.getWidth() * 0.15f, lidBounds.getBottom());
            sheen.lineTo (lidBounds.getX(), lidBounds.getBottom());
            sheen.closeSubPath();
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.30f), lidBounds.getX(), lidBounds.getY(),
                                                     juce::Colours::white.withAlpha (0.0f), lidBounds.getCentreX(), lidBounds.getBottom(), false));
            g.fillPath (sheen);

            // Printed lid label, only readable while the lid is mostly shut.
            const float labelAlpha = juce::jlimit (0.0f, 1.0f, 1.0f - progress * 2.2f);
            if (labelAlpha > 0.0f)
            {
                const float labelH = juce::jmin (lidBounds.getHeight() * 0.30f, lidBounds.getWidth() * 0.26f);
                const auto lab = juce::Rectangle<float> (lidBounds.getWidth() * 0.76f, labelH).withCentre (lidBounds.getCentre());
                g.setColour (juce::Colour (0xfff1e9d2).withAlpha (labelAlpha));
                g.fillRoundedRectangle (lab, 3.0f);
                g.setColour (juce::Colour (0xff23262b).withAlpha (labelAlpha));
                g.setFont (materials::font (lab.getHeight() * 0.50f, true, 0.12f).withHorizontalScale (0.92f));
                g.drawText (title, lab.withTrimmedLeft (10.0f), juce::Justification::centredLeft, false);
                g.setColour (juce::Colour (0xff5a5e66).withAlpha (labelAlpha));
                g.setFont (materials::font (lab.getHeight() * 0.24f, false, 0.14f));
                g.drawText (subtitle, lab.withTrimmedLeft (10.0f).withTrimmedTop (lab.getHeight() * 0.64f),
                            juce::Justification::centredLeft, false);
            }
        }

        g.setColour (juce::Colours::white.withAlpha (0.38f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawLine (lidBounds.getX() + inset, lidBounds.getBottom(), lidBounds.getRight() - inset, lidBounds.getBottom(), 1.4f);

        // Latch on the free edge.
        const float latchW = in.getWidth() * 0.16f;
        const auto latch = juce::Rectangle<float> (latchW, 9.0f).withCentre ({ in.getCentreX(), lidBounds.getBottom() - 5.0f });
        materials::drawBrushedMetal (g, latch, 2.0f, juce::Colour (0xffc4cad1));
        materials::drawBevel (g, latch, 2.0f, true);
    }

    // Fully open: the lid is a thin strip standing up behind the hinge.
    void paintRaisedLid (juce::Graphics& g) const
    {
        paintLid (g, 1.0f);
    }

    static constexpr int stackInset = 16; // room under the hinge for the raised lid

    juce::String title, subtitle;
    std::vector<std::unique_ptr<Cassette>> cassettes;
    float lid = 0.0f; // 0 = shut, 1 = fully open
    bool open = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CassetteBox)
};
