#pragma once
#include "Module.h"
#include "AirwindowsFx.h"

// Airwindows effects as Detec modules. Their own parameters are exposed 1:1 (0..1 like in the
// originals), each with a plain-language explanation, so every one is a mod target.
namespace detec
{
struct AwParam { const char* key; const char* name; float def; const char* tip; const char* choices = nullptr; };   // choices: "A|B|C" 

template <class Engine>
class AwModule : public Module
{
public:
    AwModule (const char* type, const char* desc, std::vector<AwParam> ps, std::vector<Preset> pr, juce::String hero = {})
        : name (type), about (desc), params (std::move (ps)), presetList (std::move (pr)) { (void) hero; }

    bool withTrim = true;
    juce::String typeName() const override { return name; }
    juce::String description() const override { return about; }
    std::vector<Preset> presets() const override { return presetList; }
    std::vector<ParamSpec> specs() const override
    {
        std::vector<ParamSpec> v;
        for (auto& p : params)
        {
            ParamSpec s; s.key = p.key; s.name = p.name; s.lo = 0.f; s.hi = 1.f; s.def = p.def; s.tip = p.tip;
            if (p.choices != nullptr)
            {
                s.kind = ParamSpec::Choice;
                s.choices = juce::StringArray::fromTokens (p.choices, "|", "");
                s.lo = 0.f; s.hi = (float) s.choices.size() - 1.f;
            }
            v.push_back (s);
        }
        if (! withTrim) return v;   // consoles: no level control after the console stage, on purpose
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
        const float g = withTrim ? juce::Decibels::decibelsToGain (p ("trim")) : 1.f;
        b.applyGainRamp (0, n, lastTrim < 0.f ? g : lastTrim, g);
        lastTrim = g;
        updateMeter (b);
    }

private:
    void apply();   // copies our parameters into the engine's A, B, C ...
    // value as the original expects it (0..1). A choice index i of n becomes (i + 0.5) / n,
    // which lands on step i in the original's (int)(A * (n - 0.001)) lookup
    double v (const char* key) const
    {
        for (auto& prm : params)
            if (juce::String (prm.key) == key && prm.choices != nullptr)
            {
                const int n = juce::StringArray::fromTokens (prm.choices, "|", "").size();
                return (juce::jlimit (0, n - 1, (int) std::round (p (key))) + 0.5) / n;
            }
        return p (key);
    }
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
// consoles
std::unique_ptr<Module> makeConsoleChannel();
std::unique_ptr<Module> makeConsoleBuss();
std::unique_ptr<Module> makeChannel9();
std::unique_ptr<Module> makeBussColors();
// distortion
std::unique_ptr<Module> makeTube2();
std::unique_ptr<Module> makeMackity();
std::unique_ptr<Module> makeDistortion();
std::unique_ptr<Module> makeCabs();
// fx
std::unique_ptr<Module> makeChorusEnsemble();
std::unique_ptr<Module> makeVibrato();
std::unique_ptr<Module> makeMelt();
std::unique_ptr<Module> makeMatrixVerb();
std::unique_ptr<Module> makeTapeDelay2();
std::unique_ptr<Module> makeAir();
std::unique_ptr<Module> makeRighteous();
std::unique_ptr<Module> makeDesk();
std::unique_ptr<Module> makeCoils();
std::unique_ptr<Module> makeInterstage();
std::unique_ptr<Module> makeHuge();
std::unique_ptr<Module> makeGringer();
std::unique_ptr<Module> makeChamber();
std::unique_ptr<Module> makeVerbity();
std::unique_ptr<Module> makeDeEss();
std::unique_ptr<Module> makeFlutter();
std::unique_ptr<Module> makeStereoChorus();
std::unique_ptr<Module> makePurestEcho();
} // namespace detec
