#pragma once
#include "Module.h"

// Mixing tools (v0.14): a channel EQ and a compressor with four classic characters.
// Built to be the backbone of the "DDs Claude Mix" channel-strip presets.
namespace detec
{
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    std::array<double, 2> z1 {}, z2 {};
    float run (int c, float x)
    {
        const double y = b0 * x + z1[(size_t) c];
        z1[(size_t) c] = b1 * x - a1 * y + z2[(size_t) c];
        z2[(size_t) c] = b2 * x - a2 * y;
        return (float) y;
    }
    void clear() { z1 = {}; z2 = {}; }
    enum Type { Bell, LowShelf, HighShelf, HighPass, LowPass };
    void set (Type t, double sr, double f, double q, double gainDb);   // RBJ cookbook
};

class EqModule : public Module
{
public:
    juce::String typeName() const override { return "EQ"; }
    juce::String description() const override { return "EQ - A CHANNEL EQ: LOW CUT, LOW SHELF, TWO BELLS, HIGH SHELF, HIGH CUT. CHARACTER GIVES IT A DESK SOUND"; }
    std::vector<ParamSpec> specs() const override;
    std::vector<Preset> presets() const override;
    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() override { for (auto& b : bands) b.clear(); }
    void process (juce::AudioBuffer<float>&, const TimeInfo&) override;
    double responseDb (double hz) const;   // for the curve display (UI thread)

private:
    void configure (std::array<Biquad, 7>&, double rate, bool& useHp, bool& useLp) const;
    double sr = 44100.0;
    std::array<Biquad, 7> bands;   // hp1 hp2 ls lm hm hs lp
    juce::SmoothedValue<float> out;
};

class CompModule : public Module
{
public:
    juce::String typeName() const override { return "Comp"; }
    juce::String description() const override { return "COMP - A COMPRESSOR WITH FOUR CHARACTERS: VCA CLEAN AND PUNCHY, FET FAST AND EXCITED, OPTO SMOOTH, VARI-MU SOFT AND WARM"; }
    std::vector<ParamSpec> specs() const override;
    std::vector<Preset> presets() const override;
    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() override { grDb = 0.f; rms = 0.f; scHp = {}; scX = {}; optoMem = 0.f; }
    void process (juce::AudioBuffer<float>&, const TimeInfo&) override;
    std::atomic<float> reduction { 0.f };   // dB, positive = reduction

private:
    double sr = 44100.0;
    float grDb = 0.f, rms = 0.f, optoMem = 0.f;
    std::array<float, 2> scHp {}, scX {};
    juce::SmoothedValue<float> mix;
};

std::unique_ptr<Module> makeEq();
std::unique_ptr<Module> makeComp();
} // namespace detec
