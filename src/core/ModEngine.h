#pragma once
#include "Module.h"

// Detec modulation: 4 sources (LFO, Follow, Random, Steps) and 16 mod cables that can reach
// any parameter of any module. Used by Detec Rack and Detec Patch.
namespace detec
{
class ModEngine
{
public:
    static constexpr int numMods = 4, numRoutes = 16;
    struct Target { int slot = -1, type = -1, key = -1; };
    using Resolver = std::function<Target (const juce::String& paramId)>;      // message thread
    using Lookup = std::function<Module* (int slot, int type)>;               // audio thread: module if active

    static void addParams (juce::AudioProcessorValueTreeState::ParameterLayout&);
    static const juce::StringArray& sourceTypes();
    static const juce::StringArray& rates();

    ModEngine (juce::AudioProcessorValueTreeState& s, Resolver r, Lookup l) : state (s), resolve (std::move (r)), lookup (std::move (l)) {}
    void prepare (double sampleRate) { sr = sampleRate; }

    // audio thread: compute the sources, then push offsets into the target modules
    void process (int numSamples, const TimeInfo&, float inputLevel);

    // message thread
    int addRoute (int source, const juce::String& paramId);
    void removeRoute (int r);
    void clearRoutes();
    juce::AudioProcessorValueTreeState* names = nullptr;   // where target parameters live (for readable labels)
    // re-point cables after slots were swapped: rename(id) returns the new id ("" = keep)
    void renameRoutes (const std::function<juce::String (const juce::String&)>& rename);
    juce::String routeLabel (int r) const;
    juce::String routeParam (int r) const { return ids[(size_t) r]; }
    bool routeActive (int r) const { return routes[(size_t) r].src.load() >= 0; }
    int routeSource (int r) const { return routes[(size_t) r].src.load(); }
    // live modulation of a knob in its own travel (0..1 units); NaN if no cable goes there
    float liveOffset (const juce::String& paramId) const;
    void save (juce::ValueTree& parent) const;
    void load (const juce::ValueTree& parent);

    std::array<std::atomic<float>, numMods> value {};

private:
    float compute (int m, double ppq, float level, int n);
    struct Route { std::atomic<int> src { -1 }, slot { 0 }, type { 0 }, key { -1 }; };
    juce::AudioProcessorValueTreeState& state;
    Resolver resolve;
    Lookup lookup;
    std::array<Route, numRoutes> routes;
    std::array<juce::String, numRoutes> ids;
    std::array<float, numMods> env {}, held {}, target {}, smoothOut {};
    std::array<long long, numMods> stepIdx {};
    juce::Random rng;
    double sr = 44100.0, freePpq = 0.0;
};
} // namespace detec
