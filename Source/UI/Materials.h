#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace uilayout
{
// Largest rectangle with the given width/height ratio that fits inside `area`, centred in it.
inline juce::Rectangle<float> fitAspect (juce::Rectangle<float> area, float aspect)
{
    if (area.isEmpty() || aspect <= 0.0f)
        return {};

    float w = area.getWidth();
    float h = w / aspect;
    if (h > area.getHeight())
    {
        h = area.getHeight();
        w = h * aspect;
    }
    return juce::Rectangle<float> (w, h).withCentre (area.getCentre());
}

// Cassette components keep a 7% / 10% margin around the body so shadow and hover growth fit.
constexpr float kCassetteCompHeightPerWidth = 0.6804f; // (0.86 w / 1.58) / 0.80
constexpr float kStackStep = 0.23f;                    // fraction of a cassette's height that stays visible in a stack

// Cassettes standing in a box, each one covering the lower part of the previous one so only its
// header strip shows. Rows are centred horizontally, start at the top of `area`, and always fit inside it.
inline std::vector<juce::Rectangle<int>> stackRows (juce::Rectangle<int> area, int count)
{
    std::vector<juce::Rectangle<int>> rows;
    if (count <= 0 || area.isEmpty())
        return rows;

    const float steps = 1.0f + kStackStep * (float) (count - 1);
    const float compH = juce::jmin ((float) area.getWidth() * kCassetteCompHeightPerWidth, (float) area.getHeight() / steps);
    const int h = juce::jmax (1, (int) std::floor (compH));
    const int w = juce::jmin (area.getWidth(), juce::jmax (1, (int) std::floor ((float) h / kCassetteCompHeightPerWidth)));
    const int step = juce::jmax (1, (int) std::floor (kStackStep * (float) h));
    const int x = area.getX() + (area.getWidth() - w) / 2;

    for (int i = 0; i < count; ++i)
    {
        auto row = juce::Rectangle<int> (x, area.getY() + i * step, w, h);
        row = row.withBottomY (juce::jmin (row.getBottom(), area.getBottom())); // never spill past the area
        rows.push_back (row);
    }
    return rows;
}
} // namespace uilayout

// Procedural materials: everything in the plugin is drawn from these, so plastic, metal and paper
// stay consistent and the editor scales to any size without bitmaps.
namespace materials
{
// Deterministic noise in 0..1, so grain does not shimmer between repaints.
inline float hash01 (int a, int b)
{
    juce::uint32 n = (juce::uint32) a * 374761393u + (juce::uint32) b * 668265263u;
    n = (n ^ (n >> 13)) * 1274126177u;
    n ^= (n >> 16);
    return (float) (n & 0xffffu) / 65535.0f;
}

inline juce::Font font (float height, bool bold = true, float kerning = 0.0f, bool mono = false)
{
    auto options = juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain);
    if (mono)
        options = options.withName (juce::Font::getDefaultMonospacedFontName());
    return juce::Font (options).withExtraKerningFactor (kerning);
}

inline void drawShadow (juce::Graphics& g, juce::Rectangle<float> area, float corner,
                        float radius, float alpha, juce::Point<int> offset)
{
    juce::Path p;
    p.addRoundedRectangle (area, corner);
    juce::DropShadow (juce::Colours::black.withAlpha (alpha), juce::roundToInt (radius), offset).drawForPath (g, p);
}

// Light edge on top/left and dark edge on bottom/right (or the reverse when sunken).
inline void drawBevel (juce::Graphics& g, juce::Rectangle<float> area, float corner, bool raised)
{
    const auto hi = juce::Colours::white.withAlpha (raised ? 0.55f : 0.20f);
    const auto lo = juce::Colours::black.withAlpha (raised ? 0.40f : 0.60f);

    g.setGradientFill (juce::ColourGradient (raised ? hi : lo, area.getX(), area.getY(),
                                             raised ? lo : hi, area.getRight(), area.getBottom(), false));
    g.drawRoundedRectangle (area.reduced (0.6f), corner, 1.3f);
}

// Cold-rolled aluminium: vertical shading, horizontal brushing, a soft diagonal sheen.
inline void drawBrushedMetal (juce::Graphics& g, juce::Rectangle<float> area, float corner, juce::Colour base)
{
    juce::Path shape;
    shape.addRoundedRectangle (area, corner);

    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (shape);

    g.setGradientFill (juce::ColourGradient (base.brighter (0.30f), area.getX(), area.getY(),
                                             base.darker (0.30f), area.getX(), area.getBottom(), false));
    g.fillPath (shape);

    const int top = (int) std::floor (area.getY());
    const int bottom = (int) std::ceil (area.getBottom());
    for (int row = top; row < bottom; ++row)
    {
        const float n = hash01 (row, 7);
        g.setColour ((n > 0.5f ? juce::Colours::white : juce::Colours::black)
                         .withAlpha (0.012f + 0.07f * std::abs (n - 0.5f)));
        g.fillRect (area.getX(), (float) row, area.getWidth(), 1.0f);
    }

    juce::ColourGradient sheen (juce::Colours::transparentWhite, area.getX(), area.getY(),
                                juce::Colours::transparentWhite, area.getRight(), area.getBottom(), false);
    sheen.addColour (0.42, juce::Colours::white.withAlpha (0.16f));
    sheen.addColour (0.58, juce::Colours::white.withAlpha (0.04f));
    g.setGradientFill (sheen);
    g.fillPath (shape);
}

// Smoked, tinted polystyrene with a specular streak across the upper part.
inline void drawTranslucentPlastic (juce::Graphics& g, juce::Rectangle<float> area, float corner,
                                    juce::Colour tint, float opacity)
{
    juce::Path shape;
    shape.addRoundedRectangle (area, corner);

    g.setGradientFill (juce::ColourGradient (tint.brighter (0.45f).withAlpha (opacity), area.getX(), area.getY(),
                                             tint.darker (0.65f).withAlpha (opacity), area.getX(), area.getBottom(), false));
    g.fillPath (shape);

    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (shape);

        juce::Path streak;
        streak.startNewSubPath (area.getX(), area.getY());
        streak.lineTo (area.getRight(), area.getY());
        streak.lineTo (area.getRight(), area.getY() + area.getHeight() * 0.16f);
        streak.quadraticTo (area.getCentreX(), area.getY() + area.getHeight() * 0.40f,
                            area.getX(), area.getY() + area.getHeight() * 0.28f);
        streak.closeSubPath();

        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.36f), area.getX(), area.getY(),
                                                 juce::Colours::white.withAlpha (0.02f), area.getX(),
                                                 area.getY() + area.getHeight() * 0.40f, false));
        g.fillPath (streak);
    }

    g.setColour (juce::Colours::white.withAlpha (0.32f));
    g.drawRoundedRectangle (area.reduced (0.8f), corner, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.60f));
    g.drawRoundedRectangle (area, corner, 1.2f);
}

inline void drawScrew (juce::Graphics& g, juce::Point<float> centre, float radius, float angle)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f4f6), centre.x - radius * 0.4f, centre.y - radius * 0.5f,
                                             juce::Colour (0xff626872), centre.x + radius, centre.y + radius, true));
    g.fillEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);

    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f, 0.8f);

    juce::Path cross;
    cross.addRectangle (-radius * 0.68f, -radius * 0.12f, radius * 1.36f, radius * 0.24f);
    cross.addRectangle (-radius * 0.12f, -radius * 0.68f, radius * 0.24f, radius * 1.36f);
    g.setColour (juce::Colours::black.withAlpha (0.62f));
    g.fillPath (cross, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
}
} // namespace materials
