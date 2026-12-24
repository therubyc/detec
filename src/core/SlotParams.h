#pragma once
#include "Modules.h"

// Keeps the host's parameter list short.
//
// Every module's controls live in an INNER state the host never sees (an APVTS on a hidden processor).
// Per slot (or Patch node) the host only gets a fixed set of "macro" parameters. They always stand for
// the controls of the module that is CURRENTLY in that slot: their name ("S2 Cutoff") and their value
// text ("1200 Hz") follow the module. So the automation list shows "S1 Type, S1 On, S1 Cutoff ..."
// instead of every control of every module in every slot.
//
// Sync, both ways:
//   host automation  -> macro -> inner control   (audio thread, in process())
//   knob / preset    -> inner control -> macro   (message thread, through a parameter listener)
// When the module in a slot changes, the macros are refilled from the new module's values.
namespace detec
{
// a processor that exists only to own the inner parameters; never given to a host
class InnerProcessor : public juce::AudioProcessor
{
public:
    const juce::String getName() const override { return "inner"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}
};

struct InnerState
{
    // letter "s" (rack slots) or "n" (patch nodes); module params are "<letter><i>_<type>_<key>"
    InnerState (const juce::String& letter, int count);
    InnerProcessor dummy;
    juce::AudioProcessorValueTreeState state;
    // copy module parameters out of a saved tree from before v0.12 (when they were host parameters)
    void loadLegacy (const juce::ValueTree& hostTree);
};

class MacroParam : public juce::AudioParameterFloat
{
public:
    MacroParam (const juce::String& id, const juce::String& fallbackName);
    juce::String getName (int maxLen) const override;
    juce::String getText (float v, int maxLen) const override;
    std::atomic<juce::RangedAudioParameter*> target { nullptr };
    juce::String slotTag;   // "S2 "
};

class SlotParams : private juce::AudioProcessorParameter::Listener, private juce::AsyncUpdater, private juce::Timer
{
public:
    static int numMacros();   // = the most controls any module has
    static juce::String macroId (const juce::String& pre, int k) { return pre + "p" + juce::String (k + 1).paddedLeft ('0', 2); }
    static void addMacros (juce::AudioProcessorValueTreeState::ParameterLayout&, const juce::String& pre, const juce::String& tag);

    // pre = "s2_", host = plugin state (type param = pre + "type"), inner = module params
    SlotParams (const juce::String& pre, juce::AudioProcessorValueTreeState& host, juce::AudioProcessorValueTreeState& inner);
    ~SlotParams() override;
    void process();             // audio thread, once per block
    void refresh();             // message thread: refill macros from the current module (after load, swap ...)
    void flush() { checkType(); handleUpdateNowIfNeeded(); }   // message thread: apply a pending refill right now
    std::function<void()> onInfoChanged;   // names changed -> host display update

private:
    int currentType() const { return (int) typeParam->load(); }
    void checkType();
    void parameterValueChanged (int, float) override;
    void parameterGestureChanged (int, bool) override;
    void handleAsyncUpdate() override;
    void timerCallback() override { checkType(); }
    juce::String pre;
    std::atomic<float>* typeParam;
    std::vector<MacroParam*> macros;
    std::vector<std::vector<juce::RangedAudioParameter*>> perType;   // [type][k] inner params, type 0 = empty
    std::map<int, std::pair<int, int>> where;   // inner param index -> (type, k)
    std::vector<std::atomic<float>> last;
    std::atomic<int> lastType { -1 };
};
} // namespace detec
