#pragma once
#include <cmath>
#include <juce_core/juce_core.h>

// Detec analog filter core: four circuit-style models in one engine.
//  Ladder - transistor ladder, 4 saturating one-pole stages (Huovilainen-style), modes mixed from the stage taps
//  Diode  - diode-ladder flavour: asymmetric stages, highpassed feedback (thin, squelchy bass at high reso)
//  OTA    - state-variable filter with saturating integrators (smooth, round, sings cleanly)
//  MS     - state-variable filter with a hard diode clipper in the resonance path (screams when pushed)
// Analog details: per-channel component tolerance, slow cutoff drift, a tiny noise floor (so it can
// self-oscillate from silence), and 2x internal rate for tuning accuracy. Reso > 1 self-oscillates.
namespace detec
{
class AnalogFilter
{
public:
    enum Model { Ladder, Diode, OTA, MS };

    void prepare (double sampleRate)
    {
        sr2 = sampleRate * 2.0;
        juce::Random r (1234);
        for (int c = 0; c < 2; ++c) tolerance[c] = 1.f + (r.nextFloat() - 0.5f) * 0.024f;   // +-1.2 %
        reset();
    }

    void reset()
    {
        for (auto& ch : st) ch = {};
        drift = driftTarget = 0.f;
        driftCount = 0;
    }

    void set (int model_, int mode_, float reso_, float drive_)
    {
        model = model_; mode = mode_; reso = reso_; drive = 1.f + drive_ * 6.f;
    }

    // call once per sample per channel; cutoff in Hz
    float process (float x, int c, float cutoffHz)
    {
        auto& s = st[c];
        if (c == 0 && ++driftCount >= 512)
        {
            driftCount = 0;
            if (rng.nextFloat() < 0.02f) driftTarget = (rng.nextFloat() - 0.5f) * 0.01f;   // +-0.5 %
            drift += (driftTarget - drift) * 0.05f;
        }
        const float fc = juce::jlimit (10.f, (float) sr2 * 0.24f, cutoffHz * tolerance[c] * (1.f + drift));
        const float noise = (rng.nextFloat() - 0.5f) * 2e-4f;
        const float xm = 0.5f * (s.prevIn + x);   // run twice per sample (2x rate, no latency)
        s.prevIn = x;
        tick (xm * drive + noise, s, fc);
        const float y = tick (x * drive + noise, s, fc);
        return y / std::sqrt (drive);   // keep level roughly stable as drive rises
    }

private:
    struct State
    {
        float y[4] {}, w[4] {};   // ladder stages and their saturated values
        float hp = 0.f;           // diode feedback highpass
        float s1 = 0.f, s2 = 0.f, s3 = 0.f, s4 = 0.f;   // SVF integrators (two SVFs for 24 dB)
        float prevIn = 0.f;
    };

    static float sat (float x) { return std::tanh (x); }
    static float asym (float x) { return std::tanh (x + 0.12f * x * x) - 0.0f; }
    static float clip (float x) { return x / std::sqrt (1.f + x * x); }

    float tick (float x, State& s, float fc)
    {
        if (model == Ladder || model == Diode) return ladder (x, s, fc);
        return svf (x, s, fc);
    }

    float ladder (float x, State& s, float fc)
    {
        const bool diode = model == Diode;
        const float g = 1.f - std::exp (-juce::MathConstants<float>::twoPi * fc / (float) sr2);
        const float k = (diode ? 5.6f : 4.4f) * reso;
        float fb = s.y[3];
        if (diode) { s.hp += 0.006f * (fb - s.hp); fb -= s.hp; }   // feedback highpass: thin low end, squelch
        const float comp = diode ? 0.f : 0.35f * reso;             // partial bass-loss compensation
        const float u = x - k * (fb - comp * x);
        const float t0 = diode ? asym (u) : sat (u);
        s.y[0] += g * (t0 - s.w[0]);           s.w[0] = diode ? asym (s.y[0]) : sat (s.y[0]);
        s.y[1] += g * (s.w[0] - s.w[1]);       s.w[1] = sat (s.y[1]);
        s.y[2] += g * (s.w[1] - s.w[2]);       s.w[2] = sat (s.y[2]);
        s.y[3] += g * (s.w[2] - sat (s.y[3])); s.w[3] = sat (s.y[3]);
        const float* y = s.y;
        switch (mode)
        {
            case 0: return y[1];                                         // LP12
            case 1: return y[3];                                         // LP24
            case 2: return 2.f * (y[0] - y[1]);                          // BP12
            case 3: return 4.f * (y[1] - 2.f * y[2] + y[3]);             // BP24
            case 4: return t0 - 2.f * y[0] + y[1];                       // HP12
            default: return t0 - 4.f * y[0] + 6.f * y[1] - 4.f * y[2] + y[3];   // HP24
        }
    }

    float svfStage (float x, float& a, float& b, float g, float R, bool hard, float& lp, float& bp)
    {
        const float hp = (x - (2.f * R + g) * a - b) / (1.f + 2.f * R * g + g * g);
        float v1 = g * hp;
        bp = v1 + a;
        bp = hard ? clip (bp * 0.7f) / 0.7f : sat (bp * 0.6f) / 0.6f;   // nonlinearity in the resonance path
        a = bp + v1;
        const float v2 = g * bp;
        lp = v2 + b;
        b = lp + v2;
        return hp;
    }

    float svf (float x, State& s, float fc)
    {
        const bool hard = model == MS;
        const float g = std::tan (juce::MathConstants<float>::pi * fc / (float) sr2);
        const float R = 1.f - 1.05f * reso;   // goes negative above ~0.95: self-oscillation, held by the saturation
        float lp, bp;
        const float hp = svfStage (hard ? clip (x * 1.2f) : sat (x * 0.8f) / 0.8f, s.s1, s.s2, g, juce::jmax (-0.15f, R), hard, lp, bp);
        if (mode % 2 == 0)
            return mode == 0 ? lp : (mode == 2 ? bp : hp);
        // 24 dB: second, gently resonant stage on the same output
        float lp2, bp2;
        const float in2 = mode == 1 ? lp : (mode == 3 ? bp : hp);
        const float hp2 = svfStage (in2, s.s3, s.s4, g, 0.7f, false, lp2, bp2);
        return mode == 1 ? lp2 : (mode == 3 ? bp2 * 1.4f : hp2);
    }

    double sr2 = 88200.0;
    int model = 0, mode = 1;
    float reso = 0.3f, drive = 1.f;
    float tolerance[2] { 1.f, 1.f }, drift = 0.f, driftTarget = 0.f;
    int driftCount = 0;
    State st[2];
    juce::Random rng;
};
} // namespace detec
