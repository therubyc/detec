#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../core/Module.h"

// Detec hardware look: panels, knobs, VFD displays, keys. Colours follow the mockups.
namespace detec::ui
{
namespace col
{
    const juce::Colour teal { 0xff6ff5dc }, amber { 0xffffb347 }, red7 { 0xffff3a1e },
        petrol1 { 0xff3a5f63 }, petrol2 { 0xff243e41 }, grey1 { 0xffe4e1d8 }, grey2 { 0xffc6c2b6 },
        navy1 { 0xff34405a }, navy2 { 0xff1f283b }, ink { 0xff1d1d1b }, cream { 0xffefeee8 }, rack { 0xff121212 };
}

enum class Panel { Petrol, Grey, Navy, Black };
juce::Colour legendFor (Panel p);
juce::Font jost (float h, bool bold = false);
juce::Font vt (float h);
void paintPanel (juce::Graphics&, juce::Rectangle<float>, Panel);
void paintEars (juce::Graphics&, juce::Rectangle<float> unit);   // rack ears with screws
void paintVfd (juce::Graphics&, juce::Rectangle<float>, juce::Colour glow = col::teal);
void glowText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Font, juce::Colour, juce::Justification);

enum class KnobStyle { Hero, Alu, Black, Cap };

class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
};

// ---------------------------------------------------------------- Knob bound to a parameter
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label,
          KnobStyle, Panel, std::function<void (const juce::String&)> onTip, const juce::String& tip);
    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    juce::Slider slider;
    juce::String endLo, endHi;

private:
    juce::String label, tip;
    Panel panel;
    std::function<void (const juce::String&)> onTip;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

// ---------------------------------------------------------------- VFD chips for a choice param
class ChoiceChips : public juce::Component
{
public:
    ChoiceChips (juce::AudioProcessorValueTreeState&, const juce::String& paramId, std::function<void (const juce::String&)> onTip, const juce::String& tip);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { if (onTip) onTip (tip); }
    void mouseExit (const juce::MouseEvent&) override { if (onTip) onTip ({}); }
    int lineCount (float w = -1.f) const { if (w < 0) w = (float) getWidth(); return names.size() > 6 && w / (float) names.size() < 44.f ? 2 : 1; }

private:
    juce::Rectangle<float> cell (int i) const;
    juce::RangedAudioParameter* param;
    juce::StringArray names;
    int current = 0;
    juce::ParameterAttachment att;
    std::function<void (const juce::String&)> onTip;
    juce::String tip;
};

// ---------------------------------------------------------------- lit key bound to a bool param
class LitKey : public juce::Component
{
public:
    LitKey (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label, Panel,
            std::function<void (const juce::String&)> onTip, const juce::String& tip);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { if (onTip) onTip (tip); }
    void mouseExit (const juce::MouseEvent&) override { if (onTip) onTip ({}); }

private:
    juce::RangedAudioParameter* param;
    bool on = false;
    juce::String label, tip;
    Panel panel;
    juce::ParameterAttachment att;
    std::function<void (const juce::String&)> onTip;
};

// ---------------------------------------------------------------- VU meter (reads a module meter)
class Vu : public juce::Component, private juce::Timer
{
public:
    explicit Vu (std::atomic<float>& src) : source (src) { startTimerHz (30); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    std::atomic<float>& source;
    float needle = 0.f;
};

// ---------------------------------------------------------------- 7-segment preset display
class SevenSeg : public juce::Component
{
public:
    void setText (const juce::String& t) { text = t; repaint(); }
    void paint (juce::Graphics&) override;

private:
    juce::String text;
};

// ---------------------------------------------------------------- VFD text line (tooltips)
// text display; text that does not fit scrolls slowly (after a short pause) so explanations are never cut
class VfdLine : public juce::Component, private juce::Timer
{
public:
    void setText (const juce::String& t) { if (t != text) { text = t; restart(); } }
    void setDefault (const juce::String& t) { if (t != dflt) { dflt = t; restart(); } }
    void setTextColour (juce::Colour c) { if (c != colour) { colour = c; repaint(); } }
    void paint (juce::Graphics&) override;
    void resized() override { restart(); }

private:
    void restart();
    void timerCallback() override;
    juce::String text, dflt;
    float offset = 0.f, overflow = 0.f;
    int hold = 0;
    juce::Colour colour { col::teal };
};

// ---------------------------------------------------------------- 16-step editor for the Gate
class StepEditor : public juce::Component, private juce::Timer
{
public:
    StepEditor (juce::AudioProcessorValueTreeState&, const juce::String& prefix, std::atomic<int>& playhead);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void loadPattern (int idx);

private:
    void timerCallback() override { repaint(); }
    void setFromMouse (juce::Point<float>);
    juce::AudioProcessorValueTreeState& state;
    juce::String prefix;
    std::atomic<int>& playhead;
};
// ---------------------------------------------------------------- pan position scope (VFD)
class PanScope : public juce::Component, private juce::Timer
{
public:
    explicit PanScope (std::atomic<float>& src) : source (src) { startTimerHz (30); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override { trail.insert (trail.begin(), source.load()); if (trail.size() > 24) trail.pop_back(); repaint(); }
    std::atomic<float>& source;
    std::vector<float> trail;
};
// ---------------------------------------------------------------- filter response scope (A white, B red)
class FilterScope : public juce::Component, private juce::Timer
{
public:
    FilterScope (std::atomic<float>& a, std::atomic<float>& b, std::atomic<int>& ma, std::atomic<int>& mb, std::atomic<float>& reso)
        : cutA (a), cutB (b), modeA (ma), modeB (mb), resonance (reso) { startTimerHz (30); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override { repaint(); }
    juce::Path curve (juce::Rectangle<float>, float fc, int mode, float reso) const;
    std::atomic<float> &cutA, &cutB;
    std::atomic<int> &modeA, &modeB;
    std::atomic<float>& resonance;
};
} // namespace detec::ui
