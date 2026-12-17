#pragma once
#include "Module.h"
#include "Airwindows.h"

namespace detec
{
// ---------------------------------------------------------------- DRIVE
class DriveModule : public Module
{
public:
    std::vector<Preset> presets() const override;
    static constexpr int numCharacters = 8;
    struct CharInfo { const char* name; const char* desc; const char* source; const char* a; const char* b; };
    static const CharInfo characters[numCharacters];

    juce::String typeName() const override { return "Drive"; }
    std::vector<ParamSpec> specs() const override;
    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() override;
    void process (juce::AudioBuffer<float>&, const TimeInfo&) override;
    int latency() const override { return (int) std::round (oversampling.getLatencyInSamples()); }

private:
    void saturateBlock (juce::dsp::AudioBlock<float>&, double rate, int character, float a, float b);
    juce::dsp::Oversampling<float> oversampling { 2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true };
    juce::dsp::StateVariableTPTFilter<float> lowCut, highCut;
    juce::dsp::FirstOrderTPTFilter<float> tone;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> dryDelay { 4096 }, rawDelay { 4096 };
    juce::AudioBuffer<float> dry;
    juce::SmoothedValue<float> inGain, drive, outGain, mix, active;
    aw::Density density; aw::Purest purest; aw::DeRez derez;
    float sagEnv[2] {};
    double sr = 44100.0;
};

// ---------------------------------------------------------------- GATE
class GateModule : public Module
{
public:
    static constexpr int numSteps = 16;
    static const float patterns[4][numSteps];
    struct Pattern { const char* name; int rate, mode; float length, attack, release, swing; float steps[numSteps]; };
    static const std::vector<Pattern>& patternList();
    std::vector<Preset> presets() const override;
    static void randomise (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    juce::String typeName() const override { return "Gate"; }
    std::vector<ParamSpec> specs() const override;
    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() override { env = 0.f; freePpq = 0.0; }
    void process (juce::AudioBuffer<float>&, const TimeInfo&) override;
    std::atomic<int> currentStep { 0 };   // for the UI playhead

private:
    double sr = 44100.0, freePpq = 0.0;
    float env = 0.f;
    juce::SmoothedValue<float> mix;
};

// ---------------------------------------------------------------- PAN
class PanModule : public Module
{
public:
    std::vector<Preset> presets() const override;
    juce::String typeName() const override { return "Pan"; }
    std::vector<ParamSpec> specs() const override;
    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() override { freePpq = 0.0; trigPhase = 0.0; env = 0.f; armed = true; pan = 0.f; held = 0.f; lastCycle = -1; }
    void process (juce::AudioBuffer<float>&, const TimeInfo&) override;
    std::atomic<float> position { 0.f };   // -1 left .. +1 right, for the UI

private:
    float shape (int s, double ph, long long cycle);
    double sr = 44100.0, freePpq = 0.0, trigPhase = 0.0;
    float env = 0.f, pan = 0.f, held = 0.f;
    bool armed = true;
    long long lastCycle = -1;
    juce::Random rng;
    juce::SmoothedValue<float> mix;
};

// ---------------------------------------------------------------- ECHO
class EchoModule : public Module
{
public:
    std::vector<Preset> presets() const override;
    juce::String typeName() const override { return "Echo"; }
    std::vector<ParamSpec> specs() const override;
    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() override;
    void process (juce::AudioBuffer<float>&, const TimeInfo&) override;

private:
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> line { 1 << 18 };
    juce::dsp::FirstOrderTPTFilter<float> loopTone, loopLowCut;
    juce::SmoothedValue<float> delaySamples, mix, fb;
    double sr = 44100.0, wowPhase = 0.0, flutterPhase = 0.0;
    float duckEnv = 0.f, drift = 0.f, driftTarget = 0.f;
    juce::Random rng;
    float fbState[2] { 0.f, 0.f };
};
} // namespace detec
