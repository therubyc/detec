#include "Look.h"
#include "../core/Modules.h"
#include "BinaryData.h"

namespace detec::ui
{
using namespace juce;

static Typeface::Ptr jostFace()
{
    static auto t = Typeface::createSystemTypefaceFor (BinaryData::Jost_ttf, BinaryData::Jost_ttfSize);
    return t;
}
static Typeface::Ptr vtFace()
{
    static auto t = Typeface::createSystemTypefaceFor (BinaryData::VT323_ttf, BinaryData::VT323_ttfSize);
    return t;
}
Font jost (float h, bool bold) { auto f = Font (FontOptions (jostFace()).withHeight (h)); return bold ? f.boldened() : f; }
Font vt (float h) { return Font (FontOptions (vtFace()).withHeight (h)); }

Colour legendFor (Panel p) { return p == Panel::Grey ? col::ink : col::cream; }

void paintPanel (Graphics& g, Rectangle<float> r, Panel p)
{
    Colour a, b;
    switch (p)
    {
        case Panel::Petrol: a = col::petrol1; b = col::petrol2; break;
        case Panel::Grey:   a = col::grey1;   b = col::grey2;   break;
        case Panel::Navy:   a = col::navy1;   b = col::navy2;   break;
        case Panel::Black:  a = Colour (0xff262625); b = Colour (0xff141413); break;
    }
    g.setGradientFill (ColourGradient (a, r.getX(), r.getY(), b, r.getX(), r.getBottom(), false));
    g.fillRect (r);
    // brushed texture
    g.setColour ((p == Panel::Grey ? Colours::black : Colours::white).withAlpha (0.018f));
    for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += 4.f)
        g.drawLine (x, r.getBottom(), x + r.getHeight() * 0.75f, r.getY(), 1.f);
    // top sheen + edge
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (p == Panel::Grey ? 0.3f : 0.07f), r.getCentreX(), r.getY(),
                                       Colours::transparentWhite, r.getCentreX(), r.getY() + r.getHeight() * 0.6f, true));
    g.fillRect (r);
    g.setColour (Colours::white.withAlpha (p == Panel::Grey ? 0.6f : 0.14f));
    g.drawHorizontalLine ((int) r.getY(), r.getX(), r.getRight());
}

void paintEars (Graphics& g, Rectangle<float> u)
{
    for (int side = 0; side < 2; ++side)
    {
        auto e = side == 0 ? u.removeFromLeft (36.f) : u.removeFromRight (36.f);
        g.setGradientFill (ColourGradient (Colour (0xff1a1a1a), e.getX(), 0, Colour (0xff2b2b2b), e.getRight(), 0, false));
        g.fillRect (e);
        for (int k = 0; k < 2; ++k)
        {
            auto slot = Rectangle<float> (14.f, 30.f).withCentre ({ e.getCentreX(), k == 0 ? e.getY() + 37.f : e.getBottom() - 37.f });
            g.setColour (Colour (0xff070707)); g.fillRoundedRectangle (slot, 7.f);
            auto screw = Rectangle<float> (16.f, 16.f).withCentre (slot.getCentre());
            g.setGradientFill (ColourGradient (Colour (0xfff4f4f2), screw.getX() + 4, screw.getY() + 4, Colour (0xff8f8c85), screw.getRight(), screw.getBottom(), true));
            g.fillEllipse (screw);
            g.setColour (Colour (0xff4a4843));
            g.drawLine (Line<float> (screw.getCentre().translated (-5, k ? 3.f : -3.f), screw.getCentre().translated (5, k ? -3.f : 3.f)), 2.f);
        }
    }
}

void paintVfd (Graphics& g, Rectangle<float> r, Colour glow)
{
    g.setColour (Colour (0xff161616)); g.fillRoundedRectangle (r.expanded (5.f), 8.f);
    g.setColour (Colour (0xff4b4b4b)); g.drawRoundedRectangle (r.expanded (5.5f), 8.f, 1.f);
    const bool amber = glow == col::amber;
    g.setGradientFill (ColourGradient (amber ? Colour (0xff2a1a06) : Colour (0xff0a2a27), r.getCentreX(), r.getCentreY() - r.getHeight() * 0.1f,
                                       amber ? Colour (0xff110a02) : Colour (0xff031110), r.getX(), r.getY(), true));
    g.fillRoundedRectangle (r, 6.f);
    // dot-matrix mesh
    g.setColour (Colours::black.withAlpha (0.35f));
    for (float y = r.getY() + 1; y < r.getBottom(); y += 3.f)
        g.drawHorizontalLine ((int) y, r.getX() + 2, r.getRight() - 2);
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.07f), r.getX(), r.getY(), Colours::transparentWhite, r.getX() + r.getWidth() * 0.3f, r.getBottom(), false));
    g.fillRoundedRectangle (r, 6.f);
}

void glowText (Graphics& g, const String& s, Rectangle<float> r, Font f, Colour c, Justification j)
{
    g.setFont (f);
    g.setColour (c.withAlpha (0.25f));
    for (auto d : { Point<float> (-1, 0), Point<float> (1, 0), Point<float> (0, -1), Point<float> (0, 1) })
        g.drawText (s, r.translated (d.x, d.y), j, false);
    g.setColour (c);
    g.drawText (s, r, j, false);
}

// =================================================================== knobs
Look::Look()
{
    setColour (ResizableWindow::backgroundColourId, col::rack);
    setColour (PopupMenu::backgroundColourId, Colour (0xff1b1b1a));
    setColour (PopupMenu::textColourId, col::cream);
    setColour (PopupMenu::highlightedBackgroundColourId, col::teal.withAlpha (0.3f));
    setColour (ComboBox::backgroundColourId, Colour (0xff031110));
    setColour (ComboBox::textColourId, col::teal);
    setColour (ComboBox::outlineColourId, col::teal.withAlpha (0.4f));
    setColour (ComboBox::arrowColourId, col::teal);
    setColour (TextButton::buttonColourId, Colour (0xff2a2b2d));
    setColour (TextButton::textColourOffId, col::cream);
    setDefaultSansSerifTypeface (jostFace());
}

void Look::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    const auto style = (KnobStyle) (int) s.getProperties().getWithDefault ("style", 1);
    const Colour legend ((uint32) (int64) s.getProperties().getWithDefault ("legend", (int64) col::cream.getARGB()));
    const auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float scaleR = jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const bool numbers = s.getProperties().getWithDefault ("numbers", false);
    const float bodyR = scaleR - (numbers ? 34.f : (style == KnobStyle::Hero ? 18.f : 11.f));
    const auto c = area.getCentre();
    const float ang = a0 + pos * (a1 - a0);

    // scale dots
    g.setColour (legend.withAlpha (0.9f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = a0 + (a1 - a0) * (float) i / 10.f;
        const float d = (i % 5 == 0) ? (style == KnobStyle::Hero ? 5.f : 4.f) : (style == KnobStyle::Hero ? 3.f : 2.5f);
        const auto pt = c.getPointOnCircumference (bodyR + (style == KnobStyle::Hero ? 10.f : 6.5f), a);
        g.fillEllipse (Rectangle<float> (d, d).withCentre (pt));
        if (numbers)
        {
            g.setFont (jost (12.f, true));
            g.drawText (String (i), Rectangle<float> (22.f, 14.f).withCentre (c.getPointOnCircumference (bodyR + 26.f, a)), Justification::centred, false);
        }
    }

    // modulation ring: amber arc from the knob position to where the mod takes it right now
    if (s.getProperties().contains ("mod"))
    {
        const float off = (float) s.getProperties()["mod"];
        const float p2 = jlimit (0.f, 1.f, pos + off);
        const float ringR = bodyR + (style == KnobStyle::Hero ? 6.f : 4.f);
        Path arc; arc.addCentredArc (c.x, c.y, ringR, ringR, 0.f, a0 + pos * (a1 - a0), a0 + p2 * (a1 - a0), true);
        g.setColour (col::amber.withAlpha (0.3f)); g.strokePath (arc, PathStrokeType (6.f));
        g.setColour (col::amber); g.strokePath (arc, PathStrokeType (2.5f));
        g.fillEllipse (Rectangle<float> (6.f, 6.f).withCentre (c.getPointOnCircumference (ringR, a0 + p2 * (a1 - a0))));
    }
    auto body = Rectangle<float> (bodyR * 2, bodyR * 2).withCentre (c);
    // contact shadow
    g.setColour (Colours::black.withAlpha (0.45f));
    g.fillEllipse (body.translated (bodyR * 0.06f, bodyR * 0.16f).expanded (bodyR * 0.04f));

    if (style == KnobStyle::Hero || style == KnobStyle::Black)
    {
        g.setGradientFill (ColourGradient (Colour (0xff2a2a2a), c.x, c.y - bodyR * 0.2f, Colour (0xff0a0a0a), c.x, c.y + bodyR, true));
        g.fillEllipse (body);
        // knurled skirt
        g.setColour (Colours::white.withAlpha (0.06f));
        for (int i = 0; i < 72; ++i)
        {
            const float a = (float) i / 72.f * MathConstants<float>::twoPi;
            g.drawLine (Line<float> (c.getPointOnCircumference (bodyR * 0.82f, a), c.getPointOnCircumference (bodyR * 0.99f, a)), 1.f);
        }
        auto cap = body.reduced (bodyR * 0.22f);
        g.setGradientFill (ColourGradient (Colour (0xff3a3a3a), cap.getX() + cap.getWidth() * 0.35f, cap.getY() + cap.getHeight() * 0.2f, Colour (0xff050505), cap.getRight(), cap.getBottom(), true));
        g.fillEllipse (cap);
        g.setColour (Colours::white.withAlpha (0.12f)); g.drawEllipse (cap, 1.f);
        if (style == KnobStyle::Hero)
        {   // engraved dimple pointer
            const auto pt = c.getPointOnCircumference (bodyR * 0.58f, ang);
            const float dd = jmax (6.f, bodyR * 0.16f);
            g.setColour (Colours::black.withAlpha (0.8f)); g.fillEllipse (Rectangle<float> (dd + 2, dd + 2).withCentre (pt));
            g.setGradientFill (ColourGradient (Colour (0xfff4efe2), pt.x, pt.y + 1, Colour (0xffa9a394), pt.x, pt.y - dd, false));
            g.fillEllipse (Rectangle<float> (dd, dd).withCentre (pt));
        }
        else
        {
            g.setColour (col::cream);
            g.drawLine (Line<float> (c.getPointOnCircumference (bodyR * 0.3f, ang), c.getPointOnCircumference (bodyR * 0.92f, ang)), 2.2f);
        }
    }
    else if (style == KnobStyle::Alu)
    {
        g.setGradientFill (ColourGradient (Colour (0xfff4f4f2), body.getX(), body.getY(), Colour (0xff55575a), body.getRight(), body.getBottom(), false));
        g.fillEllipse (body);
        auto top = body.reduced (bodyR * 0.08f);
        ColourGradient sheen (Colour (0xffe6e7e8), top.getCentreX(), top.getY(), Colour (0xff8b8d90), top.getCentreX(), top.getBottom(), false);
        sheen.addColour (0.45, Colour (0xffb9bbbe));
        g.setGradientFill (sheen); g.fillEllipse (top);
        g.setColour (Colours::white.withAlpha (0.08f));   // turned rings
        for (float r = bodyR * 0.2f; r < bodyR * 0.9f; r += 2.f) g.drawEllipse (Rectangle<float> (r * 2, r * 2).withCentre (c), 0.6f);
        // engraved groove: dark line + light lower edge
        const auto p1 = c.getPointOnCircumference (bodyR * 0.15f, ang), p2 = c.getPointOnCircumference (bodyR * 0.9f, ang);
        g.setColour (Colours::white.withAlpha (0.6f)); g.drawLine (Line<float> (p1.translated (0.8f, 0.8f), p2.translated (0.8f, 0.8f)), 2.f);
        g.setColour (Colour (0xff202124)); g.drawLine (Line<float> (p1, p2), 2.2f);
    }
    else   // Cap: red fluted
    {
        g.setGradientFill (ColourGradient (Colour (0xffff8a76), c.x - bodyR * 0.4f, c.y - bodyR * 0.5f, Colour (0xff4f0a05), c.x + bodyR, c.y + bodyR, true));
        g.fillEllipse (body);
        g.setColour (Colours::black.withAlpha (0.18f));
        for (int i = 0; i < 24; ++i)
        {
            const float a = ang + (float) i / 24.f * MathConstants<float>::twoPi;
            g.fillEllipse (Rectangle<float> (bodyR * 0.16f, bodyR * 0.16f).withCentre (c.getPointOnCircumference (bodyR * 0.9f, a)));
        }
        g.setColour (col::cream);
        g.drawLine (Line<float> (c.getPointOnCircumference (bodyR * 0.2f, ang), c.getPointOnCircumference (bodyR * 0.85f, ang)), 2.5f);
    }
}

// =================================================================== Knob component
Knob::Knob (AudioProcessorValueTreeState& st, const String& id, const String& lbl, KnobStyle style, Panel p,
            std::function<void (const String&)> tipFn, const String& t)
    : label (lbl.toUpperCase()), tip (t), panel (p), onTip (std::move (tipFn))
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.getProperties().set ("style", (int) style);
    slider.getProperties().set ("legend", (int64) legendFor (p).getARGB());
    slider.getProperties().set ("pid", id);   // lets mod cables find their target
    slider.setPopupDisplayEnabled (true, true, nullptr);
    slider.setDoubleClickReturnValue (true, (double) st.getParameter (id)->convertFrom0to1 (st.getParameter (id)->getDefaultValue()));
    slider.addMouseListener (this, false);
    addAndMakeVisible (slider);
    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (st, id, slider);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (22);
    if (endLo.isNotEmpty()) r.removeFromBottom (6);
    slider.setBounds (r);
}

void Knob::paint (Graphics& g)
{
    const bool big = slider.getProperties()["style"].operator int() == (int) KnobStyle::Hero;
    g.setColour (legendFor (panel));
    g.setFont (jost (big ? 13.f : 11.f).withExtraKerningFactor (big ? 0.3f : 0.16f));
    g.drawText (label, getLocalBounds().removeFromTop (16), Justification::centred, false);
    if (endLo.isNotEmpty())
    {
        g.setFont (jost (9.f));
        g.setColour (legendFor (panel).withAlpha (0.85f));
        auto b = getLocalBounds().removeFromBottom (14).reduced (4, 0);
        g.drawText (endLo, b, Justification::centredLeft, false);
        g.drawText (endHi, b, Justification::centredRight, false);
    }
}

void Knob::mouseEnter (const MouseEvent&) { if (onTip) onTip (tip); }
void Knob::mouseExit (const MouseEvent&) { if (onTip) onTip ({}); }

// =================================================================== ChoiceChips
ChoiceChips::ChoiceChips (AudioProcessorValueTreeState& st, const String& id, std::function<void (const String&)> tipFn, const String& t)
    : param (st.getParameter (id)),
      names (dynamic_cast<AudioParameterChoice*> (param) ? dynamic_cast<AudioParameterChoice*> (param)->choices : StringArray()),
      att (*param, [this] (float v) { current = (int) v; repaint(); }),
      onTip (std::move (tipFn)), tip (t)
{
    att.sendInitialUpdate();
}

Rectangle<float> ChoiceChips::cell (int i) const
{
    const int lines = lineCount(), perLine = (names.size() + lines - 1) / lines;
    const float lh = (getHeight() - (lines - 1) * 3.f) / (float) lines;
    const float w = (float) getWidth() / (float) jmax (1, perLine);
    return Rectangle<float> ((i % perLine) * w, (i / perLine) * (lh + 3.f), w, lh).reduced (2.f, 0.f);
}

void ChoiceChips::paint (Graphics& g)
{
    g.setColour (Colour (0xff031110)); g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.f);
    const float fh = (names.size() > 6 && lineCount() == 1) ? 16.f : 18.f;
    for (int i = 0; i < names.size(); ++i)
    {
        auto r = cell (i);
        const bool on = i == current;
        const String label = r.getWidth() < 44.f ? names[i].substring (0, 3) : names[i];
        if (on) { g.setColour (col::teal); g.fillRoundedRectangle (r, 2.f); g.setFont (vt (fh)); g.setColour (Colour (0xff021210)); g.drawText (label.toUpperCase(), r, Justification::centred, false); }
        else { g.setColour (col::teal.withAlpha (0.35f)); g.drawRoundedRectangle (r, 2.f, 1.f); glowText (g, label.toUpperCase(), r, vt (fh), col::teal, Justification::centred); }
    }
}

void ChoiceChips::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < names.size(); ++i)
        if (cell (i).expanded (2.f, 1.5f).contains (e.position)) { att.setValueAsCompleteGesture ((float) i); return; }
}

// =================================================================== LitKey
LitKey::LitKey (AudioProcessorValueTreeState& st, const String& id, const String& lbl, Panel p,
                std::function<void (const String&)> tipFn, const String& t)
    : param (st.getParameter (id)), label (lbl.toUpperCase()), tip (t), panel (p),
      att (*param, [this] (float v) { on = v > 0.5f; repaint(); }), onTip (std::move (tipFn))
{
    att.sendInitialUpdate();
}

void LitKey::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const float ks = jmin (48.f, r.getHeight() - 22.f);
    auto key = r.removeFromTop (r.getHeight() - 18.f).withSizeKeepingCentre (ks, ks);
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (key.translated (3, 6), 6.f);
    g.setGradientFill (ColourGradient (Colour (0xff8a8c8f), key.getX(), key.getY(), Colour (0xff1b1c1d), key.getX(), key.getBottom(), false));
    g.fillRoundedRectangle (key, 6.f);
    auto lens = key.reduced (key.getWidth() * 0.19f);
    if (on)
    {
        g.setColour (Colour (0xfffff3d2).withAlpha (0.35f)); g.fillRoundedRectangle (lens.expanded (6.f), 6.f);
        g.setGradientFill (ColourGradient (Colours::white, lens.getCentreX(), lens.getCentreY(), Colour (0xffd8c290), lens.getX(), lens.getY(), true));
    }
    else g.setGradientFill (ColourGradient (Colour (0xff46474a), lens.getX(), lens.getY(), Colour (0xff141516), lens.getRight(), lens.getBottom(), false));
    g.fillRoundedRectangle (lens, 3.f);
    g.setColour (legendFor (panel));
    g.setFont (jost (11.f).withExtraKerningFactor (0.16f));
    g.drawText (label, r, Justification::centred, false);
}

void LitKey::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.f : 1.f); }

// =================================================================== VU
void Vu::timerCallback()
{
    const float db = Decibels::gainToDecibels (source.load(), -40.f);
    const float target = jlimit (0.f, 1.f, (db + 26.f) / 29.f);   // -26 .. +3
    needle += (target - needle) * 0.25f;
    repaint();
}

void Vu::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colour (0xff111111)); g.fillRoundedRectangle (r, 4.f);
    auto face = r.reduced (6.f);
    g.setGradientFill (ColourGradient (Colour (0xfff7e9c4), face.getCentreX(), face.getY(), Colour (0xffe3cf9c), face.getCentreX(), face.getBottom(), false));
    g.fillRoundedRectangle (face, 2.f);
    const Point<float> pivot (face.getCentreX(), face.getBottom() + face.getHeight() * 0.55f);
    const float R = face.getHeight() * 1.2f;
    const float a0 = -0.75f, a1 = 0.75f;
    for (int i = 0; i <= 10; ++i)
    {
        const float a = a0 + (a1 - a0) * (float) i / 10.f;
        g.setColour (i >= 8 ? Colour (0xffc0281b) : col::ink);
        g.drawLine (Line<float> (pivot.getPointOnCircumference (R - 8, a), pivot.getPointOnCircumference (R - (i % 5 == 0 ? 18.f : 13.f), a)), 1.5f);
    }
    g.setColour (col::ink); g.setFont (jost (10.f, true));
    g.drawText ("VU", face.withTrimmedTop (face.getHeight() * 0.55f), Justification::centredTop, false);
    g.saveState(); g.reduceClipRegion (face.toNearestInt());
    const float a = a0 + (a1 - a0) * needle;
    g.setColour (Colour (0xff1a1a1a));
    g.drawLine (Line<float> (pivot, pivot.getPointOnCircumference (R - 4, a)), 1.6f);
    g.restoreState();
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.25f), face.getX(), face.getY(), Colours::transparentWhite, face.getX(), face.getCentreY(), false));
    g.fillRoundedRectangle (face, 2.f);
}

// =================================================================== 7-segment
static int segMask (juce_wchar ch)
{
    // bits: a b c d e f g
    switch (CharacterFunctions::toLowerCase (ch))
    {
        case '0': return 0b1111110; case 'o': return 0b0011101;
        case '1': return 0b0110000; case '2': return 0b1101101; case '3': return 0b1111001; case '4': return 0b0110011;
        case '5': case 's': return 0b1011011; case '6': return 0b1011111; case '7': return 0b1110000; case '8': return 0b1111111;
        case '9': return 0b1111011; case 'a': return 0b1110111; case 'b': return 0b0011111; case 'c': return 0b1001110;
        case 'd': return 0b0111101; case 'e': return 0b1001111; case 'f': return 0b1000111; case 'h': return 0b0110111;
        case 'l': return 0b0001110; case 'p': return 0b1100111; case 'r': return 0b0000101; case 't': return 0b0001111;
        case 'u': return 0b0111110; case 'n': return 0b0010101; case '-': return 0b0000001;
        default: return 0;
    }
}

void SevenSeg::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0b0605)); g.fillRoundedRectangle (r, 4.f);
    g.setColour (Colour (0xff3a3a3a)); g.drawRoundedRectangle (r.reduced (0.5f), 4.f, 1.f);
    const int n = 6;
    const float dh = r.getHeight() * 0.62f, dw = dh * 0.55f, gap = dw * 0.45f;
    float x = r.getCentreX() - (n * dw + (n - 1) * gap) * 0.5f;
    const float y = r.getCentreY() - dh * 0.5f, t = dw * 0.16f;
    for (int i = 0; i < n; ++i, x += dw + gap)
    {
        const int m = segMask (i < text.length() ? text[i] : ' ');
        const Rectangle<float> seg[7] = {
            { x + t, y, dw - 2 * t, t }, { x + dw - t, y + t, t, dh * 0.5f - 1.5f * t }, { x + dw - t, y + dh * 0.5f + 0.5f * t, t, dh * 0.5f - 1.5f * t },
            { x + t, y + dh - t, dw - 2 * t, t }, { x, y + dh * 0.5f + 0.5f * t, t, dh * 0.5f - 1.5f * t }, { x, y + t, t, dh * 0.5f - 1.5f * t },
            { x + t, y + dh * 0.5f - t * 0.5f, dw - 2 * t, t } };
        for (int s = 0; s < 7; ++s)
        {
            const bool on = (m >> (6 - s)) & 1;
            if (on) { g.setColour (col::red7.withAlpha (0.3f)); g.fillRoundedRectangle (seg[s].expanded (2.f), 2.f); }
            g.setColour (on ? col::red7 : Colour (0xff2a0c08));
            g.fillRoundedRectangle (seg[s], t * 0.4f);
        }
    }
}

// =================================================================== VFD line
void VfdLine::restart()
{
    const auto s = (text.isNotEmpty() ? text : dflt).toUpperCase();
    overflow = GlyphArrangement::getStringWidth (vt (20.f), s) - ((float) getWidth() - 24.f);
    offset = 0.f; hold = 45;
    if (overflow > 0.f) startTimerHz (30); else stopTimer();
    repaint();
}

void VfdLine::timerCallback()
{
    if (hold > 0) { --hold; return; }
    if (offset >= overflow) { offset = 0.f; hold = 45; repaint(); return; }   // after the end pause: back to start
    offset = jmin (overflow, offset + 1.3f);
    if (offset >= overflow) hold = 60;                                        // pause at the end
    repaint();
}

void VfdLine::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    paintVfd (g, r);
    auto inner = r.reduced (12.f, 0.f);
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (inner.toNearestInt());
    const float x = jlimit (0.f, jmax (0.f, overflow), offset);
    glowText (g, (text.isNotEmpty() ? text : dflt).toUpperCase(), inner.withTrimmedLeft (-x).withWidth (inner.getWidth() + jmax (0.f, overflow) + 40.f),
              vt (20.f), col::teal, Justification::centredLeft);
}

// =================================================================== Step editor
StepEditor::StepEditor (AudioProcessorValueTreeState& st, const String& pre, std::atomic<int>& ph)
    : state (st), prefix (pre), playhead (ph)
{
    startTimerHz (30);
}

void StepEditor::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    paintVfd (g, r);
    auto inner = r.reduced (10.f, 8.f);
    const float w = inner.getWidth() / GateModule::numSteps;
    const int ph = playhead.load();
    for (int i = 0; i < GateModule::numSteps; ++i)
    {
        auto cell = Rectangle<float> (inner.getX() + i * w, inner.getY(), w, inner.getHeight()).reduced (i % 4 == 0 ? 3.f : 2.f, 0.f);
        const float v = state.getRawParameterValue (prefix + "st" + String (i + 1))->load();
        g.setColour (col::teal.withAlpha (i == ph ? 0.18f : 0.05f)); g.fillRect (cell);
        g.setColour (col::teal.withAlpha (i == ph ? 0.8f : 0.2f)); g.drawRect (cell, 1.f);
        if (v > 0.001f)
        {
            auto bar = cell.reduced (2.f).removeFromBottom ((cell.getHeight() - 4.f) * v);
            g.setColour (col::teal.withAlpha (0.3f)); g.fillRect (bar.expanded (2.f));
            g.setColour (i == ph ? Colour (0xffe8fffb) : col::teal); g.fillRect (bar);
        }
    }
}

void StepEditor::setFromMouse (Point<float> pos)
{
    auto inner = getLocalBounds().toFloat().reduced (10.f, 8.f);
    const int i = jlimit (0, GateModule::numSteps - 1, (int) ((pos.x - inner.getX()) / (inner.getWidth() / GateModule::numSteps)));
    float v = jlimit (0.f, 1.f, (inner.getBottom() - pos.y) / inner.getHeight());
    if (v < 0.08f) v = 0.f;
    if (auto* p = state.getParameter (prefix + "st" + String (i + 1)))
    {
        p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture();
    }
    repaint();
}

void StepEditor::mouseDown (const MouseEvent& e) { setFromMouse (e.position); }
void StepEditor::mouseDrag (const MouseEvent& e) { setFromMouse (e.position); }

void StepEditor::loadPattern (int idx)
{
    for (int i = 0; i < GateModule::numSteps; ++i)
        if (auto* p = state.getParameter (prefix + "st" + String (i + 1)))
        {
            p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (GateModule::patterns[idx][i])); p->endChangeGesture();
        }
    repaint();
}

// =================================================================== Pan scope
void PanScope::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    paintVfd (g, r);
    auto in = r.reduced (16.f, 10.f);
    const float cy = in.getCentreY();
    g.setColour (col::teal.withAlpha (0.25f));
    g.drawHorizontalLine ((int) cy, in.getX(), in.getRight());
    for (int i = 0; i <= 8; ++i)
    {
        const float x = in.getX() + in.getWidth() * i / 8.f;
        g.drawVerticalLine ((int) x, cy - (i % 4 == 0 ? 8.f : 4.f), cy + (i % 4 == 0 ? 8.f : 4.f));
    }
    glowText (g, "L", in.withWidth (20), vt (20.f), col::teal.withAlpha (0.7f), Justification::centredLeft);
    glowText (g, "R", in.withTrimmedLeft (in.getWidth() - 20), vt (20.f), col::teal.withAlpha (0.7f), Justification::centredRight);
    for (size_t i = trail.size(); i-- > 0;)
    {
        const float x = in.getX() + 24.f + (in.getWidth() - 48.f) * (trail[i] + 1.f) * 0.5f;
        const float a = 1.f - (float) i / (float) trail.size();
        const float d = i == 0 ? 16.f : 10.f * a;
        g.setColour ((i == 0 ? col::amber : col::teal).withAlpha (i == 0 ? 1.f : 0.35f * a));
        g.fillEllipse (Rectangle<float> (d, d).withCentre ({ x, cy }));
    }
}

// =================================================================== Filter scope
Path FilterScope::curve (Rectangle<float> r, float fc, int mode, float reso) const
{
    Path p;
    const int order = (mode % 2 == 0) ? 2 : 4;
    const int kind = mode / 2;   // 0 LP 1 BP 2 HP
    for (int i = 0; i <= 120; ++i)
    {
        const float f = 20.f * std::pow (1000.f, (float) i / 120.f);
        const float x = f / jmax (20.f, fc);
        float mag;
        if (kind == 0)      mag = 1.f / std::sqrt (1.f + std::pow (x, (float) order));
        else if (kind == 2) mag = 1.f / std::sqrt (1.f + std::pow (1.f / x, (float) order));
        else                mag = 1.f / std::sqrt (1.f + std::pow (std::abs (x - 1.f / x) * 1.5f, (float) order * 0.5f));
        const float lx = std::log2 (x);
        mag *= 1.f + reso * reso * 5.f * std::exp (-lx * lx * 18.f);
        const float db = jlimit (-36.f, 18.f, Decibels::gainToDecibels (mag));
        const float px = r.getX() + r.getWidth() * (float) i / 120.f;
        const float py = jmap (db, 18.f, -36.f, r.getY(), r.getBottom());
        if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
    }
    return p;
}

void FilterScope::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    paintVfd (g, r);
    auto in = r.reduced (10.f, 8.f);
    g.setColour (col::teal.withAlpha (0.15f));
    for (float f : { 100.f, 1000.f, 10000.f })
        g.drawVerticalLine ((int) (in.getX() + in.getWidth() * std::log (f / 20.f) / std::log (1000.f)), in.getY(), in.getBottom());
    g.drawHorizontalLine ((int) jmap (0.f, 18.f, -36.f, in.getY(), in.getBottom()), in.getX(), in.getRight());
    const float rs = resonance.load();
    if (cutB.load() > 0.f)
    {
        auto pb = curve (in, cutB.load(), modeB.load(), rs);
        g.setColour (Colour (0xffff5a44).withAlpha (0.3f)); g.strokePath (pb, PathStrokeType (5.f));
        g.setColour (Colour (0xffff5a44)); g.strokePath (pb, PathStrokeType (2.f));
    }
    auto pa = curve (in, cutA.load(), modeA.load(), rs);
    g.setColour (Colour (0xffeef4f7).withAlpha (0.3f)); g.strokePath (pa, PathStrokeType (5.f));
    g.setColour (Colour (0xffeef4f7)); g.strokePath (pa, PathStrokeType (2.f));
    const float hz = cutA.load();
    glowText (g, (hz >= 1000.f ? String (hz / 1000.f, 1) + "K" : String (roundToInt (hz))) + " HZ", in.removeFromTop (18), vt (18.f), col::teal, Justification::topRight);
}
} // namespace detec::ui
