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
class ModuleView : public juce::Component, private juce::Timer
{
public:
    // modOffset (optional): live modulation of a parameter id in knob travel, NaN if none -> amber ring
    ModuleView (juce::AudioProcessorValueTreeState&, Module&, const juce::String& prefix,
                std::function<float (const juce::String&)> modOffset = nullptr);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void tip (const juce::String& t) { line.setText (t); }
    void timerCallback() override;
    std::function<float (const juce::String&)> modOffset;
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
    std::unique_ptr<juce::Component> custom;   // EQ curve, compressor meter
    VfdLine line;
};

// One rack slot: ears, header with module picker, bypass and move buttons, then the module panel.
// module chooser grouped by category (DRIVE & DIRT, FILTER & EQ ...). Item id = type index + 1 (0 = empty)
class TypePicker : public juce::ComboBox
{
public:
    TypePicker (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    std::function<void()> onPicked;
private:
    std::unique_ptr<juce::ParameterAttachment> att;
};

class SlotView : public juce::Component, public juce::DragAndDropTarget, private juce::Timer
{
public:
    // host = slot type/on/route, inner = the modules' own controls
    SlotView (juce::AudioProcessorValueTreeState& host, juce::AudioProcessorValueTreeState& inner, int slotIndex, std::vector<std::unique_ptr<Module>>& modules,
              std::function<void (int, int)> onSwap, std::function<float (const juce::String&)> modOffset = nullptr);
    std::function<void (int, int)> onMove;   // drag a slot by its SLOT label onto another slot
    void mouseDrag (const juce::MouseEvent&) override;
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override { dragHover = true; repaint(); }
    void itemDragExit (const SourceDetails&) override { dragHover = false; repaint(); }
    void itemDropped (const SourceDetails&) override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    static constexpr int height = 252;
    int preferredHeight() const { return view ? jmaxHeight : height; }
    std::function<void()> onHeightChange;

private:
    void rebuild (int type);
    juce::AudioProcessorValueTreeState& state;
    juce::AudioProcessorValueTreeState& inner;
    int index;
    std::vector<std::unique_ptr<Module>>& modules;
    std::unique_ptr<TypePicker> picker;
    std::unique_ptr<LitKey> power;
    std::unique_ptr<ChoiceChips> route;
    juce::TextButton up { "UP" }, down { "DN" };
    void timerCallback() override;
    bool dragHover = false, parallel = false;
    std::unique_ptr<ModuleView> view;
    juce::ParameterAttachment typeWatch;
    int currentType = -1, jmaxHeight = 252;
    std::function<float (const juce::String&)> modFn;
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
