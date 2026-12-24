#pragma once
#include "Look.h"
#include "DriveParts.h"
#include "../core/ModEngine.h"

// Shared modulation UI for Detec Rack and Detec Patch.
namespace detec::ui
{
void drawJack (juce::Graphics&, juce::Point<float> centre, juce::Colour ring, bool hot);

// four mod sources side by side; drag from an amber jack onto any knob to make a mod cable
class ModStrip : public juce::Component, private juce::Timer
{
public:
    ModStrip (juce::AudioProcessorValueTreeState&, ModEngine&);
    std::function<void (int mod, juce::Point<int> screen)> onDrag, onDrop;
    std::function<void (const juce::String&)> onTip;
    juce::Point<float> jack (int m) const;
    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> cell (int m) const;
    void timerCallback() override { repaint(); }
    ModEngine& engine;
    juce::OwnedArray<ChoiceChips> types;
    juce::OwnedArray<juce::ComboBox> boxes;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> boxAtts;
    juce::OwnedArray<juce::Slider> smooth;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> smoothAtts;
    juce::OwnedArray<VfdChip> uni;
    int dragging = -1;
};

// list of mod cables with amount and delete
class RouteList : public juce::Component, private juce::Timer
{
public:
    RouteList (juce::AudioProcessorValueTreeState&, ModEngine&);
    void refresh();
    void resized() override { refresh(); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    ModEngine& engine;
    juce::OwnedArray<juce::Slider> sliders;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> atts;
    juce::OwnedArray<juce::TextButton> removes;
    juce::StringArray labels;
    juce::Array<int> rows;
    int shown = -1, lastCount = -1;
};

// helper: find the parameter id of the knob under a screen point (for dropping mod cables)
juce::String knobParamAt (juce::Point<int> screen);
} // namespace detec::ui
