#pragma once
#include "Module.h"
#include "Airwindows.h"
#include "AnalogFilter.h"

namespace detec
{
// ---------------------------------------------------------------- DRIVE
class DriveModule : public Module
{
public:
    juce::String description() const override { return "DRIVE - SATURATION: PUSH THE SIGNAL INTO A CIRCUIT UNTIL IT GROWLS"; }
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
    juce::String description() const override { return "GATE - RHYTHMIC VOLUME, TREMOLO OR PAN STEPS, LOCKED TO THE BEAT"; }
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
    juce::String description() const override { return "PAN - MOVES THE SOUND LEFT AND RIGHT, IN TIME OR ON EVERY HIT"; }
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

// ---------------------------------------------------------------- FILTER (shared engine)
// Ladder filter(s) with saturation in the loop, modulated by LFO, envelope follower or random steps.
struct FilterMod
{
    double sr = 44100.0, freePpq = 0.0;
    float env = 0.f, held = 0.f;
    long long lastStep = -1;
    juce::Random rng;
    // returns -1..1 (LFO / steps) or 0..1 (envelope)
    float next (int source, int shape, double cycleBeats, double ppq, float inputLevel, float sensGain, int n);
};

class FilterModule : public Module
{
public:
    juce::String description() const override { return "FILTER - ANALOG-STYLE FILTER THAT MOVES BY ITSELF (LFO, PLAYING OR STEPS)"; }
    std::vector<Preset> presets() const override;
    juce::String typeName() const override { return "Filter"; }
    int uiHeight() const override { return 300; }
    std::vector<ParamSpec> specs() const override;
    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() override { filter.reset(); mod = {}; mod.sr = sr; logCut = 10.f; }
    void process (juce::AudioBuffer<float>&, const TimeInfo&) override;
    std::atomic<float> cutA { 1000.f }, cutB { 0.f };   // live cutoff for the display (B = 0: single filter)
    std::atomic<int> modeA { 0 }, modeB { 0 };
    std::atomic<float> resoShown { 0.f };

private:
    AnalogFilter filter;
    juce::AudioBuffer<float> dry;
    FilterMod mod;
    juce::SmoothedValue<float> mix, out;
    float logCut = 10.f;
    double sr = 44100.0;
};

class DualFilterModule : public Module
{
public:
    juce::String description() const override { return "DUAL FILTER - TWO FILTERS IN A ROW OR SIDE BY SIDE, MOVING TOGETHER OR OPPOSITE"; }
    std::vector<Preset> presets() const override;
    juce::String typeName() const override { return "Dual Filter"; }
    int uiHeight() const override { return 300; }
    std::vector<ParamSpec> specs() const override;
    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() override { a.reset(); b.reset(); mod = {}; mod.sr = sr; logA = logB = 10.f; }
    void process (juce::AudioBuffer<float>&, const TimeInfo&) override;
    std::atomic<float> cutA { 1000.f }, cutB { 2000.f };
    std::atomic<int> modeA { 0 }, modeB { 0 };
    std::atomic<float> resoShown { 0.f };

private:
    AnalogFilter a, b;
    juce::AudioBuffer<float> dry;
    FilterMod mod;
    juce::SmoothedValue<float> mix, out;
    float logA = 10.f, logB = 10.f;
    double sr = 44100.0;
};

// ---------------------------------------------------------------- ECHO
class EchoModule : public Module
{
public:
    juce::String description() const override { return "ECHO - REPEATS FROM TAPE, CHIP OR DIGITAL MACHINES, IN TIME OR FREE"; }
    static constexpr int maxTaps = 8;
    struct Style { const char* name; const char* desc; float lp, hp, wow, flutter, noise; int sat; float bits, srDiv, smear; };
    static const Style styles[];
    static const int numStyles;
    struct Pattern { const char* name; int n; float pos[maxTaps], lvl[maxTaps]; };
    static const Pattern patterns[];

    explicit EchoModule (bool classicEcho = false) : classic (classicEcho) {}
    std::vector<Preset> presets() const override;
    juce::String typeName() const override { return "Echo"; }
    int uiHeight() const override { return classic ? 290 : 340; }
    std::vector<ParamSpec> specs() const override;
    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() override;
    void process (juce::AudioBuffer<float>&, const TimeInfo&) override;

    // for the display
    std::atomic<float> shownMsL { 375.f }, shownMsR { 375.f }, shownFb { .4f };
    std::atomic<int> shownMode { 0 }, shownPattern { 0 }, shownDiv { -1 }, shownStyle { 0 };
    static juce::String divName (int i);

private:
    float timeBeatsOrMs (float t, bool sync, double bpm, int& divIndex) const;
    float q (const juce::String& key, float fallback) const { auto it = raw.find (key); return it == raw.end() ? fallback : it->second->load(); }
    bool classic;
    float loopProcess (float x, int c, const Style& st, float satGain);
    float allpass (float x, int c, int k, float g);

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> line { 1 << 18 };
    juce::dsp::StateVariableTPTFilter<float> loopLp, loopHp;
    juce::SmoothedValue<float> timeL, timeR, mix, fb;
    std::vector<float> ap[2][2];
    int apPos[2][2] {};
    double sr = 44100.0, wowPhase = 0.0, flutterPhase = 0.0;
    float duckEnv = 0.f, drift = 0.f, driftTarget = 0.f, held[2] {}, holdCount = 0.f;
    juce::Random rng;
};
} // namespace detec
