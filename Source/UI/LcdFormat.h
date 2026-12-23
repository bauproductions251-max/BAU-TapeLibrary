#pragma once

#include <juce_core/juce_core.h>

namespace lcdformat
{
// Tape counter as MM:SS. Negative values show 00:00 and the display wraps after 99:59,
// like a mechanical counter rolling over.
inline juce::String counter (int totalSeconds)
{
    if (totalSeconds < 0)
        totalSeconds = 0;

    const int t = totalSeconds % 6000;
    return juce::String (t / 60).paddedLeft ('0', 2) + ":" + juce::String (t % 60).paddedLeft ('0', 2);
}

// Upper-cases and shortens text to fit the display; a cut-off name ends in a dot.
inline juce::String fit (const juce::String& text, int maxChars)
{
    if (maxChars <= 0)
        return {};

    const juce::String upper = text.toUpperCase();
    if (upper.length() <= maxChars)
        return upper;

    return upper.substring (0, maxChars - 1) + ".";
}
} // namespace lcdformat
