#pragma once

#include "ModDelay.h"

// p0 RATE 0.05..2 Hz, p1 DEPTH, p2 FEEDBACK (max 0.9), p3 MIX. Centre delay 3 ms, +-2.5 ms excursion.
class FlangerEngine : public ModDelayEffect
{
public:
    static constexpr int kFeedbackIndex = 2;
    static constexpr int kMixIndex = 3;

    FlangerEngine() : ModDelayEffect ({ 3.0f, 2.5f, 0.05f, 2.0f, 0.9f, kFeedbackIndex, kMixIndex, 0.25 }) {}
};
