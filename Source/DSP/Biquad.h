#pragma once

#include <cmath>
#include <algorithm>

// Plain-float RBJ biquads. No heap use, so coefficients can be recomputed on the audio thread.
struct BiquadCoeffs
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
};

struct BiquadState
{
    float z1 = 0.0f, z2 = 0.0f;

    float process (const BiquadCoeffs& c, float x)
    {
        const float y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return y;
    }

    void reset() { z1 = z2 = 0.0f; }
};

namespace rbj
{
constexpr double kPi = 3.14159265358979323846;

inline double clampFreq (double sr, double f) { return std::min (std::max (f, 10.0), sr * 0.45); }

inline BiquadCoeffs make (double b0, double b1, double b2, double a0, double a1, double a2)
{
    BiquadCoeffs c;
    c.b0 = (float) (b0 / a0);
    c.b1 = (float) (b1 / a0);
    c.b2 = (float) (b2 / a0);
    c.a1 = (float) (a1 / a0);
    c.a2 = (float) (a2 / a0);
    return c;
}

// Band-pass with 0 dB gain at the centre frequency.
inline BiquadCoeffs bandpass (double sr, double f, double q)
{
    const double w0 = 2.0 * kPi * clampFreq (sr, f) / sr;
    const double alpha = std::sin (w0) / (2.0 * q);
    return make (alpha, 0.0, -alpha, 1.0 + alpha, -2.0 * std::cos (w0), 1.0 - alpha);
}

inline BiquadCoeffs peaking (double sr, double f, double q, double gainDb)
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * clampFreq (sr, f) / sr;
    const double alpha = std::sin (w0) / (2.0 * q);
    const double c = std::cos (w0);
    return make (1.0 + alpha * A, -2.0 * c, 1.0 - alpha * A, 1.0 + alpha / A, -2.0 * c, 1.0 - alpha / A);
}

inline BiquadCoeffs lowShelf (double sr, double f, double gainDb)
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * clampFreq (sr, f) / sr;
    const double c = std::cos (w0);
    const double beta = 2.0 * std::sqrt (A) * (std::sin (w0) * 0.5 * std::sqrt (2.0)); // shelf slope S = 1
    return make (A * ((A + 1) - (A - 1) * c + beta),
                 2.0 * A * ((A - 1) - (A + 1) * c),
                 A * ((A + 1) - (A - 1) * c - beta),
                 (A + 1) + (A - 1) * c + beta,
                 -2.0 * ((A - 1) + (A + 1) * c),
                 (A + 1) + (A - 1) * c - beta);
}

inline BiquadCoeffs highShelf (double sr, double f, double gainDb)
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * clampFreq (sr, f) / sr;
    const double c = std::cos (w0);
    const double beta = 2.0 * std::sqrt (A) * (std::sin (w0) * 0.5 * std::sqrt (2.0));
    return make (A * ((A + 1) + (A - 1) * c + beta),
                 -2.0 * A * ((A - 1) + (A + 1) * c),
                 A * ((A + 1) + (A - 1) * c - beta),
                 (A + 1) - (A - 1) * c + beta,
                 2.0 * ((A - 1) - (A + 1) * c),
                 (A + 1) - (A - 1) * c - beta);
}
} // namespace rbj
