#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <map>

// Every Detec effect is a Module. A plugin (Detec Drive, Detec Rack) owns modules and
// gives each one a parameter prefix, so the same DSP runs standalone or in a rack slot.
namespace detec
{
struct ParamSpec
{
    enum Kind { Float, Choice, Bool };
    juce::String key, name;
    Kind kind = Float;
    float lo = 0, hi = 1, def = 0, centre = -1;   // centre > 0 => skewed range
    juce::StringArray choices;
    juce::String unit;
    juce::String tip;                              // shown in the display on hover
};

struct Preset
{
    juce::String name;
    std::vector<std::pair<juce::String, float>> values;   // unlisted params go back to their default
};

struct TimeInfo
{
    double bpm = 120.0, ppq = 0.0;
    bool playing = false;
};

class Module
{
public:
    virtual ~Module() = default;
    virtual juce::String typeName() const = 0;
    virtual std::vector<ParamSpec> specs() const = 0;

    virtual std::vector<Preset> presets() const { return {}; }
    void applyPreset (juce::AudioProcessorValueTreeState&, const juce::String& prefix, int index) const;

    void addParams (juce::AudioProcessorValueTreeState::ParameterLayout& l, const juce::String& prefix) const;
    void bind (juce::AudioProcessorValueTreeState& s, const juce::String& prefix);
    juce::String pid (const juce::String& key) const { return prefix + key; }

    virtual void prepare (const juce::dsp::ProcessSpec&) = 0;
    virtual void reset() {}
    virtual void process (juce::AudioBuffer<float>&, const TimeInfo&) = 0;
    virtual int latency() const { return 0; }
    virtual int uiHeight() const { return 252; }   // height of the module's front panel in the rack

    // simple meter the UI can read (output peak, 0..1+)
    std::atomic<float> meter { 0.f };

protected:
    float p (const juce::String& key) const;
    void updateMeter (const juce::AudioBuffer<float>& b);
    juce::String prefix;
    std::map<juce::String, std::atomic<float>*> raw;
};

using ModuleFactory = std::function<std::unique_ptr<Module>()>;
struct ModuleType { juce::String id, name; ModuleFactory make; };
const std::vector<ModuleType>& moduleTypes();   // registry, see Modules.cpp
} // namespace detec
