#pragma once
#include "../core/Modules.h"
#include "../ui/Views.h"
#include "../core/ModEngine.h"
#include "../core/SlotParams.h"

namespace detec
{
TimeInfo readTime (juce::AudioPlayHead*);
// resolves "s3_filter_cutoff" style ids (prefix letter + 1-based slot) to slot/type/key
ModEngine::Target resolveParam (const juce::String& paramId, const juce::String& prefix, int count,
                                const std::function<std::vector<std::unique_ptr<Module>>& (int)>& slotModules);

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
    void moveSlot (int from, int to);   // message thread: moves a slot, the others shift
    juce::String chainText() const;     // e.g. "1 DRIVE > ( 2 GATE | 3 ECHO ) > 4 PAN"

    // Console rule check (Airwindows Console needs: Console Ch LAST, Console Buss FIRST, no level change in between/after)
    struct ConsoleCheck { bool present = false, problem = false; juce::String text; std::function<void()> fix; };
    ConsoleCheck consoleCheck();       // message thread

    struct ModRoute { int src; const char* param; float amount; };   // mod source 0-3 > parameter id ("s2_filter_cutoff")
    // mods per source: {type 0 LFO 1 Follow 2 Random 3 Steps, rate index (0 4/1 .. 4 1/4, 5 1/8, 6 1/16), shape}
    using ModSetup = std::array<std::array<int, 3>, 4>;
    struct RackPreset
    {
        const char* name;
        std::array<std::pair<const char*, const char*>, numSlots> slots;   // {module id, preset name}
        std::array<bool, numSlots> parallel {};
        std::vector<ModRoute> routes {};
        ModSetup mods { { { 0, 4, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } };
        float outDb = 0.f;   // rack OUT for this preset (level match)
        const char* category = nullptr;   // "BANK/SUB"; empty = derived from position (see rackPresetCategory)
    };
    static juce::String rackPresetCategory (int index);   // e.g. "DDS CLAUDE MIX/VOCALS"
    static const std::vector<RackPreset>& rackPresets();
    void applyRackPreset (int index);
    int currentRackPreset = -1;

    std::unique_ptr<InnerState> inner;   // every module's controls (hidden from the host)
    std::array<std::vector<std::unique_ptr<Module>>, numSlots> slots;   // one instance per module type per slot
    std::array<std::unique_ptr<SlotParams>, numSlots> slotParams;       // host macros per slot
    std::unique_ptr<ModEngine> mods;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

private:
    juce::SmoothedValue<float> outGain;
    int lastLatency = -1;
    std::atomic<int> pendingReset { 0 };   // bit per slot, cleared on the audio thread
    juce::AudioBuffer<float> groupIn, branch[numSlots];
    std::array<juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None>, numSlots> comp;
};
} // namespace detec
