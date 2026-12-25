#pragma once
#include "Plugins.h"
#include "../core/DetecFx.h"

// Detec Patch: a patchable effect network, kept simple.
// 8 nodes (any Detec or Airwindows module), a click matrix that says which node feeds which
// (feedback allowed), level and pan per node, 4 mod sources onto any knob, random and init.
namespace detec
{
class PatchProcessor : public DetecProcessor
{
public:
    static constexpr int numNodes = 8;
    PatchProcessor();
    const juce::String getName() const override { return "Detec Patch"; }
    void prepareToPlay (double, int) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // matrix: bit 0 = patch input, bit k+1 = node k.  dest numNodes = OUT
    std::array<std::atomic<uint32_t>, numNodes> inMask;
    std::atomic<uint32_t> outMask { 0 };
    void toggleCable (int source, int dest);
    bool hasCable (int source, int dest) const;
    juce::String sourcesText (int dest) const;   // "IN + N2"
    juce::String nodeName (int k) const;          // "N3 FILTER"

    std::unique_ptr<InnerState> inner;   // every module's controls (hidden from the host)
    std::array<std::vector<std::unique_ptr<Module>>, numNodes> nodes;
    std::array<std::unique_ptr<SlotParams>, numNodes> nodeParams;   // host macros per node
    std::unique_ptr<ModEngine> mods;
    int nodeType (int k) const { return (int) state.getRawParameterValue ("n" + juce::String (k + 1) + "_type")->load(); }
    Module* nodeModule (int k) const { const int t = nodeType (k); return t > 0 ? nodes[(size_t) k][(size_t) t - 1].get() : nullptr; }
    juce::String nodePrefix (int k) const;

    struct RouteDef { int src; const char* param; float amount; };   // param relative to the node: "n3_filter_cutoff"
    struct PatchPreset
    {
        const char* name;
        const char* about;
        std::array<std::pair<const char*, const char*>, numNodes> nodes;   // module id, module preset
        std::array<uint32_t, numNodes> in;
        uint32_t out;
        std::vector<RouteDef> routes;
        std::array<std::array<int, 3>, ModEngine::numMods> mods;   // type, rate, shape
    };
    static const std::vector<PatchPreset>& patchPresets();
    void applyPatchPreset (int i);
    void randomise();
    void initPatch();
    int currentPreset = -1;
    juce::String presetText;

private:
    void set (const juce::String& id, float v);
    std::array<juce::AudioBuffer<float>, numNodes> nodeOut;
    juce::AudioBuffer<float> nodeIn, inCopy, wet;
    double sr = 44100.0;
    juce::SmoothedValue<float> inGain, outGain, mix;
    std::array<juce::SmoothedValue<float>, numNodes> lvlL, lvlR;
    juce::Random rng;
    // latency: nodes like Alter run late; the dry input (IN on the OUT row and the MIX knob) waits for them
    std::array<Ring, 2> dryDelay;
    int latency = 0;
};
} // namespace detec
