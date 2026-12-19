#pragma once
#include "Look.h"
#include "DriveParts.h"
#include "../core/Modules.h"

namespace detec::ui
{
Panel panelFor (const juce::String& typeName);
class EchoScope;

// Builds a hardware front panel for any module from its parameter specs:
// first knob = hero, choices = VFD chips, bools = lit keys, the rest = small knobs.
// The Gate gets its step editor in the display.
class ModuleView : public juce::Component
{
public:
    ModuleView (juce::AudioProcessorValueTreeState&, Module&, const juce::String& prefix);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void tip (const juce::String& t) { line.setText (t); }
    Module& module;
    Panel panel;
    std::unique_ptr<Knob> hero;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<ChoiceChips> chips;
    juce::OwnedArray<LitKey> keys;
    std::unique_ptr<StepEditor> steps;
    RubberKey presetPrev { false }, presetNext { true };
    std::unique_ptr<juce::TextButton> rand;
    VfdLine presetName;
    int presetIndex = -1;
    std::unique_ptr<Vu> vu;
    std::unique_ptr<PanScope> scope;
    std::unique_ptr<FilterScope> fscope;
    std::unique_ptr<EchoScope> escope;
    VfdLine line;
};

// One rack slot: ears, header with module picker, bypass and move buttons, then the module panel.
class SlotView : public juce::Component
{
public:
    SlotView (juce::AudioProcessorValueTreeState&, int slotIndex, std::vector<std::unique_ptr<Module>>& modules,
              std::function<void (int, int)> onSwap);
    void paint (juce::Graphics&) override;
    void resized() override;
    static constexpr int height = 252;
    int preferredHeight() const { return view ? jmaxHeight : height; }
    std::function<void()> onHeightChange;

private:
    void rebuild (int type);
    juce::AudioProcessorValueTreeState& state;
    int index;
    std::vector<std::unique_ptr<Module>>& modules;
    juce::ComboBox picker;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> pickerAtt;
    std::unique_ptr<LitKey> power;
    juce::TextButton up { "UP" }, down { "DN" };
    std::unique_ptr<ModuleView> view;
    juce::ParameterAttachment typeWatch;
    int currentType = -1, jmaxHeight = 252;
};

// VFD display of the echo: taps left above the line, right below, time and style as text
class EchoScope : public juce::Component, private juce::Timer
{
public:
    explicit EchoScope (EchoModule& m) : echo (m) { startTimerHz (20); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override { repaint(); }
    EchoModule& echo;
};
} // namespace detec::ui
