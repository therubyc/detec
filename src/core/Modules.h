#pragma once
#include "Module.h"

namespace detec
{
// ---------------------------------------------------------------- DRIVE
class DriveModule : public Module
{
public:
    juce::String typeName() const override { return "Drive"; }
    std::vector<ParamSpec> specs() const override;
    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() override;
    void process (juce::AudioBuffer<float>&, const TimeInfo&) override;
    int latency() const override { return (int) std::round (oversampling.getLatencyInSamples()); }

private:
    juce::dsp::Oversampling<float> oversampling { 2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true };
    juce::dsp::StateVariableTPTFilter<float> lowCut, highCut;
    juce::dsp::FirstOrderTPTFilter<float> tone;
    juce::dsp::DryWetMixer<float> mixer { 256 };
    juce::SmoothedValue<float> inGain, drive, outGain, bias;
    double sr = 44100.0;
};

// ---------------------------------------------------------------- GATE
class GateModule : public Module
{
public:
    static constexpr int numSteps = 16;
    static const float patterns[4][numSteps];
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

// ---------------------------------------------------------------- ECHO
class EchoModule : public Module
{
public:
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
