#pragma once

#include "Materials.h"
#include "DSP/EffectTypes.h"
#include <array>
#include <memory>

// Small knurled metal knobs with a printed scale, like the controls on a portable deck.
class TapeLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        const auto area = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
        const float r = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 7.0f;
        const auto c = area.getCentre();
        const float angle = startAngle + sliderPos * (endAngle - startAngle);

        const auto dir = [] (float a) { return juce::Point<float> (std::sin (a), -std::cos (a)); };

        // Printed scale around the knob.
        for (int i = 0; i <= 10; ++i)
        {
            const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
            const bool major = (i % 5 == 0);
            const auto d = dir (a);
            g.setColour (juce::Colour (0xffd9dde2).withAlpha (major ? 0.90f : 0.55f));
            g.drawLine (c.x + d.x * (r + 2.5f), c.y + d.y * (r + 2.5f),
                        c.x + d.x * (r + (major ? 7.0f : 5.0f)), c.y + d.y * (r + (major ? 7.0f : 5.0f)),
                        major ? 1.5f : 1.0f);
        }

        // Contact shadow.
        g.setColour (juce::Colours::black.withAlpha (0.50f));
        g.fillEllipse (c.x - r + 1.0f, c.y - r + 3.0f, r * 2.0f, r * 2.0f);

        // Knurled skirt.
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe9ecef), c.x - r * 0.5f, c.y - r * 0.7f,
                                                 juce::Colour (0xff4b5058), c.x + r * 0.8f, c.y + r, true));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);

        for (int i = 0; i < 48; ++i)
        {
            const float a = (float) i * juce::MathConstants<float>::twoPi / 48.0f;
            const auto d = dir (a);
            g.setColour (juce::Colours::black.withAlpha (0.22f + 0.18f * materials::hash01 (i, 2)));
            g.drawLine (c.x + d.x * r * 0.86f, c.y + d.y * r * 0.86f, c.x + d.x * r * 0.985f, c.y + d.y * r * 0.985f, 1.0f);
        }

        // Cap.
        const float cap = r * 0.70f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f6f8), c.x - cap * 0.6f, c.y - cap * 0.8f,
                                                 juce::Colour (0xff7a8089), c.x + cap, c.y + cap, true));
        g.fillEllipse (c.x - cap, c.y - cap, cap * 2.0f, cap * 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawEllipse (c.x - cap, c.y - cap, cap * 2.0f, cap * 2.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawEllipse (c.x - cap + 1.2f, c.y - cap + 1.2f, cap * 2.0f - 2.4f, cap * 2.0f - 2.4f, 0.8f);

        // Pointer in muted orange.
        const auto d = dir (angle);
        g.setColour (juce::Colour (0xffd9803a));
        g.drawLine (c.x + d.x * cap * 0.28f, c.y + d.y * cap * 0.28f, c.x + d.x * cap * 0.94f, c.y + d.y * cap * 0.94f, 2.6f);

        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.2f);
    }
};

// Shows the controls of the selected tape: names come from paramLabel(), so the labels always match
// the cassette in the deck. Knobs are bound to that slot's parameters.
class EffectControls : public juce::Component
{
public:
    using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    EffectControls (juce::AudioProcessorValueTreeState& state, juce::LookAndFeel& laf) : apvts (state)
    {
        for (auto& s : sliders)
        {
            s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
            s.setPopupDisplayEnabled (true, true, nullptr);
            s.setLookAndFeel (&laf);
            s.setVisible (false);
            addAndMakeVisible (s);
        }
    }

    ~EffectControls() override
    {
        for (auto& s : sliders)
            s.setLookAndFeel (nullptr);
    }

    // slot: 0..3. EffectType::None clears the controls.
    void setSlot (int slotIndex, EffectType newType)
    {
        if (slotIndex == slot && newType == type)
            return;

        slot = slotIndex;
        type = newType;

        for (auto& a : attachments)
            a.reset();

        for (int k = 0; k < 4; ++k)
        {
            const bool used = type != EffectType::None && juce::String (paramLabel (type, k)).isNotEmpty();
            sliders[(size_t) k].setVisible (used);
            if (used)
            {
                sliders[(size_t) k].setDoubleClickReturnValue (true, 0.5);
                attachments[(size_t) k] = std::make_unique<Attachment> (
                    apvts, "slot" + juce::String (slot + 1) + "_p" + juce::String (k + 1), sliders[(size_t) k]);
            }
        }

        resized();
        repaint();
    }

    int usedKnobCount() const
    {
        int n = 0;
        for (const auto& s : sliders)
            if (s.isVisible())
                ++n;
        return n;
    }

    void paint (juce::Graphics& g) override
    {
        const auto panel = getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff23272d), panel.getX(), panel.getY(),
                                                 juce::Colour (0xff15181c), panel.getX(), panel.getBottom(), false));
        g.fillRoundedRectangle (panel, 7.0f);
        materials::drawBevel (g, panel, 7.0f, false);

        if (type == EffectType::None)
        {
            g.setColour (juce::Colour (0xffaab1ba));
            g.setFont (materials::font (panel.getHeight() * 0.17f, true, 0.12f));
            g.drawText ("NO TAPE LOADED", panel.withTrimmedBottom (panel.getHeight() * 0.18f), juce::Justification::centred, false);
            g.setColour (juce::Colour (0xff7e8791));
            g.setFont (materials::font (panel.getHeight() * 0.115f, false, 0.06f));
            g.drawText ("Drag a cassette onto the deck", panel.withTrimmedTop (panel.getHeight() * 0.50f),
                        juce::Justification::centred, false);
            return;
        }

        g.setColour (juce::Colour (0xffe6e9ed));
        g.setFont (materials::font (panel.getHeight() * 0.115f, true, 0.14f));
        for (int k = 0; k < 4; ++k)
        {
            const auto& s = sliders[(size_t) k];
            if (! s.isVisible())
                continue;

            const auto bounds = s.getBounds().toFloat();
            g.drawText (paramLabel (type, k),
                        juce::Rectangle<float> (bounds.getX() - 8.0f, bounds.getBottom() - 1.0f, bounds.getWidth() + 16.0f, panel.getHeight() * 0.20f),
                        juce::Justification::centred, false);
        }
    }

    void resized() override
    {
        const int used = usedKnobCount();
        if (used == 0)
            return;

        const auto area = getLocalBounds().reduced (10, 8);
        const int labelBand = juce::roundToInt ((float) area.getHeight() * 0.22f);
        const int knob = juce::jmin (area.getHeight() - labelBand, area.getWidth() / 4 - 6);
        const int cell = area.getWidth() / 4;
        const int startX = area.getX() + (area.getWidth() - cell * used) / 2;

        int index = 0;
        for (auto& s : sliders)
        {
            if (! s.isVisible())
                continue;
            s.setBounds (juce::Rectangle<int> (knob, knob).withCentre ({ startX + cell * index + cell / 2, area.getY() + knob / 2 + 2 }));
            ++index;
        }
    }

private:
    juce::AudioProcessorValueTreeState& apvts;
    int slot = -1;
    EffectType type = EffectType::None;
    std::array<juce::Slider, 4> sliders;
    std::array<std::unique_ptr<Attachment>, 4> attachments; // declared after the sliders: destroyed first
};
