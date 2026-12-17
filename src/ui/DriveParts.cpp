#include "DriveParts.h"

namespace detec::ui
{
using namespace juce;

static const Colour hot { 0xffff5a3c };

// =================================================================== BezelKey
BezelKey::BezelKey (AudioProcessorValueTreeState& st, const String& id, const String& lbl, Tip t, const String& tp)
    : label (lbl), tip (tp), att (*st.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }), onTip (std::move (t))
{
    att.sendInitialUpdate();
}

void BezelKey::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto key = r.removeFromTop (r.getHeight() - 22.f).withSizeKeepingCentre (44.f, 40.f);
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (key.translated (2, 5), 5.f);
    g.setGradientFill (ColourGradient (Colour (0xff5c5f63), key.getX(), key.getY(), Colour (0xff141516), key.getX(), key.getBottom(), false));
    g.fillRoundedRectangle (key, 5.f);
    g.setColour (Colours::white.withAlpha (0.25f)); g.drawHorizontalLine ((int) key.getY() + 1, key.getX() + 4, key.getRight() - 4);
    auto lens = key.reduced (8.f, 7.f);
    if (on)
    {
        g.setColour (Colour (0xffffe9b8).withAlpha (0.28f)); g.fillRoundedRectangle (lens.expanded (5.f), 5.f);
        ColourGradient lit (Colour (0xfffffaf0), lens.getCentreX(), lens.getCentreY(), Colour (0xffd9b86c), lens.getX(), lens.getY(), true);
        g.setGradientFill (lit);
    }
    else g.setGradientFill (ColourGradient (Colour (0xff3a3b3e), lens.getX(), lens.getY(), Colour (0xff0f1011), lens.getRight(), lens.getBottom(), false));
    g.fillRoundedRectangle (lens, 2.f);
    g.setColour (Colours::black.withAlpha (0.6f)); g.drawRoundedRectangle (lens, 2.f, 1.f);
    g.setColour (col::cream);
    g.setFont (jost (10.f, true).withExtraKerningFactor (0.14f));
    g.drawText (label, r, Justification::centredBottom, false);
}

// =================================================================== Lever
Lever::Lever (AudioProcessorValueTreeState& st, const String& id, Tip t, const String& tp)
    : tip (tp), att (*st.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }), onTip (std::move (t))
{
    att.sendInitialUpdate();
}

void Lever::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto area = r.removeFromTop (r.getHeight() - 22.f);
    const auto c = area.getCentre();
    // hex nut + washer
    g.setGradientFill (ColourGradient (Colour (0xffe9e9e6), c.x - 10, c.y - 10, Colour (0xff6d6c68), c.x + 10, c.y + 10, false));
    Path nut; nut.addPolygon (c, 6, 13.f, MathConstants<float>::pi / 6.f);
    g.fillPath (nut);
    g.setColour (Colour (0xff2a2a2a)); g.fillEllipse (Rectangle<float> (12, 12).withCentre (c));
    // bat handle
    const float dir = on ? -1.f : 1.f;
    const auto tipPt = c.translated (0, dir * 24.f);
    Path bat;
    bat.startNewSubPath (c.translated (-3.f, 0)); bat.lineTo (tipPt.translated (-4.5f, 0));
    bat.lineTo (tipPt.translated (4.5f, 0)); bat.lineTo (c.translated (3.f, 0)); bat.closeSubPath();
    g.setColour (Colours::black.withAlpha (0.4f)); g.fillPath (bat, AffineTransform::translation (3, 4));
    g.setGradientFill (ColourGradient (Colour (0xfff7f7f5), tipPt.x - 4, tipPt.y, Colour (0xff8e8d88), tipPt.x + 4, tipPt.y, false));
    g.fillPath (bat);
    g.fillEllipse (Rectangle<float> (10.f, 10.f).withCentre (tipPt));
    g.setColour (Colours::white); g.fillEllipse (Rectangle<float> (3.f, 3.f).withCentre (tipPt.translated (-1.5f, -1.5f)));
    g.setColour (col::cream);
    g.setFont (jost (10.f, true).withExtraKerningFactor (0.14f));
    g.drawText ("IN / OUT", r, Justification::centredBottom, false);
}

// =================================================================== ChickenHead
ChickenHead::ChickenHead (AudioProcessorValueTreeState& st, const String& id, Tip t, const String& tp)
    : names (dynamic_cast<AudioParameterChoice*> (st.getParameter (id))->choices), tip (tp),
      att (*st.getParameter (id), [this] (float v) { current = (int) v; repaint(); }), onTip (std::move (t))
{
    att.sendInitialUpdate();
}

Point<float> ChickenHead::knobCentre() const { return { getWidth() * 0.5f, getHeight() * 0.56f }; }

float ChickenHead::angleFor (int i) const
{
    const float span = MathConstants<float>::pi * 1.4f;   // ~250 degrees
    return -span * 0.5f + span * (float) i / (float) jmax (1, names.size() - 1);
}

void ChickenHead::paint (Graphics& g)
{
    const auto c = knobCentre();
    const float R = jmin (getWidth() * 0.18f, getHeight() * 0.3f);
    // labels + dots
    for (int i = 0; i < names.size(); ++i)
    {
        const float a = angleFor (i);
        const auto dot = c.getPointOnCircumference (R + 10.f, a);
        g.setColour (i == current ? hot : col::cream.withAlpha (0.9f));
        g.fillEllipse (Rectangle<float> (4.f, 4.f).withCentre (dot));
        const auto lp = c.getPointOnCircumference (R + 30.f, a);
        g.setFont (jost (10.f, true).withExtraKerningFactor (0.1f));
        const auto txt = names[i].toUpperCase();
        const float w = (float) GlyphArrangement::getStringWidth (g.getCurrentFont(), txt) * 1.25f + 14.f;
        Rectangle<float> box (w, 14.f);
        box.setCentre (lp);
        if (std::sin (a) > 0.35f) box.setX (lp.x - 6.f);          // right side: left aligned
        else if (std::sin (a) < -0.35f) box.setRight (lp.x + 6.f); // left side: right aligned
        g.drawText (txt, box, Justification::centred, false);
    }
    // base
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillEllipse (Rectangle<float> (R * 2, R * 2).withCentre (c.translated (2, 5)));
    g.setGradientFill (ColourGradient (Colour (0xff2c2c2c), c.x, c.y - R, Colour (0xff080808), c.x, c.y + R, false));
    g.fillEllipse (Rectangle<float> (R * 2, R * 2).withCentre (c));
    // chickenhead pointer
    const float a = angleFor (current);
    Path p;
    p.addRoundedRectangle (-R * 0.22f, -R * 1.12f, R * 0.44f, R * 1.7f, R * 0.22f);
    p.addEllipse (-R * 0.42f, -R * 0.05f, R * 0.84f, R * 0.84f);
    const auto tf = AffineTransform::rotation (a).translated (c);
    g.setColour (Colours::black.withAlpha (0.45f)); g.fillPath (p, tf.translated (2, 4));
    g.setGradientFill (ColourGradient (Colour (0xfffaf7ee), c.x - R, c.y - R, Colour (0xffb7b2a3), c.x + R, c.y + R, false));
    g.fillPath (p, tf);
    g.setColour (Colour (0xff1b1b1b));
    g.drawLine (Line<float> (c.getPointOnCircumference (R * 0.2f, a), c.getPointOnCircumference (R * 1.05f, a)), 2.f);
}

void ChickenHead::mouseDown (const MouseEvent& e)
{
    dragStart = current;
    // click near a label selects it
    const auto c = knobCentre();
    const float R = jmin (getWidth() * 0.18f, getHeight() * 0.3f);
    if (e.position.getDistanceFrom (c) > R * 1.2f)
    {
        int best = 0; float bd = 1e9f;
        for (int i = 0; i < names.size(); ++i)
        {
            const float d = e.position.getDistanceFrom (c.getPointOnCircumference (R + 30.f, angleFor (i)));
            if (d < bd) { bd = d; best = i; }
        }
        att.setValueAsCompleteGesture ((float) best);
    }
}

void ChickenHead::mouseDrag (const MouseEvent& e)
{
    const int steps = (int) ((e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / 18);
    const int v = jlimit (0, names.size() - 1, dragStart + steps);
    if (v != current) att.setValueAsCompleteGesture ((float) v);
}

// =================================================================== VU
float VuMeter::fracFor (float db)
{
    static const float dbs[] = { -20, -10, -7, -5, -3, -1, 0, 1, 2, 3 };
    static const float fr[] = { 0, .2f, .31f, .41f, .53f, .67f, .74f, .81f, .9f, 1 };
    if (db <= dbs[0]) return 0;
    for (int i = 1; i < 10; ++i)
        if (db <= dbs[i]) return fr[i - 1] + (fr[i] - fr[i - 1]) * (db - dbs[i - 1]) / (dbs[i] - dbs[i - 1]);
    return 1;
}

void VuMeter::timerCallback()
{
    const float db = Decibels::gainToDecibels (source.load(), -60.f) + 6.f;   // 0 VU = -6 dBFS peak
    needleDb += (db - needleDb) * (db > needleDb ? 0.35f : 0.12f);
    repaint();
}

void VuMeter::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0d0d0d)); g.fillRoundedRectangle (r, 5.f);
    g.setColour (Colour (0xff3c3c3c)); g.drawRoundedRectangle (r.reduced (0.5f), 5.f, 1.f);
    auto face = r.reduced (8.f);
    g.setGradientFill (ColourGradient (Colour (0xfffbefd0), face.getCentreX(), face.getY(), Colour (0xffe8d3a0), face.getCentreX(), face.getBottom(), false));
    g.fillRoundedRectangle (face, 2.f);
    g.saveState(); g.reduceClipRegion (face.toNearestInt());
    const Point<float> pivot (face.getCentreX(), face.getBottom() + face.getHeight() * 0.62f);
    const float R = face.getHeight() * 1.32f;
    const float a0 = -0.82f, a1 = 0.82f;
    auto angle = [&] (float db) { return a0 + (a1 - a0) * fracFor (db); };
    // arcs
    Path arc; arc.addCentredArc (pivot.x, pivot.y, R - 14, R - 14, 0, angle (-20), angle (0), true);
    g.setColour (col::ink); g.strokePath (arc, PathStrokeType (1.2f));
    Path red; red.addCentredArc (pivot.x, pivot.y, R - 14, R - 14, 0, angle (0), angle (3), true);
    g.setColour (Colour (0xffc0281b)); g.strokePath (red, PathStrokeType (3.f));
    const float marks[] = { -20, -10, -7, -5, -3, -1, 0, 1, 2, 3 };
    g.setFont (jost (10.f, true));
    for (auto m : marks)
    {
        const float a = angle (m);
        g.setColour (m > 0 ? Colour (0xffc0281b) : col::ink);
        g.drawLine (Line<float> (pivot.getPointOnCircumference (R - 14, a), pivot.getPointOnCircumference (R - 22, a)), 1.4f);
        const auto tp = pivot.getPointOnCircumference (R - 4, a);
        g.drawText ((m > 0 ? "+" : "") + String ((int) m), Rectangle<float> (26, 12).withCentre (tp), Justification::centred, false);
    }
    for (float m = -20; m < 3; m += 1)
        if (m > -10) g.drawLine (Line<float> (pivot.getPointOnCircumference (R - 14, angle (m)), pivot.getPointOnCircumference (R - 18, angle (m))), 0.8f);
    g.setColour (col::ink); g.setFont (jost (15.f, true));
    g.drawText ("VU", face.withTrimmedTop (face.getHeight() * 0.5f), Justification::centred, false);
    // needle
    const float a = angle (jlimit (-22.f, 3.5f, needleDb));
    g.setColour (Colours::black.withAlpha (0.18f));
    g.drawLine (Line<float> (pivot.translated (3, 3), pivot.getPointOnCircumference (R - 8, a).translated (3, 3)), 1.6f);
    g.setColour (Colour (0xff151515));
    g.drawLine (Line<float> (pivot, pivot.getPointOnCircumference (R - 8, a)), 1.6f);
    g.restoreState();
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.3f), face.getX(), face.getY(), Colours::transparentWhite, face.getX(), face.getCentreY(), false));
    g.fillRoundedRectangle (face, 2.f);
    g.setColour (Colours::black.withAlpha (0.35f)); g.drawRoundedRectangle (face, 2.f, 1.5f);
}

// =================================================================== 7-segment panel
static int segMask7 (juce_wchar ch)
{
    switch (ch)
    {
        case '0': case 'O': return 0b1111110; case '1': case 'I': return 0b0110000; case '2': case 'Z': return 0b1101101;
        case '3': return 0b1111001; case '4': return 0b0110011; case '5': case 'S': case 's': return 0b1011011;
        case '6': return 0b1011111; case '7': return 0b1110000; case '8': case 'B': return 0b1111111; case '9': return 0b1111011;
        case 'A': case 'a': return 0b1110111; case 'b': return 0b0011111; case 'C': return 0b1001110; case 'c': return 0b0001101;
        case 'd': case 'D': return 0b0111101; case 'E': case 'e': return 0b1001111; case 'F': case 'f': return 0b1000111;
        case 'G': case 'g': return 0b1011110; case 'H': return 0b0110111; case 'h': return 0b0010111; case 'i': return 0b0010000;
        case 'J': case 'j': return 0b0111000; case 'L': case 'l': return 0b0001110; case 'n': case 'N': return 0b0010101;
        case 'o': return 0b0011101; case 'P': case 'p': return 0b1100111; case 'q': return 0b1110011; case 'r': case 'R': return 0b0000101;
        case 't': case 'T': return 0b0001111; case 'U': return 0b0111110; case 'u': case 'v': return 0b0011100;
        case 'y': case 'Y': return 0b0111011; case 'K': case 'k': return 0b0110111; case 'M': case 'm': return 0b1110110;
        case '-': return 0b0000001; case '_': return 0b0001000;
        default: return 0;
    }
}

void SegPanel::drawDigits (Graphics& g, Rectangle<float> r, const String& text, int cells)
{
    // parse into cells, '.' lights the decimal point of the previous cell
    std::vector<std::pair<int, bool>> cl;
    for (auto ch : text)
    {
        if (ch == '.' && ! cl.empty()) { cl.back().second = true; continue; }
        cl.push_back ({ segMask7 (ch), false });
    }
    while ((int) cl.size() < cells) cl.push_back ({ 0, false });
    const float dw = jmin (r.getHeight() * 0.46f, r.getWidth() / ((float) cells * 1.35f));
    const float dh = dw / 0.46f;
    r = r.withSizeKeepingCentre (r.getWidth(), dh);
    const float gap = (r.getWidth() - dw * cells) / (float) jmax (1, cells - 1);
    const float t = dw * 0.17f, sk = dh * 0.08f;   // thickness, italic skew
    for (int i = 0; i < cells; ++i)
    {
        const float x = r.getX() + i * (dw + gap), y = r.getY();
        const int m = cl[(size_t) i].first;
        const Rectangle<float> seg[7] = {
            { x + t, y, dw - 2 * t, t }, { x + dw - t, y + t, t, dh * 0.5f - 1.5f * t }, { x + dw - t, y + dh * 0.5f + 0.5f * t, t, dh * 0.5f - 1.5f * t },
            { x + t, y + dh - t, dw - 2 * t, t }, { x, y + dh * 0.5f + 0.5f * t, t, dh * 0.5f - 1.5f * t }, { x, y + t, t, dh * 0.5f - 1.5f * t },
            { x + t, y + dh * 0.5f - t * 0.5f, dw - 2 * t, t } };
        for (int s = 0; s < 8; ++s)
        {
            const bool on = s < 7 ? ((m >> (6 - s)) & 1) : cl[(size_t) i].second;
            auto rr = s < 7 ? seg[s] : Rectangle<float> (t * 1.1f, t * 1.1f).withPosition (x + dw + gap * 0.25f, y + dh - t * 1.1f);
            Path p; p.addRoundedRectangle (rr, t * 0.45f);
            const auto tf = AffineTransform::shear (-sk / dh, 0).translated (sk * (y + dh) / dh, 0);
            if (on) { g.setColour (col::red7.withAlpha (0.28f)); g.fillPath (p, tf.followedBy (AffineTransform::scale (1.f, 1.f))); g.setColour (col::red7.withAlpha (0.18f)); g.strokePath (p, PathStrokeType (4.f), tf); }
            g.setColour (on ? Colour (0xffff4a28) : Colour (0xff1e0805));
            g.fillPath (p, tf);
        }
    }
}

void SegPanel::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0c0c0c)); g.fillRoundedRectangle (r, 6.f);
    g.setColour (Colour (0xff3c3c3c)); g.drawRoundedRectangle (r.reduced (0.5f), 6.f, 1.f);
    auto glass = r.reduced (8.f);
    g.setGradientFill (ColourGradient (Colour (0xff2a0705), glass.getCentreX(), glass.getCentreY(), Colour (0xff0c0201), glass.getX(), glass.getY(), true));
    g.fillRoundedRectangle (glass, 3.f);
    const float split = glass.getX() + glass.getWidth() * 0.62f;
    g.setColour (Colour (0xff5a1a12)); g.drawVerticalLine ((int) split, glass.getY() + 6, glass.getBottom() - 6);
    g.setColour (Colour (0xffd0806e).withAlpha (0.7f));
    g.setFont (jost (8.f, true).withExtraKerningFactor (0.3f));
    auto lb = Rectangle<float> (glass.getX(), glass.getY() + 3, split - glass.getX(), 10);
    g.drawText ("RACK PRESET", lb, Justification::centred, false);
    g.drawText ("VALUE", lb.withX (split).withWidth (glass.getRight() - split), Justification::centred, false);
    const float dh = glass.getHeight() - 28.f;
    drawDigits (g, Rectangle<float> (glass.getX() + 16, glass.getY() + 16, split - glass.getX() - 32, dh), left, 8);
    drawDigits (g, Rectangle<float> (split + 16, glass.getY() + 16, glass.getRight() - split - 32, dh), right, 5);
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.08f), glass.getX(), glass.getY(), Colours::transparentWhite, glass.getX(), glass.getCentreY(), false));
    g.fillRoundedRectangle (glass, 3.f);
}

// =================================================================== VfdField / VfdChip
VfdField::VfdField (AudioProcessorValueTreeState& st, const String& id, Tip t, const String& tp)
    : tip (tp), param (st.getParameter (id)), att (*param, [this] (float v) { value = v; repaint(); }), onTip (std::move (t))
{
    att.sendInitialUpdate();
    setMouseCursor (MouseCursor::UpDownResizeCursor);
}

void VfdField::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (col::teal.withAlpha (0.35f)); g.drawRoundedRectangle (r.reduced (0.5f), 2.f, 1.f);
    const float frac = (value - param->getNormalisableRange().start) / param->getNormalisableRange().getRange().getLength();
    g.setColour (col::teal.withAlpha (0.18f)); g.fillRect (r.reduced (2.f).withWidth ((r.getWidth() - 4.f) * frac));
    glowText (g, name + " " + String (roundToInt (frac * 100.f)), r.reduced (6.f, 0.f), vt (18.f), col::teal, Justification::centred);
}

void VfdField::mouseDown (const MouseEvent&) { startValue = value; att.beginGesture(); }
void VfdField::mouseDrag (const MouseEvent& e)
{
    const auto& rng = param->getNormalisableRange();
    att.setValueAsPartOfGesture (jlimit (rng.start, rng.end, startValue - (float) e.getDistanceFromDragStartY() / 150.f * rng.getRange().getLength()));
}
void VfdField::mouseDoubleClick (const MouseEvent&) { att.setValueAsCompleteGesture (param->convertFrom0to1 (param->getDefaultValue())); }

VfdChip::VfdChip (AudioProcessorValueTreeState& st, const String& id, const String& lbl, Tip t, const String& tp)
    : label (lbl), tip (tp), att (*st.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }), onTip (std::move (t))
{
    att.sendInitialUpdate();
}

void VfdChip::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    if (on) { g.setColour (col::teal); g.fillRoundedRectangle (r, 2.f); g.setFont (vt (18.f)); g.setColour (Colour (0xff021210)); g.drawText (label, r, Justification::centred, false); }
    else { g.setColour (col::teal.withAlpha (0.4f)); g.drawRoundedRectangle (r, 2.f, 1.f); glowText (g, label, r, vt (18.f), col::teal, Justification::centred); }
}

// =================================================================== RubberKey
void RubberKey::paintButton (Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (2.f);
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (r.translated (0, down ? 1.f : 3.f), 5.f);
    g.setGradientFill (ColourGradient (Colour (over ? 0xff4a4a4a : 0xff3a3a3a), r.getX(), r.getY(), Colour (0xff1a1a1a), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r.translated (0, down ? 1.f : 0.f), 5.f);
    const auto c = r.getCentre().translated (0, down ? 1.f : 0.f);
    Path tri;
    const float s = 5.f, d = right ? 1.f : -1.f;
    tri.addTriangle (c.x - s * 0.7f * d, c.y - s, c.x - s * 0.7f * d, c.y + s, c.x + s * 0.9f * d, c.y);
    g.setColour (col::cream.withAlpha (0.85f)); g.fillPath (tri);
}
} // namespace detec::ui
