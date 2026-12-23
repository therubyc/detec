#pragma once
#include "Plugins.h"

// Detec Patch: a patchable effect graph. 8 nodes (any Detec module), free audio cables between them
// (including feedback loops), 4 modulation sources and 16 mod cables onto any knob.
namespace detec
{
class PatchProcessor : public DetecProcessor
{
public:
    static constexpr int numNodes = 8, numMods = 4, numRoutes = 16;
    PatchProcessor();
    const juce::String getName() const override { return "Detec Patch"; }
    void prepareToPlay (double, int) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // graph: bit 0 = patch input, bit k+1 = node k
    std::array<std::atomic<uint32_t>, numNodes> inMask;
    std::atomic<uint32_t> outMask { 0 };
    void toggleCable (int source, int dest);   // source -1 = IN, dest numNodes = OUT
    bool hasCable (int source, int dest) const;
    void clearInputs (int dest);

    struct Route { std::atomic<int> src { -1 }, node { 0 }, type { 0 }, key { -1 }; };
    std::array<Route, numRoutes> routes;
    int addRoute (int src, const juce::String& paramId);   // returns route index or -1
    void removeRoute (int r);
    juce::String routeLabel (int r) const;

    std::array<std::vector<std::unique_ptr<Module>>, numNodes> nodes;
    std::array<std::atomic<float>, numMods> modValue {};   // for the UI
    int nodeType (int k) const { return (int) state.getRawParameterValue ("n" + juce::String (k + 1) + "_type")->load(); }

    struct RouteDef { int src, node; const char* key; float amount; };
    struct PatchPreset
    {
        const char* name;
        std::array<std::pair<const char*, const char*>, numNodes> nodes;   // module id, module preset
        std::array<uint32_t, numNodes> in;
        uint32_t out;
        std::vector<RouteDef> routes;
        std::array<std::array<int, 3>, numMods> mods;   // type, rate, shape
    };
    static const std::vector<PatchPreset>& patchPresets();
    void applyPatchPreset (int i);
    int currentPreset = -1;

private:
    float computeMod (int m, double ppq, bool playing, float inLevel, int n);
    std::array<juce::AudioBuffer<float>, numNodes> nodeOut;
    juce::AudioBuffer<float> nodeIn, inCopy;
    std::array<float, numMods> lfoFree {}, env {}, randHeld {}, randTarget {};
    std::array<long long, numMods> randStep {};
    juce::Random rng;
    double freePpq = 0.0, sr = 44100.0;
    juce::SmoothedValue<float> outGain, mix;
};
} // namespace detec
