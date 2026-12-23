#include "Patch.h"

namespace detec
{
using namespace juce;
using namespace ui;

static Path cablePath (Point<float> a, Point<float> b)
{
    Path p;
    p.startNewSubPath (a);
    const float dx = jmax (60.f, std::abs (b.x - a.x) * 0.5f);
    const float sag = 30.f + std::abs (b.x - a.x) * 0.08f;
    p.cubicTo (a.translated (dx, sag), b.translated (-dx, sag), b);
    return p;
}

static void drawJack (Graphics& g, Point<float> c, Colour ring, bool hot)
{
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillEllipse (Rectangle<float> (20.f, 20.f).withCentre (c.translated (1, 2)));
    g.setGradientFill (ColourGradient (Colour (0xffd9d9d6), c.x - 6, c.y - 6, Colour (0xff6e6d69), c.x + 6, c.y + 6, false));
    g.fillEllipse (Rectangle<float> (18.f, 18.f).withCentre (c));
    g.setColour (Colour (0xff0b0b0b)); g.fillEllipse (Rectangle<float> (9.f, 9.f).withCentre (c));
    g.setColour (ring.withAlpha (hot ? 1.f : 0.6f)); g.drawEllipse (Rectangle<float> (22.f, 22.f).withCentre (c), hot ? 2.f : 1.f);
}

// =================================================================== graph canvas
class PatchCanvas : public Component, private Timer
{
public:
    PatchCanvas (PatchProcessor& p, std::function<void (int)> onSelect) : proc (p), select (std::move (onSelect))
    {
        for (int k = 0; k < PatchProcessor::numNodes; ++k)
        {
            auto* cb = pickers.add (new ComboBox());
            cb->addItem ("EMPTY", 1);
            for (auto& t : moduleTypes()) cb->addItem (t.name.toUpperCase(), cb->getNumItems() + 1);
            addAndMakeVisible (cb);
            atts.add (new AudioProcessorValueTreeState::ComboBoxAttachment (p.state, "n" + String (k + 1) + "_type", *cb));
            addAndMakeVisible (keys.add (new LitKey (p.state, "n" + String (k + 1) + "_on", "ON", Panel::Black, nullptr, String())));
        }
        startTimerHz (20);
    }

    int selected = 0;

    Rectangle<float> tile (int k) const
    {
        auto area = getLocalBounds().toFloat().reduced (90.f, 18.f);
        const float w = area.getWidth() / 4.f, h = area.getHeight() / 2.f;
        return Rectangle<float> (area.getX() + (k % 4) * w, area.getY() + (k / 4) * h, w, h).reduced (22.f, 10.f);
    }
    Point<float> inJack (int k) const   { return k >= PatchProcessor::numNodes ? Point<float> (getWidth() - 40.f, getHeight() * 0.5f) : tile (k).getCentre().withX (tile (k).getX()); }
    Point<float> outJack (int k) const  { return k < 0 ? Point<float> (40.f, getHeight() * 0.5f) : tile (k).getCentre().withX (tile (k).getRight()); }

    void resized() override
    {
        for (int k = 0; k < PatchProcessor::numNodes; ++k)
        {
            auto t = tile (k).toNearestInt().reduced (14, 8);
            t.removeFromTop (18);
            auto row = t.removeFromTop (24);
            pickers[k]->setBounds (row.removeFromLeft (row.getWidth() - 48));
            keys[k]->setBounds (t.getRight() - 46, t.getY() - 26, 46, 64);
        }
    }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        paintPanel (g, r, Panel::Black);
        // patch-bay grid dots
        g.setColour (Colours::white.withAlpha (0.04f));
        for (float x = 10; x < r.getRight(); x += 20) for (float y = 10; y < r.getBottom(); y += 20) g.fillEllipse (x, y, 2, 2);
        g.setFont (jost (11.f, true).withExtraKerningFactor (0.3f));
        g.setColour (col::cream.withAlpha (0.7f));
        g.drawText ("IN", Rectangle<float> (20, getHeight() * 0.5f - 34, 40, 14), Justification::centred, false);
        g.drawText ("OUT", Rectangle<float> (getWidth() - 60.f, getHeight() * 0.5f - 34, 40, 14), Justification::centred, false);
        for (int k = 0; k < PatchProcessor::numNodes; ++k)
        {
            auto t = tile (k);
            const int type = proc.nodeType (k);
            const Panel pn = type > 0 ? panelFor (moduleTypes()[(size_t) type - 1].name == "Dual" ? "Dual Filter" : moduleTypes()[(size_t) type - 1].name) : Panel::Black;
            g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (t.translated (2, 5), 6.f);
            g.saveState(); g.reduceClipRegion (t.toNearestInt());
            paintPanel (g, t, pn == Panel::Black && type == 0 ? Panel::Black : pn);
            g.restoreState();
            g.setColour (k == selected ? col::teal : Colours::white.withAlpha (0.15f));
            g.drawRoundedRectangle (t, 6.f, k == selected ? 2.f : 1.f);
            g.setColour (legendFor (pn).withAlpha (0.8f));
            g.setFont (jost (11.f, true).withExtraKerningFactor (0.3f));
            g.drawText ("N" + String (k + 1), t.reduced (14.f, 8.f).removeFromTop (16.f), Justification::centredLeft, false);
            // meter
            if (type > 0)
            {
                const float m = jlimit (0.f, 1.f, proc.nodes[(size_t) k][(size_t) type - 1]->meter.load());
                auto bar = t.reduced (14.f, 0.f).removeFromBottom (12.f).withTrimmedBottom (6.f);
                g.setColour (Colours::black.withAlpha (0.5f)); g.fillRect (bar);
                g.setColour (col::teal); g.fillRect (bar.withWidth (bar.getWidth() * m));
            }
        }
        // audio cables
        auto drawCable = [&] (Point<float> a, Point<float> b2, Colour c) {
            auto p = cablePath (a, b2);
            g.setColour (Colours::black.withAlpha (0.4f)); g.strokePath (p, PathStrokeType (6.f), AffineTransform::translation (0, 3));
            g.setColour (c.withAlpha (0.35f)); g.strokePath (p, PathStrokeType (7.f));
            g.setColour (c); g.strokePath (p, PathStrokeType (3.f));
        };
        for (int d = 0; d <= PatchProcessor::numNodes; ++d)
            for (int s = -1; s < PatchProcessor::numNodes; ++s)
                if (proc.hasCable (s, d))
                {
                    const bool feedback = d < PatchProcessor::numNodes && s >= d;
                    drawCable (outJack (s), inJack (d), feedback ? col::amber : col::teal);
                }
        if (dragFrom >= -1) drawCable (outJack (dragFrom), dragPos, col::teal.brighter());
        // jacks
        drawJack (g, outJack (-1), col::teal, false);
        drawJack (g, inJack (PatchProcessor::numNodes), col::teal, false);
        for (int k = 0; k < PatchProcessor::numNodes; ++k) { drawJack (g, inJack (k), col::teal, false); drawJack (g, outJack (k), col::teal, false); }
    }

    void mouseDown (const MouseEvent& e) override
    {
        const int o = hitOut (e.position);
        if (o >= -1) { dragFrom = o; dragPos = e.position; return; }
        const int i = hitIn (e.position);
        if (i >= 0 && e.mods.isPopupMenu()) { proc.clearInputs (i); repaint(); return; }
        for (int k = 0; k < PatchProcessor::numNodes; ++k)
            if (tile (k).contains (e.position)) { selected = k; if (select) select (k); repaint(); }
    }
    void mouseDrag (const MouseEvent& e) override { if (dragFrom >= -1) { dragPos = e.position; repaint(); } }
    void mouseUp (const MouseEvent& e) override
    {
        if (dragFrom >= -1)
        {
            const int i = hitIn (e.position);
            if (i >= 0) proc.toggleCable (dragFrom, i);
            dragFrom = -2;
            repaint();
        }
    }

private:
    int hitOut (Point<float> p) const
    {
        if (p.getDistanceFrom (outJack (-1)) < 14.f) return -1;
        for (int k = 0; k < PatchProcessor::numNodes; ++k) if (p.getDistanceFrom (outJack (k)) < 14.f) return k;
        return -2;
    }
    int hitIn (Point<float> p) const
    {
        if (p.getDistanceFrom (inJack (PatchProcessor::numNodes)) < 16.f) return PatchProcessor::numNodes;
        for (int k = 0; k < PatchProcessor::numNodes; ++k) if (p.getDistanceFrom (inJack (k)) < 16.f) return k;
        return -1;
    }
    void timerCallback() override { repaint(); }

    PatchProcessor& proc;
    std::function<void (int)> select;
    OwnedArray<ComboBox> pickers;
    OwnedArray<AudioProcessorValueTreeState::ComboBoxAttachment> atts;
    OwnedArray<LitKey> keys;
    int dragFrom = -2;
    Point<float> dragPos;
};

// =================================================================== mod sources
class ModStrip : public Component, private Timer
{
public:
    ModStrip (PatchProcessor& p) : proc (p)
    {
        for (int m = 0; m < PatchProcessor::numMods; ++m)
        {
            const auto pre = "m" + String (m + 1) + "_";
            addAndMakeVisible (types.add (new ChoiceChips (p.state, pre + "type", nullptr, String())));
            for (auto id : { "rate", "shape" })
            {
                auto* cb = boxes.add (new ComboBox());
                auto* prm = dynamic_cast<AudioParameterChoice*> (p.state.getParameter (pre + id));
                cb->addItemList (prm->choices, 1);
                addAndMakeVisible (cb);
                atts.add (new AudioProcessorValueTreeState::ComboBoxAttachment (p.state, pre + id, *cb));
            }
        }
        startTimerHz (30);
    }
    std::function<void (int, Point<int>)> onDrag;   // mod index, screen position
    std::function<void (int, Point<int>)> onDrop;

    Rectangle<float> cell (int m) const { const float w = getWidth() / 4.f; return Rectangle<float> (m * w, 0, w, (float) getHeight()).reduced (8.f, 6.f); }
    Point<float> jack (int m) const { auto c = cell (m); return { c.getRight() - 24.f, c.getCentreY() + 8.f }; }

    void resized() override
    {
        for (int m = 0; m < PatchProcessor::numMods; ++m)
        {
            auto c = cell (m).toNearestInt().reduced (12, 8);
            c.removeFromTop (18);
            c.removeFromRight (44);
            types[m]->setBounds (c.removeFromTop (24));
            c.removeFromTop (6);
            auto row = c.removeFromTop (24);
            boxes[m * 2]->setBounds (row.removeFromLeft (row.getWidth() / 2 - 3));
            boxes[m * 2 + 1]->setBounds (row.withTrimmedLeft (3));
        }
    }

    void paint (Graphics& g) override
    {
        for (int m = 0; m < PatchProcessor::numMods; ++m)
        {
            auto c = cell (m);
            paintPanel (g, c, Panel::Black);
            g.setColour (Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (c, 5.f, 1.f);
            g.setColour (col::amber); g.setFont (jost (11.f, true).withExtraKerningFactor (0.3f));
            g.drawText ("MOD " + String (m + 1), c.reduced (12.f, 8.f).removeFromTop (16.f), Justification::centredLeft, false);
            // live value
            const float v = proc.modValue[(size_t) m].load();
            auto bar = c.reduced (12.f, 8.f).removeFromTop (16.f).withTrimmedLeft (70.f).withTrimmedRight (50.f).reduced (0, 5);
            g.setColour (Colours::black.withAlpha (0.6f)); g.fillRect (bar);
            const float x0 = bar.getCentreX(), x1 = bar.getCentreX() + v * bar.getWidth() * 0.5f;
            g.setColour (col::amber); g.fillRect (Rectangle<float> (jmin (x0, x1), bar.getY(), std::abs (x1 - x0) + 1.f, bar.getHeight()));
            drawJack (g, jack (m), col::amber, m == dragging);
        }
        g.setColour (col::cream.withAlpha (0.6f)); g.setFont (jost (9.f, true).withExtraKerningFactor (0.2f));
    }

    void mouseDown (const MouseEvent& e) override
    {
        for (int m = 0; m < PatchProcessor::numMods; ++m) if (e.position.getDistanceFrom (jack (m)) < 14.f) dragging = m;
    }
    void mouseDrag (const MouseEvent& e) override { if (dragging >= 0 && onDrag) onDrag (dragging, e.getScreenPosition()); }
    void mouseUp (const MouseEvent& e) override
    {
        if (dragging >= 0 && onDrop) onDrop (dragging, e.getScreenPosition());
        dragging = -1;
        repaint();
    }

private:
    void timerCallback() override { repaint(); }
    PatchProcessor& proc;
    OwnedArray<ChoiceChips> types;
    OwnedArray<ComboBox> boxes;
    OwnedArray<AudioProcessorValueTreeState::ComboBoxAttachment> atts;
    int dragging = -1;
};

// =================================================================== mod cable list
class RouteList : public Component, private Timer
{
public:
    explicit RouteList (PatchProcessor& p) : proc (p)
    {
        for (int r = 0; r < PatchProcessor::numRoutes; ++r)
        {
            auto* s = sliders.add (new Slider (Slider::LinearHorizontal, Slider::NoTextBox));
            s->setColour (Slider::trackColourId, col::amber);
            s->setColour (Slider::thumbColourId, col::cream);
            atts.add (new AudioProcessorValueTreeState::SliderAttachment (p.state, "r" + String (r + 1) + "_amt", *s));
            auto* x = removes.add (new TextButton ("X"));
            x->onClick = [this, r] { proc.removeRoute (r); refresh(); };
            addChildComponent (s); addChildComponent (x);
        }
        refresh();
        startTimerHz (4);
    }

    void refresh()
    {
        int row = 0;
        labels.clearQuick();
        for (int r = 0; r < PatchProcessor::numRoutes; ++r)
        {
            const bool on = proc.routes[(size_t) r].src.load() >= 0;
            sliders[r]->setVisible (on); removes[r]->setVisible (on);
            if (on)
            {
                const int y = 44 + row * 30;
                sliders[r]->setBounds (getWidth() - 150, y + 4, 110, 20);
                removes[r]->setBounds (getWidth() - 36, y + 2, 26, 24);
                labels.add (proc.routeLabel (r));
                rows.set (row, y);
                ++row;
            }
        }
        shown = row;
        repaint();
    }

    void resized() override { refresh(); }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        paintPanel (g, r, Panel::Black);
        g.setColour (col::amber); g.setFont (jost (11.f, true).withExtraKerningFactor (0.3f));
        g.drawText ("MOD CABLES", r.reduced (14.f, 10.f).removeFromTop (16.f), Justification::centredLeft, false);
        g.setColour (col::cream.withAlpha (0.6f)); g.setFont (jost (10.f));
        g.drawText ("DRAG FROM A MOD JACK ONTO ANY KNOB", r.reduced (14.f, 10.f).removeFromTop (16.f), Justification::centredRight, false);
        for (int i = 0; i < shown; ++i)
            glowText (g, labels[i], Rectangle<float> (12.f, (float) rows[i], (float) getWidth() - 170.f, 28.f), vt (17.f), col::amber, Justification::centredLeft);
        if (shown == 0)
            glowText (g, "NO MOD CABLES YET", r.reduced (14.f, 50.f).removeFromTop (30.f), vt (20.f), col::amber.withAlpha (0.6f), Justification::centredLeft);
    }

private:
    void timerCallback() override
    {
        int count = 0;
        for (auto& rt : proc.routes) if (rt.src.load() >= 0) ++count;
        if (count != shown) refresh();
    }
    PatchProcessor& proc;
    OwnedArray<Slider> sliders;
    OwnedArray<AudioProcessorValueTreeState::SliderAttachment> atts;
    OwnedArray<TextButton> removes;
    StringArray labels;
    Array<int> rows;
    int shown = 0;
};

// =================================================================== editor
class PatchEditor : public AudioProcessorEditor, private Timer
{
public:
    explicit PatchEditor (PatchProcessor& p)
        : AudioProcessorEditor (p), proc (p), canvas (p, [this] (int k) { showNode (k); }), mods (p), routeList (p)
    {
        setLookAndFeel (&look);
        addAndMakeVisible (canvas); addAndMakeVisible (mods); addAndMakeVisible (routeList); addAndMakeVisible (nodeView);
        nodeView.setScrollBarsShown (true, false);
        out = std::make_unique<Knob> (p.state, "patch_out", "OUT", KnobStyle::Black, Panel::Black, nullptr, String());
        mixKnob = std::make_unique<Knob> (p.state, "patch_mix", "MIX", KnobStyle::Black, Panel::Black, nullptr, String());
        addAndMakeVisible (*out); addAndMakeVisible (*mixKnob);
        for (auto* c : std::initializer_list<Component*> { &prev, &next, &presetLine }) addAndMakeVisible (c);
        prev.onClick = [this] { proc.applyPatchPreset (proc.currentPreset - 1); showPreset(); };
        next.onClick = [this] { proc.applyPatchPreset (proc.currentPreset + 1); showPreset(); };
        mods.onDrag = [this] (int m, Point<int> scr) { dragMod = m; dragPt = getLocalPoint (nullptr, scr).toFloat(); repaint(); };
        mods.onDrop = [this] (int m, Point<int> scr) { dropMod (m, scr); };
        showPreset();
        showNode (0);
        startTimerHz (10);
        setSize (1440, 890);
    }
    ~PatchEditor() override { setLookAndFeel (nullptr); }

    void paint (Graphics& g) override
    {
        g.fillAll (col::rack);
        auto head = getLocalBounds().removeFromTop (100).toFloat().reduced (12, 8);
        paintPanel (g, head, Panel::Black);
        g.setFont (jost (13.f, true).withExtraKerningFactor (0.3f));
        g.setColour (col::cream); g.drawText ("DETEC PATCH", head.reduced (24, 0), Justification::centredLeft, false);
        g.setColour (Colour (0xffff8a70)); g.setFont (jost (10.f, true).withExtraKerningFactor (0.25f));
        g.drawText ("DRAG OUT > IN TO PATCH  -  RIGHT-CLICK AN INPUT TO CLEAR  -  AMBER = FEEDBACK", head.reduced (24, 0).withTrimmedLeft (150), Justification::centredLeft, false);
    }

    void paintOverChildren (Graphics& g) override
    {
        // mod cables: from each mod jack to its target node tile
        for (int r = 0; r < PatchProcessor::numRoutes; ++r)
        {
            const auto& rt = proc.routes[(size_t) r];
            const int src = rt.src.load();
            if (src < 0) continue;
            const auto a = getLocalPoint (&mods, mods.jack (src));
            const auto t = canvas.tile (rt.node.load());
            const auto b = getLocalPoint (&canvas, t.getCentre().withY (t.getY() + 8.f));
            Path p; p.startNewSubPath (a); p.cubicTo (a.translated (0, 60), b.translated (0, -60), b);
            Path dashed; const float dl[] = { 6.f, 5.f };
            PathStrokeType (2.f).createDashedStroke (dashed, p, dl, 2);
            g.setColour (col::amber.withAlpha (0.7f)); g.fillPath (dashed);
        }
        if (dragMod >= 0)
        {
            const auto a = getLocalPoint (&mods, mods.jack (dragMod));
            Path p; p.startNewSubPath (a); p.cubicTo (a.translated (0, 80), dragPt.translated (0, -80), dragPt);
            g.setColour (col::amber.withAlpha (0.35f)); g.strokePath (p, PathStrokeType (7.f));
            g.setColour (col::amber); g.strokePath (p, PathStrokeType (3.f));
        }
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto head = r.removeFromTop (100).reduced (12, 8);
        out->setBounds (head.removeFromRight (90));
        mixKnob->setBounds (head.removeFromRight (90));
        auto pb = head.withSizeKeepingCentre (420, 34).translated (220, 0);
        prev.setBounds (pb.removeFromLeft (34)); next.setBounds (pb.removeFromRight (34)); presetLine.setBounds (pb.reduced (6, 0));
        auto top = r.removeFromTop (420).reduced (12, 4);
        routeList.setBounds (top.removeFromRight (340));
        top.removeFromRight (8);
        mods.setBounds (top.removeFromTop (100));
        top.removeFromTop (6);
        canvas.setBounds (top);
        nodeView.setBounds (r.reduced (12, 6));
        layoutNode();
    }

private:
    void showPreset()
    {
        presetLine.setText (proc.currentPreset < 0 ? String ("PATCH PRESETS") :
                            "PATCH " + String (proc.currentPreset + 1).paddedLeft ('0', 2) + "  " + PatchProcessor::patchPresets()[(size_t) proc.currentPreset].name);
        shownType = -1;
        timerCallback();
    }

    void showNode (int k) { selectedNode = k; canvas.selected = k; shownType = -1; timerCallback(); }

    void layoutNode()
    {
        if (view)
        {
            const int w = nodeView.getWidth() - nodeView.getScrollBarThickness();
            view->setBounds (0, 0, w, viewHeight);
        }
    }

    void timerCallback() override
    {
        const int type = proc.nodeType (selectedNode);
        if (type == shownType) return;
        shownType = type;
        if (type > 0)
        {
            auto& m = *proc.nodes[(size_t) selectedNode][(size_t) type - 1];
            view = std::make_unique<ModuleView> (proc.state, m, "n" + String (selectedNode + 1) + "_" + moduleTypes()[(size_t) type - 1].id + "_");
            viewHeight = m.uiHeight();
        }
        else
        {
            view = std::make_unique<Label> (String(), "N" + String (selectedNode + 1) + " IS EMPTY - PICK A MODULE IN ITS TILE. AN EMPTY NODE PASSES AUDIO THROUGH, SO IT WORKS AS A MERGE POINT.");
            view->setColour (Label::textColourId, col::teal);
            viewHeight = 60;
        }
        nodeView.setViewedComponent (view.get(), false);
        layoutNode();
    }

    void dropMod (int m, Point<int> screen)
    {
        dragMod = -1;
        repaint();
        // find the knob under the mouse
        auto* c = Desktop::getInstance().findComponentAt (screen);
        for (; c != nullptr; c = c->getParentComponent())
            if (auto* s = dynamic_cast<Slider*> (c))
                if (s->getProperties().contains ("pid"))
                {
                    proc.addRoute (m, s->getProperties()["pid"].toString());
                    return;
                }
    }

    PatchProcessor& proc;
    Look look;
    PatchCanvas canvas;
    ModStrip mods;
    RouteList routeList;
    Viewport nodeView;
    std::unique_ptr<Component> view;
    std::unique_ptr<Knob> out, mixKnob;
    RubberKey prev { false }, next { true };
    VfdLine presetLine;
    int selectedNode = 0, shownType = -1, viewHeight = 252, dragMod = -1;
    Point<float> dragPt;
};

AudioProcessorEditor* PatchProcessor::createEditor() { return new PatchEditor (*this); }
} // namespace detec
