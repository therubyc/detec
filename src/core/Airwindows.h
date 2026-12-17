#pragma once
// Ports of five Airwindows algorithms (Density, Spiral, PurestDrive, Mojo, DeRez).
// Original code: Copyright (c) 2016 airwindows (Chris Johnson), MIT license.
// See licenses/AIRWINDOWS-LICENSE.txt. Changes for Detec: per-channel state, no dither,
// DeRez's quantiser loop replaced by the equivalent closed-form step (same result, bounded cost).
#include <cmath>

namespace detec::aw
{
constexpr double halfPi = 1.57079633;

struct Density
{
    double iirA[2] {}, iirB[2] {};
    bool flip[2] {};
    // A: 0..1 (aw default 0.2 = neutral), B: highpass 0..1, scale = sampleRate / 44100
    double process (double x, int c, double A, double B, double scale)
    {
        double density = A * 5.0 - 1.0;
        const double iirAmount = std::pow (B, 3) / scale;
        double out = std::fabs (density);
        density = density * std::fabs (density);
        if (flip[c]) { iirA[c] = iirA[c] * (1.0 - iirAmount) + x * iirAmount; x -= iirA[c]; }
        else         { iirB[c] = iirB[c] * (1.0 - iirAmount) + x * iirAmount; x -= iirB[c]; }
        flip[c] = ! flip[c];
        for (double count = density; count > 1.0; count -= 1.0)
        {
            double br = std::fmin (std::fabs (x) * halfPi, halfPi);
            br = std::sin (br);
            x = x > 0.0 ? br : -br;
        }
        while (out > 1.0) out -= 1.0;
        double br = std::fmin (std::fabs (x) * halfPi, halfPi);
        br = density > 0 ? std::sin (br) : 1 - std::cos (br);
        return x > 0 ? x * (1 - out) + br * out : x * (1 - out) - br * out;
    }
};

inline double spiral (double x)
{
    const double a = std::fabs (x);
    return std::sin (x * a) / (a == 0.0 ? 1.0 : a);
}

struct Purest
{
    double prev[2] {};
    double process (double x, int c, double intensity)
    {
        const double dry = x;
        x = std::sin (x);
        const double apply = (std::fabs (prev[c] + x) / 2.0) * intensity;
        x = dry * (1.0 - apply) + x * apply;
        prev[c] = std::sin (dry);
        return x;
    }
};

inline double mojo (double x)
{
    const double m = std::pow (std::fabs (x), 0.25);
    return m > 0.0 ? (std::sin (x * m * 3.14159265358979 * 0.5) / m) * 0.987654321 : x;
}

struct DeRez
{
    double incA = 0.0, incB = 0.0, position = 0.0, held[2] {}, last[2] {};
    // A: rate 0..1 (1 = clean), B: resolution 0..1 (1 = clean). Call once per sample frame.
    void processFrame (double* x, int chans, double A, double B, double scale)
    {
        double targetA = std::fmin (std::pow (A, 3) + 0.0005, 1.0);
        const double soften = (1.0 + targetA) / 2.0;
        const double targetB = std::pow (1.0 - B, 3) / 3.0;
        targetA /= scale;
        incA = (incA * 999.0 + targetA) / 1000.0;
        incB = (incB * 999.0 + targetB) / 1000.0;
        position += incA;
        const bool step = position > 1.0;
        if (step) position -= 1.0;
        for (int c = 0; c < chans; ++c)
        {
            const double dry = x[c];
            double o = held[c];
            if (step)
            {
                held[c] = last[c] * position + dry * (1.0 - position);
                o = o * (1.0 - soften) + held[c] * soften;
            }
            if (incB > 0.0005)
            {   // quantise away from zero onto a grid of incB, as the original loop does
                if (o > 0) o = std::ceil (o / incB) * incB;
                else if (o < 0) o = std::floor (o / incB) * incB;
                o *= (1.0 - incB);
            }
            last[c] = dry;
            x[c] = o;
        }
    }
};
} // namespace detec::aw
