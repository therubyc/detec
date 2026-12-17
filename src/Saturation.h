#pragma once
#include <cmath>

// Detec's own waveshapers (Tube, Tape, Fold). Airwindows ones live in core/Airwindows.h.
namespace detec
{
inline float shapeTube (float x, float bias)   // asymmetric, adds even harmonics
{
    return std::tanh (x + bias) - std::tanh (bias);
}

inline float shapeTape (float x, float knee)   // soft knee that compresses before it clips
{
    const float y = x / (1.0f + std::fabs (x) * (0.2f + knee));
    return std::tanh (y * 1.25f);
}

inline float shapeFold (float x, float sym)    // wavefolder, goes metallic when pushed
{
    return std::sin (x * 1.3f + sym * 0.8f) - std::sin (sym * 0.8f);
}
} // namespace detec
