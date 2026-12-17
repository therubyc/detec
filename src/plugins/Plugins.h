#pragma once
#include "../core/Modules.h"
#include "../ui/Views.h"

namespace detec
{
TimeInfo readTime (juce::AudioPlayHead*);

// Base for both plugins: stereo in/out, APVTS state save/load.
class DetecProcessor : public juce::AudioProcessor
{
public:
    DetecProcessor (juce::AudioProcessorValueTreeState::ParameterLayout);
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void releaseResources() override {}
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    juce::AudioProcessorValueTreeState state;
};

// ------------------------------------------------------------------ Detec Drive
class DriveProcessor : public DetecProcessor
{
public:
    DriveProcessor();
    const juce::String getName() const override { return "Detec Drive"; }
    void prepareToPlay (double, int) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    DriveModule drive;

    void applyPreset (int index);
    juce::String presetName() const { return drive.presets()[(size_t) currentPreset].name; }
    int currentPreset = 0;
};

// ------------------------------------------------------------------ Detec Rack
class RackProcessor : public DetecProcessor
{
public:
    static constexpr int numSlots = 4;
    RackProcessor();
    const juce::String getName() const override { return "Detec Rack"; }
    void prepareToPlay (double, int) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    void swapSlots (int a, int b);   // message thread: swaps every parameter of two slots

    struct RackPreset { const char* name; std::array<std::pair<const char*, const char*>, numSlots> slots; };   // {module id, preset name}
    static const std::vector<RackPreset>& rackPresets();
    void applyRackPreset (int index);
    int currentRackPreset = -1;

    std::array<std::vector<std::unique_ptr<Module>>, numSlots> slots;   // one instance per module type per slot

private:
    juce::SmoothedValue<float> outGain;
    int lastLatency = -1;
    std::atomic<int> pendingReset { 0 };   // bit per slot, cleared on the audio thread
};
} // namespace detec
