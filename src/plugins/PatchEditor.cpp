#include "Patch.h"
#include "../ui/ModUI.h"

// Detec Patch editor, Fracture-style simple:
//  - 8 node tiles: pick a module, ON, LEVEL, PAN, and a line that says what feeds it
//  - a click matrix: column feeds row. Amber squares are feedback (a later node feeding an earlier one)
//  - 4 mod sources: drag the amber jack onto any knob
//  - the selected node's full panel below
namespace detec
{
using namespace juce;
using namespace ui;

static constexpr int N = PatchProcessor::numNodes;

// =================================================================== node tile
class NodeTile : public Component
{
public:
    NodeTile (PatchProcessor& p, int k, std::function<void (int)> sel, Tip tip) : proc (p), index (k), select (std::move (sel))
    {
        const auto pre = "n" + String (k + 1) + "_";
        type.addItemList (dynamic_cast<AudioParameterChoice*> (p.state.getParameter (pre + "type"))->choices, 1);
        type.setTooltip ("Which effect sits in this node");
        typeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.state, pre + "type", type);
        type.onChange = [this] { select (index); };
        on = std::make_unique<VfdChip> (p.state, pre + "on", "ON", tip, "ON - OFF = THE NODE PASSES AUDIO THROUGH UNTOUCHED");
        level = std::make_unique<Knob> (p.state, pre + "level", "LEVEL", KnobStyle::Black, Panel::Black, tip,
                                        "LEVEL - HOW LOUD THIS NODE SENDS ITS SOUND ON. GREAT FOR TAMING FEEDBACK");
        pan = std::make_unique<Knob> (p.state, pre + "pan", "PAN", KnobStyle::Black, Panel::Black, tip,
                                      "PAN - PUTS THIS NODE LEFT OR RIGHT IN THE STEREO PICTURE");
        for (auto* c : std::initializer_list<Component*> { &type, on.get(), level.get(), pan.get() }) addAndMakeVisible (c);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8, 6);
        auto head = r.removeFromTop (22);
        head.removeFromLeft (30);
        on->setBounds (head.removeFromRight (38));
        head.removeFromRight (4);
        type.setBounds (head);
        r.removeFromTop (18);
        auto kn = r.removeFromLeft (r.getWidth() / 2);
        level->setBounds (kn); pan->setBounds (r);
    }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (2.f);
        paintPanel (g, r, Panel::Black);
        g.setColour (selected ? col::teal : Colours::white.withAlpha (0.12f));
        g.drawRoundedRectangle (r, 5.f, selected ? 2.f : 1.f);
        g.setColour (col::cream); g.setFont (jost (13.f, true));
        g.drawText ("N" + String (index + 1), r.reduced (8.f, 6.f).removeFromTop (22.f), Justification::centredLeft, false);
        auto from = r.reduced (8.f, 0).withY (r.getY() + 30.f).withHeight (18.f);
        const auto src = proc.sourcesText (index);
        glowText (g, "FROM " + src, from, vt (15.f), src == "NOTHING" ? col::cream.withAlpha (0.35f) : col::teal, Justification::centredLeft);
    }

    void mouseDown (const MouseEvent&) override { select (index); }
    bool selected = false;

private:
    PatchProcessor& proc;
    int index;
    std::function<void (int)> select;
    ComboBox type;
    std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> typeAtt;
    std::unique_ptr<VfdChip> on;
    std::unique_ptr<Knob> level, pan;
};

// =================================================================== routing matrix
class Matrix : public Component
{
public:
    Matrix (PatchProcessor& p, Tip t) : proc (p), tip (std::move (t)) {}

    // column c: 0 = IN, 1..8 = N1..N8 (sources). row r: 0..7 = N1..N8, 8 = OUT (destinations)
    Rectangle<float> cell (int c, int r) const
    {
        const float x0 = 52.f, y0 = 44.f;
        const float s = jmin ((getWidth() - x0 - 10.f) / 9.f, (getHeight() - y0 - 8.f) / 9.f);
        return { x0 + c * s, y0 + r * s, s, s };
    }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        paintPanel (g, r, Panel::Black);
        g.setColour (col::cream); g.setFont (jost (11.f, true).withExtraKerningFactor (0.3f));
        g.drawText ("ROUTING", r.reduced (12.f, 8.f).removeFromTop (14.f), Justification::centredLeft, false);
        g.setColour (col::cream.withAlpha (0.55f)); g.setFont (jost (9.f, true).withExtraKerningFactor (0.2f));
        g.drawText ("COLUMN FEEDS ROW", r.reduced (12.f, 8.f).removeFromTop (14.f), Justification::centredRight, false);
        g.setFont (jost (10.f, true));
        for (int c = 0; c < 9; ++c)
        {
            g.setColour (c == 0 ? col::teal : col::cream.withAlpha (0.8f));
            g.drawText (c == 0 ? "IN" : String (c), cell (c, 0).translated (0, -cell (0, 0).getHeight()), Justification::centred, false);
        }
        for (int rr = 0; rr < 9; ++rr)
        {
            auto lab = cell (0, rr).withX (8.f).withWidth (40.f);
            g.setColour (rr == 8 ? col::teal : col::cream.withAlpha (0.8f));
            g.drawText (rr == 8 ? "OUT" : "N" + String (rr + 1), lab, Justification::centredRight, false);
        }
        for (int rr = 0; rr < 9; ++rr)
            for (int c = 0; c < 9; ++c)
            {
                auto b = cell (c, rr).reduced (2.5f);
                const int src = c - 1, dest = rr;
                const bool fb = dest < N && src >= dest;
                const bool used = proc.hasCable (src, dest);
                const bool live = src < 0 || proc.nodeType (src) > 0 || proc.sourcesText (src) != "NOTHING";
                const auto onCol = fb ? col::amber : col::teal;
                g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (b, 3.f);
                if (used)
                {
                    g.setColour (onCol.withAlpha (0.25f)); g.fillRoundedRectangle (b.expanded (1.5f), 4.f);
                    g.setColour (live ? onCol : onCol.withAlpha (0.45f)); g.fillRoundedRectangle (b.reduced (3.f), 2.f);
                }
                else
                {
                    g.setColour ((fb ? col::amber : Colours::white).withAlpha (fb ? 0.18f : 0.08f));
                    g.drawRoundedRectangle (b, 3.f, 1.f);
                }
                if (c == hoverC && rr == hoverR) { g.setColour (Colours::white.withAlpha (0.5f)); g.drawRoundedRectangle (b, 3.f, 1.5f); }
            }
    }

    bool hit (Point<float> p, int& c, int& rr) const
    {
        for (rr = 0; rr < 9; ++rr) for (c = 0; c < 9; ++c) if (cell (c, rr).contains (p)) return true;
        return false;
    }
    void mouseDown (const MouseEvent& e) override
    {
        int c, rr;
        if (! hit (e.position, c, rr)) return;
        proc.toggleCable (c - 1, rr);
        if (onChange) onChange();
        repaint();
        describe (c, rr);
    }
    void mouseMove (const MouseEvent& e) override
    {
        int c, rr;
        if (! hit (e.position, c, rr)) { c = rr = -1; }
        if (c != hoverC || rr != hoverR) { hoverC = c; hoverR = rr; repaint(); if (c >= 0) describe (c, rr); }
    }
    void mouseExit (const MouseEvent&) override { hoverC = hoverR = -1; repaint(); }
    std::function<void()> onChange;

private:
    void describe (int c, int rr)
    {
        const String from = c == 0 ? "THE INPUT" : proc.nodeName (c - 1);
        const String to = rr == 8 ? "THE OUTPUT" : proc.nodeName (rr);
        const bool fb = rr < N && c - 1 >= rr;
        tip ((proc.hasCable (c - 1, rr) ? "ON: " : "OFF: ") + from + " > " + to + (fb ? "  (FEEDBACK - KEEP LEVELS LOW)" : ""));
    }
    PatchProcessor& proc;
    Tip tip;
    int hoverC = -1, hoverR = -1;
};

// =================================================================== editor
class PatchEditor : public AudioProcessorEditor, private Timer
{
public:
    explicit PatchEditor (PatchProcessor& p)
        : AudioProcessorEditor (p), proc (p), matrix (p, [this] (const String& t) { help.setText (t); }),
          modStrip (p.state, *p.mods), routeList (p.state, *p.mods)
    {
        setLookAndFeel (&look);
        auto tip = [this] (const String& t) { help.setText (t); };
        for (int k = 0; k < N; ++k) addAndMakeVisible (tiles.add (new NodeTile (p, k, [this] (int i) { showNode (i); }, tip)));
        for (auto* c : std::initializer_list<Component*> { &matrix, &modStrip, &routeList, &nodeView, &prev, &next, &presetLine, &help, &randomBtn, &initBtn })
            addAndMakeVisible (c);
        nodeView.setScrollBarsShown (true, false);
        help.setDefault ("CLICK A SQUARE IN THE MATRIX TO CONNECT. DRAG A MOD JACK ONTO ANY KNOB TO MOVE IT.");
        matrix.onChange = [this] { showPreset(); };
        inKnob = std::make_unique<Knob> (p.state, "patch_in", "IN", KnobStyle::Black, Panel::Black, tip, "IN - HOW HARD THE SIGNAL HITS THE NETWORK");
        mixKnob = std::make_unique<Knob> (p.state, "patch_mix", "MIX", KnobStyle::Black, Panel::Black, tip, "MIX - 0 = ONLY THE DRY INPUT, 1 = ONLY THE NETWORK");
        out = std::make_unique<Knob> (p.state, "patch_out", "OUT", KnobStyle::Black, Panel::Black, tip, "OUT - FINAL VOLUME");
        addAndMakeVisible (*inKnob); addAndMakeVisible (*mixKnob); addAndMakeVisible (*out);
        prev.onClick = [this] { proc.applyPatchPreset (proc.currentPreset < 0 ? 0 : proc.currentPreset - 1); showPreset(); };
        next.onClick = [this] { proc.applyPatchPreset (proc.currentPreset + 1); showPreset(); };
        randomBtn.onClick = [this] { proc.randomise(); showPreset(); };
        initBtn.onClick = [this] { proc.initPatch(); showPreset(); showNode (0); };
        randomBtn.setTooltip ("Builds a random but playable network");
        initBtn.setTooltip ("Empties everything: the input goes straight to the output");
        modStrip.onTip = tip;
        modStrip.onDrag = [this] (int m, Point<int> scr) { dragMod = m; dragPt = getLocalPoint (nullptr, scr).toFloat(); repaint(); };
        modStrip.onDrop = [this] (int m, Point<int> scr) {
            dragMod = -1; repaint();
            const auto pid = knobParamAt (scr);
            if (pid.isNotEmpty() && proc.mods->addRoute (m, pid) >= 0) help.setText ("MOD " + String (m + 1) + " NOW MOVES " + pid.toUpperCase().replace ("_", " "));
        };
        showPreset();
        showNode (0);
        startTimerHz (10);
        setSize (1440, 920);
    }
    ~PatchEditor() override { setLookAndFeel (nullptr); }

    void paint (Graphics& g) override
    {
        g.fillAll (col::rack);
        auto head = getLocalBounds().removeFromTop (100).toFloat().reduced (12, 8);
        paintPanel (g, head, Panel::Black);
        g.setFont (jost (13.f, true).withExtraKerningFactor (0.3f));
        g.setColour (col::cream); g.drawText ("DETEC PATCH", head.reduced (24, 0).removeFromTop (head.getHeight() * 0.5f), Justification::centredLeft, false);
    }

    void paintOverChildren (Graphics& g) override
    {
        if (dragMod < 0) return;
        const auto a = getLocalPoint (&modStrip, modStrip.jack (dragMod));
        Path p; p.startNewSubPath (a); p.cubicTo (a.translated (0, 80), dragPt.translated (0, -80), dragPt);
        g.setColour (col::amber.withAlpha (0.35f)); g.strokePath (p, PathStrokeType (7.f));
        g.setColour (col::amber); g.strokePath (p, PathStrokeType (3.f));
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto head = r.removeFromTop (100).reduced (12, 8).reduced (16, 6);
        out->setBounds (head.removeFromRight (80));
        mixKnob->setBounds (head.removeFromRight (80));
        inKnob->setBounds (head.removeFromRight (80));
        head.removeFromRight (16);
        auto left = head.removeFromLeft (head.getWidth());
        auto top = left.removeFromTop (left.getHeight() / 2);
        top.removeFromLeft (130);
        auto pb = top.removeFromLeft (460).reduced (0, 2);
        prev.setBounds (pb.removeFromLeft (34)); next.setBounds (pb.removeFromRight (34)); presetLine.setBounds (pb.reduced (6, 0));
        top.removeFromLeft (12);
        randomBtn.setBounds (top.removeFromLeft (110).reduced (0, 4));
        top.removeFromLeft (8);
        initBtn.setBounds (top.removeFromLeft (70).reduced (0, 4));
        help.setBounds (left.reduced (0, 4));

        auto grid = r.removeFromTop (320).reduced (12, 4);
        matrix.setBounds (grid.removeFromRight (380));
        grid.removeFromRight (8);
        const int tw = grid.getWidth() / 4, th = grid.getHeight() / 2;
        for (int k = 0; k < N; ++k) tiles[k]->setBounds (grid.getX() + (k % 4) * tw, grid.getY() + (k / 4) * th, tw - 6, th - 6);

        auto modRow = r.removeFromTop (124).reduced (12, 3);
        routeList.setBounds (modRow.removeFromRight (380));
        modRow.removeFromRight (8);
        modStrip.setBounds (modRow);
        nodeView.setBounds (r.reduced (12, 6));
        layoutNode();
    }

private:
    void showPreset()
    {
        presetLine.setText (proc.presetText.isEmpty() ? String ("PATCH PRESETS") : proc.presetText);
        if (proc.currentPreset >= 0) help.setText (PatchProcessor::patchPresets()[(size_t) proc.currentPreset].about);
        shownType = -1;
        for (auto* t : tiles) t->repaint();
        matrix.repaint();
        timerCallback();
    }

    void showNode (int k)
    {
        selectedNode = k;
        for (int i = 0; i < N; ++i) { tiles[i]->selected = i == k; tiles[i]->repaint(); }
        shownType = -1;
        timerCallback();
    }

    void layoutNode()
    {
        if (view) view->setBounds (0, 0, nodeView.getWidth() - nodeView.getScrollBarThickness(), viewHeight);
    }

    void timerCallback() override
    {
        for (auto* t : tiles) t->repaint();
        matrix.repaint();
        const int type = proc.nodeType (selectedNode);
        if (type == shownType) return;
        shownType = type;
        if (type > 0)
        {
            auto& m = *proc.nodes[(size_t) selectedNode][(size_t) type - 1];
            view = std::make_unique<ModuleView> (proc.inner->state, m, proc.nodePrefix (selectedNode),
                                                 [this] (const String& pid) { return proc.mods->liveOffset (pid); });
            viewHeight = m.uiHeight();
        }
        else
        {
            auto* l = new Label (String(), "N" + String (selectedNode + 1) + " IS EMPTY. PICK A MODULE IN ITS TILE ABOVE. "
                                 "AN EMPTY NODE JUST PASSES AUDIO ON, SO IT WORKS AS A MERGE POINT.");
            l->setColour (Label::textColourId, col::teal);
            view.reset (l);
            viewHeight = 60;
        }
        nodeView.setViewedComponent (view.get(), false);
        layoutNode();
    }

    PatchProcessor& proc;
    Look look;
    OwnedArray<NodeTile> tiles;
    Matrix matrix;
    ModStrip modStrip;
    RouteList routeList;
    Viewport nodeView;
    std::unique_ptr<Component> view;
    std::unique_ptr<Knob> inKnob, mixKnob, out;
    RubberKey prev { false }, next { true };
    TextButton randomBtn { "RANDOM PATCH" }, initBtn { "INIT" };
    VfdLine presetLine, help;
    int selectedNode = 0, shownType = -1, viewHeight = 252, dragMod = -1;
    Point<float> dragPt;
};

AudioProcessorEditor* PatchProcessor::createEditor() { return new PatchEditor (*this); }
} // namespace detec
