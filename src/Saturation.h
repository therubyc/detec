#pragma once
#include <cmath>

// Detec's own waveshapers. Each takes a sample and a drive amount (already in gain),
// and returns a sample that stays roughly within -1..1.
namespace detec
{
enum class Character { Smooth, Tube, Tape, Fold, Hard };

inline float shapeSmooth (float x)   // sine-style soft clip, very gentle knee
{
    x = std::fmax (-1.5707963f, std::fmin (1.5707963f, x));
    return std::sin (x);
}

inline float shapeTube (float x, float bias)   // asymmetric, adds even harmonics
{
    const float y = std::tanh (x + bias) - std::tanh (bias);
    return y;
}

inline float shapeTape (float x)   // soft knee that compresses before it clips
{
    const float y = x / (1.0f + std::fabs (x) * 0.6f);
    return std::tanh (y * 1.25f);
}

inline float shapeFold (float x)   // wavefolder, goes metallic when pushed
{
    return std::sin (x * 1.3f);
}

inline float shapeHard (float x)   // cubic hard clip
{
    if (x > 1.0f)  return 2.0f / 3.0f;
    if (x < -1.0f) return -2.0f / 3.0f;
    return x - x * x * x / 3.0f;
}

inline float saturate (Character c, float x, float bias)
{
    switch (c)
    {
        case Character::Smooth: return shapeSmooth (x);
        case Character::Tube:   return shapeTube (x, bias);
        case Character::Tape:   return shapeTape (x);
        case Character::Fold:   return shapeFold (x);
        case Character::Hard:   return shapeHard (x) * 1.5f;
    }
    return x;
}
} // namespace detec
