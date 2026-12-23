#pragma once

#include "ModDelay.h"

// p0 RATE 0.1..5 Hz, p1 DEPTH, p2 MIX. Centre delay 15 ms, +-6 ms excursion.
class ChorusEngine : public ModDelayEffect
{
public:
    static constexpr int kFeedbackIndex = -1;
    static constexpr int kMixIndex = 2;

    ChorusEngine() : ModDelayEffect ({ 15.0f, 6.0f, 0.1f, 5.0f, 0.0f, kFeedbackIndex, kMixIndex, 0.25 }) {}
};
