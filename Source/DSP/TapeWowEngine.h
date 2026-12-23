#pragma once

#include "ModDelay.h"

// p0 RATE 0.2..6 Hz, p1 DEPTH (up to +-8 ms), p2 MIX. Centre delay 10 ms: pitch wobble like a worn tape.
class TapeWowEngine : public ModDelayEffect
{
public:
    static constexpr int kFeedbackIndex = -1;
    static constexpr int kMixIndex = 2;

    TapeWowEngine() : ModDelayEffect ({ 10.0f, 8.0f, 0.2f, 6.0f, 0.0f, kFeedbackIndex, kMixIndex, 0.1 }) {}
};
