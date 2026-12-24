#pragma once
#include "Module.h"
#include "AirwindowsFx.h"

// Airwindows effects as Detec modules. Their own parameters are exposed 1:1 (0..1 like in the
// originals), each with a plain-language explanation, so every one is a mod target.
namespace detec
{
struct AwParam { const char* key; const char* name; float def; const char* tip; };

template <class Engine>
class AwModule : public Module
{
public:
    AwModule (const char* type, const char* desc, std::vector<AwParam> ps, std::vector<Preset> pr, juce::String hero = {})
        : name (type), about (desc), params (std::move (ps)), presetList (std::move (pr)) { (void) hero; }

    juce::String typeName() const override { return name; }
    juce::String description() const override { return about; }
    std::vector<Preset> presets() const override { return presetList; }
    std::vector<ParamSpec> specs() const override
    {
        std::vector<ParamSpec> v;
        for (auto& p : params)
        {
            ParamSpec s; s.key = p.key; s.name = p.name; s.lo = 0.f; s.hi = 1.f; s.def = p.def; s.tip = p.tip;
            v.push_back (s);
        }
        ParamSpec t; t.key = "trim"; t.name = "Trim"; t.lo = -12.f; t.hi = 12.f; t.def = 0.f; t.unit = "dB";
        t.tip = "TRIM - DETEC ADDITION: VOLUME AFTER THE EFFECT, SO YOU CAN COMPARE AT EQUAL LOUDNESS";
        v.push_back (t);
        return v;
    }
    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        scratch.setSize (2, (int) spec.maximumBlockSize);
        if (! engine) engine = std::make_unique<Engine>();   // some engines hold big buffers: keep them off the stack
        reset();
    }
    void reset() override { if (engine) engine->reset(); }
    void process (juce::AudioBuffer<float>& b, const TimeInfo&) override
    {
        if (! engine) return;
        apply();
        const int n = b.getNumSamples();
        float* L = b.getWritePointer (0);
        float* R = b.getNumChannels() > 1 ? b.getWritePointer (1) : scratch.getWritePointer (1);
        if (b.getNumChannels() < 2) juce::FloatVectorOperations::copy (R, L, n);
        engine->process (L, R, n, sr);
        const float g = juce::Decibels::decibelsToGain (p ("trim"));
        b.applyGainRamp (0, n, lastTrim < 0.f ? g : lastTrim, g);
        lastTrim = g;
        updateMeter (b);
    }

private:
    void apply();   // copies our parameters into the engine's A, B, C ...
    juce::String name, about;
    std::vector<AwParam> params;
    std::vector<Preset> presetList;
    std::unique_ptr<Engine> engine;
    juce::AudioBuffer<float> scratch;
    double sr = 44100.0;
    float lastTrim = -1.f;
};

std::unique_ptr<Module> makeCapacitor();
std::unique_ptr<Module> makePressure();
std::unique_ptr<Module> makePoint();
std::unique_ptr<Module> makeGalactic();
std::unique_ptr<Module> makeToTape();
} // namespace detec
