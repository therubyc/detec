#include "Plugins.h"
#include "../ui/DriveParts.h"
#include "../ui/ModUI.h"

namespace detec
{
using namespace juce;
using namespace ui;

// =================================================================== Detec Drive front panel (matches the mockup)
class DriveEditor : public AudioProcessorEditor, private Timer
{
public:
    explicit DriveEditor (DriveProcessor& p)
        : AudioProcessorEditor (p), proc (p), vu (p.drive.meter)
    {
        setLookAndFeel (&look);
        auto& st = p.state;
        auto tip = [this] (const String& t) { hoverTip = t; updateStrip(); };
        std::map<String, ParamSpec> s;
        for (auto& sp : p.drive.specs()) s[sp.key] = sp;

        hero = std::make_unique<Knob> (st, "drive", "DRIVE", KnobStyle::Hero, Panel::Petrol, tip, s["drive"].tip);
        hero->slider.getProperties().set ("numbers", true);
        addAndMakeVisible (*hero);
        struct K { const char* id; const char* lbl; KnobStyle st; const char* lo; const char* hi; };
        const K small[] = { { "input", "INPUT", KnobStyle::Black, "-12", "+12" }, { "lowcut", "LOW CUT", KnobStyle::Alu, "OFF", "400" },
                            { "tone", "TONE", KnobStyle::Alu, "DARK", "BRIGHT" }, { "highcut", "HIGH CUT", KnobStyle::Alu, "3", "OFF" },
                            { "mix", "MIX", KnobStyle::Black, "DRY", "WET" }, { "output", "OUTPUT", KnobStyle::Black, "-12", "+12" } };
        for (auto& k : small)
        {
            auto* kn = knobs.add (new Knob (st, k.id, k.lbl, k.st, Panel::Petrol, tip, s[k.id].tip));
            kn->endLo = k.lo; kn->endHi = k.hi;
            addAndMakeVisible (kn);
        }
        for (auto [id, lbl] : { std::pair { "supernova", "SUPERNOVA" }, { "anti", "ANTI" }, { "raw", "RAW" } })
            addAndMakeVisible (keys.add (new BezelKey (st, id, lbl, tip, s[id].tip)));
        lever = std::make_unique<Lever> (st, "inout", tip, s["inout"].tip);
        addAndMakeVisible (*lever);
        selector = std::make_unique<ChickenHead> (st, "character", tip, s["character"].tip);
        addAndMakeVisible (*selector);
        fieldA = std::make_unique<VfdField> (st, "algoa", tip, s["algoa"].tip);
        fieldB = std::make_unique<VfdField> (st, "algob", tip, s["algob"].tip);
        link = std::make_unique<VfdChip> (st, "link", "LINK", tip, s["link"].tip);
        for (auto* c : std::initializer_list<Component*> { fieldA.get(), fieldB.get(), link.get(), &vu, &seg, &prev, &next })
            addAndMakeVisible (c);
        prev.onClick = [this] { proc.applyPreset (proc.currentPreset - 1); };
        next.onClick = [this] { proc.applyPreset (proc.currentPreset + 1); };

        for (auto* prm : proc.getParameters())
            if (auto* r = dynamic_cast<RangedAudioParameter*> (prm)) last[r->getParameterID()] = r->getValue();
        lastTouched = "drive";
        updateStrip();
        timerCallback();
        startTimerHz (25);
        setSize (1400, 480);
    }
    ~DriveEditor() override { setLookAndFeel (nullptr); }

    void paint (Graphics& g) override
    {
        g.fillAll (col::rack);
        auto unit = getLocalBounds().toFloat();
        paintEars (g, unit);
        auto panel = unit.reduced (36.f, 0.f);
        paintPanel (g, panel, Panel::Petrol);
        auto head = panel.reduced (32.f, 0.f).withTrimmedTop (16.f).withHeight (16.f);
        g.setFont (jost (11.f, true).withExtraKerningFactor (0.3f));
        g.setColour (col::cream.withAlpha (0.75f)); g.drawText ("DRIVE", head, Justification::centredLeft, false);
        g.setColour (Colour (0xffff8a70)); g.drawText (presetTag(), head, Justification::centredRight, false);
        g.setColour (Colour (0xffff5a3c)); g.setFont (jost (13.f, true).withExtraKerningFactor (0.6f));
        g.drawText ("DETEC", head, Justification::centred, false);
        g.setColour (col::cream.withAlpha (0.85f)); g.setFont (jost (11.f, true).withExtraKerningFactor (0.16f));
        g.drawText ("CHARACTER", charLabel, Justification::centred, false);
        // VFD strip behind the character info
        paintVfd (g, strip);
        auto top = strip.reduced (12.f, 8.f).removeFromTop (20.f);
        const auto& ci = DriveModule::characters[(size_t) character()];
        if (hoverTip.isNotEmpty())
            glowText (g, hoverTip, top, vt (19.f), col::teal, Justification::centredLeft);
        else
        {
            glowText (g, String (ci.name).toUpperCase() + "  -  " + ci.desc, top, vt (19.f), col::teal, Justification::centredLeft);
            glowText (g, ci.source, top, vt (19.f), Colour (0xffff8a50), Justification::centredRight);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (36, 0).reduced (32, 0);
        r.removeFromTop (16 + 16 + 24);
        auto row1 = r.removeFromTop (248);
        r.removeFromTop (16);
        auto row2 = r.removeFromTop (128);
        const int side = 368, gut = 24;

        auto l1 = row1.removeFromLeft (side); row1.removeFromLeft (gut);
        auto r1 = row1.removeFromRight (side); row1.removeFromRight (gut);
        auto m1 = row1;
        hero->setBounds (l1.withSizeKeepingCentre (250, 248));
        vu.setBounds (m1.removeFromTop (150).withSizeKeepingCentre (300, 150));
        m1.removeFromTop (14);
        auto keyRow = m1.removeFromTop (74).withSizeKeepingCentre (4 * 86, 74);
        for (auto* k : keys) k->setBounds (keyRow.removeFromLeft (86));
        lever->setBounds (keyRow);

        charLabel = r1.removeFromTop (16).toFloat();
        auto stripArea = r1.removeFromBottom (72);
        selector->setBounds (r1.reduced (0, 2));
        strip = stripArea.toFloat().reduced (6.f, 6.f);
        auto fields = strip.toNearestInt().reduced (12, 8).removeFromBottom (24);
        fieldA->setBounds (fields.removeFromLeft (120)); fields.removeFromLeft (8);
        fieldB->setBounds (fields.removeFromLeft (120));
        link->setBounds (fields.removeFromRight (64));

        auto l2 = row2.removeFromLeft (side); row2.removeFromLeft (gut);
        auto r2 = row2.removeFromRight (side); row2.removeFromRight (gut);
        for (int i = 0; i < 3; ++i) knobs[i]->setBounds (l2.removeFromLeft (side / 3).withSizeKeepingCentre (112, 104));
        for (int i = 3; i < 6; ++i) knobs[i]->setBounds (r2.removeFromLeft (side / 3).withSizeKeepingCentre (112, 104));
        auto segArea = row2.reduced (0, 14);
        prev.setBounds (segArea.removeFromLeft (34).withSizeKeepingCentre (34, 54));
        next.setBounds (segArea.removeFromRight (34).withSizeKeepingCentre (34, 54));
        seg.setBounds (segArea.reduced (6, 0));
    }

private:
    int character() const { return jlimit (0, DriveModule::numCharacters - 1, (int) proc.state.getRawParameterValue ("character")->load()); }

    String presetTag() const
    {
        return "RACK PRESET 0" + String (proc.currentPreset + 1) + "  " + proc.presetName().toUpperCase();
    }

    void updateStrip()
    {
        const auto& ci = DriveModule::characters[(size_t) character()];
        fieldA->setName (ci.a); fieldB->setName (ci.b);
        repaint (strip.toNearestInt().expanded (8));
    }

    static String abbrev (const String& id)
    {
        static const std::map<String, String> m { { "drive", "dr" }, { "input", "In" }, { "lowcut", "LC" }, { "tone", "tn" }, { "highcut", "HC" },
                                                  { "mix", "m" }, { "output", "ou" }, { "algoa", "A" }, { "algob", "b" } };
        auto it = m.find (id); return it == m.end() ? String() : it->second;
    }

    String valueText() const
    {
        auto* prm = proc.state.getParameter (lastTouched);
        const float v = prm->convertFrom0to1 (prm->getValue());
        String num;
        if (lastTouched == "lowcut" || lastTouched == "highcut") num = v >= 1000.f ? String (v / 1000.f, 1) : String (roundToInt (v));
        else if (lastTouched == "mix") num = String (roundToInt (v));
        else if (lastTouched == "tone" || lastTouched.startsWith ("algo")) num = String (roundToInt (v * 100.f));
        else num = String (v, 1);
        return abbrev (lastTouched) + " " + num;
    }

    void timerCallback() override
    {
        for (auto& [id, val] : last)
        {
            const float now = proc.state.getParameter (id)->getValue();
            if (now != val) { val = now; if (abbrev (id).isNotEmpty()) lastTouched = id; if (id == "character") updateStrip(); }
        }
        const auto txt = String (proc.currentPreset + 1).paddedLeft ('0', 2) + " " + proc.presetName();
        seg.setTexts (txt, valueText());
        if (shownPreset != proc.currentPreset) { shownPreset = proc.currentPreset; repaint(); }
    }

    DriveProcessor& proc;
    Look look;
    std::unique_ptr<Knob> hero;
    OwnedArray<Knob> knobs;
    OwnedArray<BezelKey> keys;
    std::unique_ptr<Lever> lever;
    std::unique_ptr<ChickenHead> selector;
    std::unique_ptr<VfdField> fieldA, fieldB;
    std::unique_ptr<VfdChip> link;
    VuMeter vu;
    SegPanel seg;
    RubberKey prev { false }, next { true };
    Rectangle<float> charLabel, strip;
    String hoverTip, lastTouched;
    std::map<String, float> last;
    int shownPreset = -1;
};

AudioProcessorEditor* DriveProcessor::createEditor() { return new DriveEditor (*this); }

// =================================================================== Detec Rack
class RackEditor : public AudioProcessorEditor, public DragAndDropContainer, private Timer
{
public:
    explicit RackEditor (RackProcessor& p) : AudioProcessorEditor (p), proc (p), modStrip (p.state, *p.mods), routeList (p.state, *p.mods)
    {
        setLookAndFeel (&look);
        addAndMakeVisible (modStrip); addAndMakeVisible (routeList);
        addChildComponent (consoleLine); addChildComponent (consoleFix);
        consoleFix.setTooltip ("Puts the console back where it works");
        consoleFix.onClick = [this] { if (consoleFixFn) consoleFixFn(); };
        modStrip.onDrag = [this] (int m, Point<int> scr) { dragMod = m; dragPt = getLocalPoint (nullptr, scr).toFloat(); repaint(); };
        modStrip.onDrop = [this] (int m, Point<int> scr) {
            dragMod = -1; repaint();
            const auto pid = knobParamAt (scr);
            if (pid.isNotEmpty()) proc.mods->addRoute (m, pid);
        };
        for (int s = 0; s < RackProcessor::numSlots; ++s)
            content.addAndMakeVisible (views.add (new SlotView (p.state, p.inner->state, s, p.slots[(size_t) s],
                                       [this] (int a, int b) { proc.swapSlots (a, b); },
                                       [this] (const String& pid) { return proc.mods->liveOffset (pid); })));
        for (auto* v : views)
        {
            v->onHeightChange = [this] { if (getWidth() > 0) resized(); };
            v->onMove = [this] (int from, int to) { proc.moveSlot (from, to); };
        }
        startTimerHz (8);
        viewport.setViewedComponent (&content, false);
        viewport.setScrollBarsShown (true, false);
        addAndMakeVisible (viewport);
        out = std::make_unique<Knob> (p.state, "rack_out", "OUT", KnobStyle::Black, Panel::Black, nullptr, String());
        addAndMakeVisible (*out);
        prev.onClick = [this] { proc.applyRackPreset (proc.currentRackPreset - 1); showPreset(); };
        next.onClick = [this] { proc.applyRackPreset (proc.currentRackPreset + 1); showPreset(); };
        for (auto* c : std::initializer_list<Component*> { &prev, &next, &seg }) addAndMakeVisible (c);
        seg.addMouseListener (this, false);   // click the preset name -> browser menu
        seg.setMouseCursor (MouseCursor::PointingHandCursor);
        showPreset();
        timerCallback();
        startTimerHz (8);
        setSize (1440, 1020);
    }
    ~RackEditor() override { setLookAndFeel (nullptr); }

    void paint (Graphics& g) override
    {
        g.fillAll (col::rack);
        auto head = getLocalBounds().removeFromTop (132).toFloat().reduced (12, 8);
        paintPanel (g, head, Panel::Black);
        g.setFont (jost (13.f, true).withExtraKerningFactor (0.3f));
        g.setColour (col::cream); g.drawText ("DETEC RACK", head.reduced (24, 0).withHeight (40.f), Justification::centredLeft, false);
        g.setColour (Colour (0xffff8a70)); g.setFont (jost (11.f, true).withExtraKerningFactor (0.3f));
        g.drawText ("DRAG A SLOT NAME TO MOVE IT  -  PAR = PARALLEL", head.reduced (24, 0).withTrimmedLeft (150).withHeight (40.f), Justification::centredLeft, false);
        auto strip = head.reduced (24, 0).withTrimmedTop (head.getHeight() - 40.f).withTrimmedBottom (8.f).withTrimmedRight (90.f);
        paintVfd (g, strip);
        glowText (g, "SIGNAL  " + chain, strip.reduced (12.f, 0.f), vt (20.f), col::teal, Justification::centredLeft);
        g.setColour (col::cream.withAlpha (0.7f)); g.setFont (jost (9.f, true).withExtraKerningFactor (0.3f));
        g.drawText ("RACK PRESET", seg.getBounds().toFloat().translated (0, -13).withHeight (12), Justification::centred, false);
    }

    void timerCallback() override
    {
        const auto c = proc.chainText();
        if (c != chain) { chain = c; repaint (0, 0, getWidth(), 100); }
        auto cc = proc.consoleCheck();
        if (cc.present != consoleShown) { consoleShown = cc.present; consoleLine.setVisible (cc.present); resized(); }
        consoleLine.setText (cc.text);
        consoleLine.setTextColour (cc.problem ? col::amber : col::teal);
        consoleFix.setVisible (cc.present && cc.problem);
        consoleFixFn = cc.fix;
    }

    // preset browser: banks with sub-menus ("DDS CLAUDE MIX" > "VOCALS" > "POP LEAD")
    void mouseUp (const MouseEvent& e) override
    {
        if (e.eventComponent != &seg) return;
        std::map<String, std::map<String, PopupMenu>> tree;   // bank -> sub -> items
        StringArray bankOrder;
        std::map<String, StringArray> subOrder;
        const auto& list = RackProcessor::rackPresets();
        for (int i = 0; i < (int) list.size(); ++i)
        {
            const auto cat = RackProcessor::rackPresetCategory (i);
            const auto bank = cat.upToFirstOccurrenceOf ("/", false, false), sub = cat.fromFirstOccurrenceOf ("/", false, false);
            if (! bankOrder.contains (bank)) bankOrder.add (bank);
            if (! subOrder[bank].contains (sub)) subOrder[bank].add (sub);
            tree[bank][sub].addItem (i + 1, String (list[(size_t) i].name), true, i == proc.currentRackPreset);
        }
        // the new mixing bank first: it is the one you reach for most
        if (bankOrder.contains ("DDS CLAUDE MIX")) { bankOrder.removeString ("DDS CLAUDE MIX"); bankOrder.insert (0, "DDS CLAUDE MIX"); }
        PopupMenu menu;
        menu.addSectionHeader ("RACK PRESETS");
        for (auto& bank : bankOrder)
        {
            if (subOrder[bank].size() == 1 && subOrder[bank][0].isEmpty()) { menu.addSubMenu (bank, tree[bank][""]); continue; }
            PopupMenu bm;
            for (auto& sub : subOrder[bank]) bm.addSubMenu (sub, tree[bank][sub]);
            menu.addSubMenu (bank, bm);
        }
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&seg), [this] (int r) {
            if (r > 0) { proc.applyRackPreset (r - 1); showPreset(); } });
    }

    void showPreset()
    {
        if (proc.currentRackPreset < 0) seg.setText ("RACK PRESETS  -  CLICK HERE TO BROWSE");
        else
        {
            const auto cat = RackProcessor::rackPresetCategory (proc.currentRackPreset).replace ("/", " > ");
            seg.setText (String (RackProcessor::rackPresets()[(size_t) proc.currentRackPreset].name) + "   (" + cat + ")");
        }
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto head = r.removeFromTop (132).reduced (12, 8);
        out->setBounds (head.removeFromRight (90).withHeight (80));
        auto pb = head.withHeight (60).withSizeKeepingCentre (440, 34).translated (200, 4);
        prev.setBounds (pb.removeFromLeft (34));
        next.setBounds (pb.removeFromRight (34));
        seg.setBounds (pb.reduced (6, 0));
        if (consoleShown)
        {
            auto line = r.removeFromTop (40).reduced (12, 4);
            consoleFix.setBounds (line.removeFromRight (70));
            line.removeFromRight (6);
            consoleLine.setBounds (line);
        }
        auto modRow = r.removeFromTop (124).reduced (12, 3);
        routeList.setBounds (modRow.removeFromRight (380));
        modRow.removeFromRight (8);
        modStrip.setBounds (modRow);
        viewport.setBounds (r.reduced (12, 4));
        const int w = viewport.getWidth() - viewport.getScrollBarThickness();
        int y = 0;
        for (auto* v : views) { v->setBounds (0, y, w, v->preferredHeight()); y += v->preferredHeight() + 10; }
        content.setSize (w, y);
    }

private:
    RackProcessor& proc;
    Look look;
    Viewport viewport;
    Component content;
    OwnedArray<SlotView> views;
    std::unique_ptr<Knob> out;
    RubberKey prev { false }, next { true };
    VfdLine seg;
    String chain;
    ModStrip modStrip;
    RouteList routeList;
    VfdLine consoleLine;            // console rule: teal = fine, amber = broken
    TextButton consoleFix { "FIX" };
    std::function<void()> consoleFixFn;
    bool consoleShown = false;
    int dragMod = -1;
    Point<float> dragPt;

    void paintOverChildren (Graphics& g) override
    {
        if (dragMod < 0) return;
        const auto a = getLocalPoint (&modStrip, modStrip.jack (dragMod));
        Path p; p.startNewSubPath (a); p.cubicTo (a.translated (0, 80), dragPt.translated (0, -80), dragPt);
        g.setColour (col::amber.withAlpha (0.35f)); g.strokePath (p, PathStrokeType (7.f));
        g.setColour (col::amber); g.strokePath (p, PathStrokeType (3.f));
    }
};

AudioProcessorEditor* RackProcessor::createEditor() { return new RackEditor (*this); }
} // namespace detec
