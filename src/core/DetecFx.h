#pragma once
#include "Module.h"

// Detec's own effects, round 2 (v0.13). Each one keeps a big "hero" control first and explains every knob.
//   Prism  - granular pitch echo: reversed / shifted splices that recycle into themselves
//   Phase  - analog-style phaser, 4 to 16 stages, LFO / envelope / steps
//   Shift  - stereo widener from tiny detuned, delayed copies
//   Plate  - plate reverb (Dattorro-style figure-eight tank)
//   Crush  - smashing compressor with grit and darkness
//   Alter  - pitch and formant shifter for voices (pitch-synchronous grains)
namespace detec
{
// circular buffer with fractional read
struct Ring
{
    std::vector<float> d;
    int w = 0, mask = 0;
    void setSize (int minLen) { int n = 1; while (n < minLen) n <<= 1; d.assign ((size_t) n, 0.f); mask = n - 1; w = 0; }
    void clear() { std::fill (d.begin(), d.end(), 0.f); w = 0; }
    void push (float x) { d[(size_t) w] = x; w = (w + 1) & mask; }
    float at (int ago) const { return d[(size_t) ((w - 1 - ago) & mask)]; }   // ago = 0 -> newest
    float read (double ago) const   // fractional, linear
    {
        const int i = (int) ago; const float f = (float) (ago - i);
        return at (i) + (at (i + 1) - at (i)) * f;
    }
};

class PrismModule : public Module
{
public:
    juce::String typeName() const override { return "Prism"; }
    juce::String description() const override { return "PRISM - CUTS THE SOUND INTO SPLICES, PLAYS THEM BACKWARDS OR PITCHED AND FEEDS THEM BACK: CRYSTAL ECHOES"; }
    std::vector<ParamSpec> specs() const override;
    std::vector<Preset> presets() const override;
    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() override;
    void process (juce::AudioBuffer<float>&, const TimeInfo&) override;

private:
    struct Voice { double t = 0, len = 1, anchor = 0; };
    double sr = 44100.0;
    std::array<Ring, 2> buf;
    std::array<std::array<Voice, 2>, 2> voices;   // [channel][voice]
    std::array<float, 2> lp {}, fb {};
    juce::SmoothedValue<float> mix;
};

class PhaserModule : public Module
{
public:
    juce::String typeName() const override { return "Phase"; }
    juce::String description() const override { return "PHASE - THE CLASSIC SWOOSH: A CHAIN OF STAGES SWEPT BY AN LFO, BY YOUR PLAYING OR BY STEPS"; }
    std::vector<ParamSpec> specs() const override;
    std::vector<Preset> presets() const override;
    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() override;
    void process (juce::AudioBuffer<float>&, const TimeInfo&) override;

private:
    double sr = 44100.0, phase = 0.0;
    std::array<std::array<float, 16>, 2> x1 {}, y1 {};
    std::array<float, 2> last {};
    float env = 0.f, stepVal = 0.f, stepTarget = 0.f;
    long long lastStep = -1;
    juce::Random rng;
    juce::SmoothedValue<float> mix;
};

class ShiftModule : public Module
{
public:
    juce::String typeName() const override { return "Shift"; }
    juce::String description() const override { return "SHIFT - MAKES A SOUND WIDE: A SLIGHTLY LOWER COPY LEFT, A SLIGHTLY HIGHER COPY RIGHT"; }
    std::vector<ParamSpec> specs() const override;
    std::vector<Preset> presets() const override;
    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() override;
    void process (juce::AudioBuffer<float>&, const TimeInfo&) override;

private:
    float shifted (int side, float detuneRatio, double baseDelay);
    double sr = 44100.0, lfo = 0.0;
    Ring buf;
    std::array<double, 2> ramp {};
    std::array<float, 2> hp {}, hpx {};
    juce::SmoothedValue<float> mix;
};

class PlateModule : public Module
{
public:
    juce::String typeName() const override { return "Plate"; }
    juce::String description() const override { return "PLATE - A BRIGHT, DENSE PLATE REVERB. DECAY IS THE BIG KNOB, MIX SETS HOW MUCH"; }
    std::vector<ParamSpec> specs() const override;
    std::vector<Preset> presets() const override;
    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() override;
    void process (juce::AudioBuffer<float>&, const TimeInfo&) override;

private:
    struct AP { Ring r; int len = 1; float g = 0.5f; float run (float x, double mod = 0.0); };
    struct DL { Ring r; int len = 1; float run (float x) { const float y = r.at (len - 1); r.push (x); return y; } };
    int sc (double n) const { return juce::jmax (1, (int) std::round (n * sr / 29761.0)); }
    double sr = 44100.0, modPh = 0.0;
    Ring pre;
    std::array<AP, 4> inAP;
    AP apL1, apL2, apR1, apR2;      // tank allpasses (1 = modulated)
    DL dlL1, dlL2, dlR1, dlR2;      // tank delays
    float bwState = 0.f, dampL = 0.f, dampR = 0.f, tankL = 0.f, tankR = 0.f;
    std::array<float, 2> hpState {}, hpIn {};
    juce::SmoothedValue<float> mix;
};

class CrushModule : public Module
{
public:
    juce::String typeName() const override { return "Crush"; }
    juce::String description() const override { return "CRUSH - A COMPRESSOR THAT SMASHES: PULLS ROOM AND DETAIL UP, ADDS GRIT. DARKNESS TAMES THE TOP"; }
    std::vector<ParamSpec> specs() const override;
    std::vector<Preset> presets() const override;
    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() override { env = 0.f; lp = {}; lp2 = {}; }
    void process (juce::AudioBuffer<float>&, const TimeInfo&) override;
    std::atomic<float> reduction { 0.f };   // dB, for the UI

private:
    double sr = 44100.0;
    float env = 0.f;
    std::array<float, 2> lp {}, lp2 {};
    juce::SmoothedValue<float> mix;
};

class AlterModule : public Module
{
public:
    juce::String typeName() const override { return "Alter"; }
    juce::String description() const override { return "ALTER - CHANGES THE PITCH AND THE CHARACTER (FORMANT) OF A VOICE SEPARATELY. BEST ON ONE VOICE OR ONE LINE"; }
    std::vector<ParamSpec> specs() const override;
    std::vector<Preset> presets() const override;
    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() override;
    void process (juce::AudioBuffer<float>&, const TimeInfo&) override;
    int latency() const override { return delay; }
    std::atomic<float> detectedHz { 0.f };   // 0 = no pitch found

private:
    void detect();
    void placeGrain (double tsOut, double ta, double period, double ratioFormant);
    double sr = 44100.0;
    int delay = 2048, maxPeriod = 600, minPeriod = 50;
    Ring in;                       // mono input, full rate
    std::vector<float> dec;        // decimated history for detection
    int decW = 0, decCount = 0, hop = 0;
    float decAcc = 0.f;
    std::vector<float> out;        // overlap-add accumulator, indexed by absolute time & mask
    int outMask = 0;
    long long now = 0;
    double nextMark = 0, lastAnalysis = 0;
    double period = 0.0, smoothPeriod = 0.0;
    std::array<float, 2> dryDelayed {};
    Ring dryL, dryR;
    juce::SmoothedValue<float> mix;
};

std::unique_ptr<Module> makePrism();
std::unique_ptr<Module> makePhaser();
std::unique_ptr<Module> makeShift();
std::unique_ptr<Module> makePlate();
std::unique_ptr<Module> makeCrush();
std::unique_ptr<Module> makeAlter();
} // namespace detec
