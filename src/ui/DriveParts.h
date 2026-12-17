#pragma once
#include "Look.h"

// Front-panel parts that match the Detec Drive mockup.
namespace detec::ui
{
using Tip = std::function<void (const juce::String&)>;

// square bezel key with a lit lens, bound to a bool parameter
class BezelKey : public juce::Component
{
public:
    BezelKey (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& label, Tip, const juce::String& tip);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { att.setValueAsCompleteGesture (on ? 0.f : 1.f); }
    void mouseEnter (const juce::MouseEvent&) override { if (onTip) onTip (tip); }
    void mouseExit (const juce::MouseEvent&) override { if (onTip) onTip ({}); }

private:
    bool on = false;
    juce::String label, tip;
    juce::ParameterAttachment att;
    Tip onTip;
};

// metal bat-handle toggle (IN / OUT)
class Lever : public juce::Component
{
public:
    Lever (juce::AudioProcessorValueTreeState&, const juce::String& id, Tip, const juce::String& tip);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { att.setValueAsCompleteGesture (on ? 0.f : 1.f); }
    void mouseEnter (const juce::MouseEvent&) override { if (onTip) onTip (tip); }
    void mouseExit (const juce::MouseEvent&) override { if (onTip) onTip ({}); }

private:
    bool on = true;
    juce::String tip;
    juce::ParameterAttachment att;
    Tip onTip;
};

// chickenhead rotary selector with engraved labels around it
class ChickenHead : public juce::Component
{
public:
    ChickenHead (juce::AudioProcessorValueTreeState&, const juce::String& id, Tip, const juce::String& tip);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { if (onTip) onTip (tip); }
    void mouseExit (const juce::MouseEvent&) override { if (onTip) onTip ({}); }

private:
    float angleFor (int i) const;
    juce::Point<float> knobCentre() const;
    juce::StringArray names;
    int current = 0, dragStart = 0;
    juce::String tip;
    juce::ParameterAttachment att;
    Tip onTip;
};

// VU meter with a real dB scale
class VuMeter : public juce::Component, private juce::Timer
{
public:
    explicit VuMeter (std::atomic<float>& src) : source (src) { startTimerHz (30); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    static float fracFor (float db);
    std::atomic<float>& source;
    float needleDb = -20.f;
};

// two-part red 7-segment display: preset on the left, last touched value on the right
class SegPanel : public juce::Component
{
public:
    void setTexts (const juce::String& preset, const juce::String& value) { left = preset; right = value; repaint(); }
    void paint (juce::Graphics&) override;
    static void drawDigits (juce::Graphics&, juce::Rectangle<float>, const juce::String&, int cells);

private:
    juce::String left, right;
};

// small value field inside a VFD: drag up/down to change a 0..1 parameter
class VfdField : public juce::Component
{
public:
    VfdField (juce::AudioProcessorValueTreeState&, const juce::String& id, Tip, const juce::String& tip);
    void setName (const juce::String& n) { name = n; setVisible (n.isNotEmpty()); repaint(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { att.endGesture(); }
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { if (onTip) onTip (tip); }
    void mouseExit (const juce::MouseEvent&) override { if (onTip) onTip ({}); }

private:
    juce::String name, tip;
    float value = 0.f, startValue = 0.f;
    juce::RangedAudioParameter* param;
    juce::ParameterAttachment att;
    Tip onTip;
};

// toggle chip inside a VFD, bound to a bool parameter
class VfdChip : public juce::Component
{
public:
    VfdChip (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& label, Tip, const juce::String& tip);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { att.setValueAsCompleteGesture (on ? 0.f : 1.f); }
    void mouseEnter (const juce::MouseEvent&) override { if (onTip) onTip (tip); }
    void mouseExit (const juce::MouseEvent&) override { if (onTip) onTip ({}); }

private:
    bool on = false;
    juce::String label, tip;
    juce::ParameterAttachment att;
    Tip onTip;
};

// small rubber key (preset prev / next)
class RubberKey : public juce::Button
{
public:
    explicit RubberKey (bool pointsRight) : juce::Button ("key"), right (pointsRight) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    bool right;
};
} // namespace detec::ui
