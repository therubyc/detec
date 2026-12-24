#include "ModUI.h"

namespace detec::ui
{
using namespace juce;

void drawJack (Graphics& g, Point<float> c, Colour ring, bool hot)
{
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillEllipse (Rectangle<float> (20.f, 20.f).withCentre (c.translated (1, 2)));
    g.setGradientFill (ColourGradient (Colour (0xffd9d9d6), c.x - 6, c.y - 6, Colour (0xff6e6d69), c.x + 6, c.y + 6, false));
    g.fillEllipse (Rectangle<float> (18.f, 18.f).withCentre (c));
    g.setColour (Colour (0xff0b0b0b)); g.fillEllipse (Rectangle<float> (9.f, 9.f).withCentre (c));
    g.setColour (ring.withAlpha (hot ? 1.f : 0.7f)); g.drawEllipse (Rectangle<float> (22.f, 22.f).withCentre (c), hot ? 2.5f : 1.2f);
}

String knobParamAt (Point<int> screen)
{
    for (auto* c = Desktop::getInstance().findComponentAt (screen); c != nullptr; c = c->getParentComponent())
        if (auto* s = dynamic_cast<Slider*> (c))
            if (s->getProperties().contains ("pid")) return s->getProperties()["pid"].toString();
    return {};
}

// =================================================================== ModStrip
ModStrip::ModStrip (AudioProcessorValueTreeState& st, ModEngine& e) : engine (e)
{
    for (int m = 0; m < ModEngine::numMods; ++m)
    {
        const auto pre = "m" + String (m + 1) + "_";
        auto tip = [this] (const String& t) { if (onTip) onTip (t); };
        addAndMakeVisible (types.add (new ChoiceChips (st, pre + "type", tip,
            "TYPE - LFO = WAVE, FOLLOW = HOW LOUD THE INPUT IS, RANDOM = NEW VALUE EACH STEP, STEPS = 8-STEP PATTERN")));
        for (auto id : { "rate", "shape" })
        {
            auto* cb = boxes.add (new ComboBox());
            cb->addItemList (dynamic_cast<AudioParameterChoice*> (st.getParameter (pre + id))->choices, 1);
            cb->setTooltip (String (id) == "rate" ? "Speed, synced to the DAW" : "LFO waveform");
            addAndMakeVisible (cb);
            boxAtts.add (new AudioProcessorValueTreeState::ComboBoxAttachment (st, pre + id, *cb));
        }
        auto* s = smooth.add (new Slider (Slider::LinearHorizontal, Slider::NoTextBox));
        s->setColour (Slider::trackColourId, col::amber.withAlpha (0.6f));
        s->setColour (Slider::thumbColourId, col::cream);
        s->setTooltip ("Smooth: glides between values");
        addAndMakeVisible (s);
        smoothAtts.add (new AudioProcessorValueTreeState::SliderAttachment (st, pre + "smooth", *s));
        addAndMakeVisible (uni.add (new VfdChip (st, pre + "uni", "UNI", tip, "UNI - ONLY UPWARDS (0..1) INSTEAD OF UP AND DOWN AROUND THE KNOB")));
    }
    startTimerHz (30);
}

Rectangle<float> ModStrip::cell (int m) const { const float w = getWidth() / 4.f; return Rectangle<float> (m * w, 0, w, (float) getHeight()).reduced (6.f, 4.f); }
Point<float> ModStrip::jack (int m) const { auto c = cell (m); return { c.getRight() - 22.f, c.getY() + 24.f }; }

void ModStrip::resized()
{
    for (int m = 0; m < ModEngine::numMods; ++m)
    {
        auto c = cell (m).toNearestInt().reduced (10, 6);
        c.removeFromTop (16);
        c.removeFromRight (34);
        types[m]->setBounds (c.removeFromTop (22));
        c.removeFromTop (5);
        auto row = c.removeFromTop (22);
        boxes[m * 2]->setBounds (row.removeFromLeft (row.getWidth() / 2 - 3));
        boxes[m * 2 + 1]->setBounds (row.withTrimmedLeft (3));
        c.removeFromTop (5);
        auto row2 = c.removeFromTop (20);
        uni[m]->setBounds (row2.removeFromRight (44));
        smooth[m]->setBounds (row2.withTrimmedLeft (52).withTrimmedRight (6));
    }
}

void ModStrip::paint (Graphics& g)
{
    for (int m = 0; m < ModEngine::numMods; ++m)
    {
        auto c = cell (m);
        paintPanel (g, c, Panel::Black);
        g.setColour (Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (c, 5.f, 1.f);
        g.setColour (col::amber); g.setFont (jost (11.f, true).withExtraKerningFactor (0.3f));
        auto head = c.reduced (10.f, 6.f).removeFromTop (16.f);
        g.drawText ("MOD " + String (m + 1), head, Justification::centredLeft, false);
        const float v = engine.value[(size_t) m].load();
        auto bar = head.withTrimmedLeft (62.f).withTrimmedRight (40.f).reduced (0, 4);
        g.setColour (Colours::black.withAlpha (0.6f)); g.fillRect (bar);
        const float x0 = bar.getCentreX(), x1 = bar.getCentreX() + jlimit (-1.f, 1.f, v) * bar.getWidth() * 0.5f;
        g.setColour (col::amber); g.fillRect (Rectangle<float> (jmin (x0, x1), bar.getY(), std::abs (x1 - x0) + 1.f, bar.getHeight()));
        g.setColour (col::cream.withAlpha (0.7f)); g.setFont (jost (9.f, true).withExtraKerningFactor (0.2f));
        g.drawText ("SMOOTH", smooth[m]->getBounds().toFloat().withX (c.getX() + 10.f).withWidth (50.f), Justification::centredLeft, false);
        drawJack (g, jack (m), col::amber, m == dragging);
    }
}

void ModStrip::mouseDown (const MouseEvent& e)
{
    for (int m = 0; m < ModEngine::numMods; ++m) if (e.position.getDistanceFrom (jack (m)) < 14.f) dragging = m;
    if (dragging >= 0 && onTip) onTip ("NOW DROP THE CABLE ON ANY KNOB BELOW");
}
void ModStrip::mouseDrag (const MouseEvent& e) { if (dragging >= 0 && onDrag) onDrag (dragging, e.getScreenPosition()); }
void ModStrip::mouseUp (const MouseEvent& e)
{
    if (dragging >= 0 && onDrop) onDrop (dragging, e.getScreenPosition());
    dragging = -1;
    repaint();
}

// =================================================================== RouteList
RouteList::RouteList (AudioProcessorValueTreeState& st, ModEngine& e) : engine (e)
{
    for (int r = 0; r < ModEngine::numRoutes; ++r)
    {
        auto* s = sliders.add (new Slider (Slider::LinearHorizontal, Slider::NoTextBox));
        s->setColour (Slider::trackColourId, col::amber);
        s->setColour (Slider::thumbColourId, col::cream);
        s->setTooltip ("Amount: how far the mod moves the knob. Left of centre = inverted");
        atts.add (new AudioProcessorValueTreeState::SliderAttachment (st, "r" + String (r + 1) + "_amt", *s));
        auto* x = removes.add (new TextButton ("X"));
        x->onClick = [this, r] { engine.removeRoute (r); refresh(); };
        addChildComponent (s); addChildComponent (x);
    }
    startTimerHz (4);
}

void RouteList::refresh()
{
    int row = 0;
    labels.clearQuick(); rows.clearQuick();
    for (int r = 0; r < ModEngine::numRoutes; ++r)
    {
        const bool on = engine.routeActive (r);
        const int y = 26 + row * 22;
        const bool fits = y + 22 <= getHeight() - 2;
        sliders[r]->setVisible (on && fits); removes[r]->setVisible (on && fits);
        if (on && fits)
        {
            sliders[r]->setBounds (getWidth() - 140, y + 2, 100, 18);
            removes[r]->setBounds (getWidth() - 34, y + 1, 22, 20);
            labels.add (engine.routeLabel (r));
            rows.add (y);
            ++row;
        }
    }
    shown = row;
    repaint();
}

void RouteList::timerCallback()
{
    int count = 0;
    for (int r = 0; r < ModEngine::numRoutes; ++r) if (engine.routeActive (r)) ++count;
    if (count != lastCount) { lastCount = count; refresh(); }
}

void RouteList::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    paintPanel (g, r, Panel::Black);
    g.setColour (col::amber); g.setFont (jost (11.f, true).withExtraKerningFactor (0.3f));
    g.drawText ("MOD CABLES", r.reduced (12.f, 8.f).removeFromTop (16.f), Justification::centredLeft, false);
    g.setColour (col::cream.withAlpha (0.6f)); g.setFont (jost (9.f, true));
    g.drawText ("AMOUNT", r.reduced (12.f, 8.f).removeFromTop (16.f).withTrimmedRight (48.f), Justification::centredRight, false);
    for (int i = 0; i < shown; ++i)
        glowText (g, labels[i], Rectangle<float> (10.f, (float) rows[i], (float) getWidth() - 160.f, 22.f), vt (15.f), col::amber, Justification::centredLeft);
    int total = 0;
    for (int k = 0; k < ModEngine::numRoutes; ++k) if (engine.routeActive (k)) ++total;
    if (total > shown)
        g.drawText ("+" + String (total - shown) + " MORE", r.reduced (12.f, 8.f).removeFromTop (16.f).withTrimmedLeft (90.f), Justification::centredLeft, false);
    if (shown == 0)
        glowText (g, "NO MOD CABLES YET. DRAG AN AMBER JACK ONTO A KNOB.", r.reduced (12.f, 0.f).withTrimmedTop (28.f).withHeight (22.f), vt (15.f), col::amber.withAlpha (0.7f), Justification::centredLeft);
}
} // namespace detec::ui
