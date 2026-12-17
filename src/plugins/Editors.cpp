#include "Plugins.h"

namespace detec
{
using namespace juce;
using namespace ui;

// =================================================================== Detec Drive front panel
class DriveEditor : public AudioProcessorEditor
{
public:
    explicit DriveEditor (DriveProcessor& p)
        : AudioProcessorEditor (p), proc (p), vu (p.drive.meter)
    {
        setLookAndFeel (&look);
        auto& st = p.state;
        auto tip = [this] (const String& t) { line.setText (t); };
        std::map<String, ParamSpec> s;
        for (auto& sp : p.drive.specs()) s[sp.key] = sp;

        hero = std::make_unique<Knob> (st, "drive", "DRIVE", KnobStyle::Hero, Panel::Petrol, tip, s["drive"].tip);
        addAndMakeVisible (*hero);
        struct K { const char* id; const char* lbl; KnobStyle st; const char* lo; const char* hi; };
        const K small[] = { { "input", "INPUT", KnobStyle::Black, "-24", "+24" }, { "lowcut", "LOW CUT", KnobStyle::Alu, "20", "1K" },
                            { "tone", "TONE", KnobStyle::Alu, "DARK", "OPEN" }, { "bias", "BIAS", KnobStyle::Alu, "0", "10" },
                            { "highcut", "HIGH CUT", KnobStyle::Alu, "1K", "20K" }, { "mix", "MIX", KnobStyle::Black, "DRY", "WET" },
                            { "output", "OUTPUT", KnobStyle::Black, "-24", "+12" } };
        for (auto& k : small)
        {
            auto* kn = knobs.add (new Knob (st, k.id, k.lbl, k.st, Panel::Petrol, tip, s[k.id].tip));
            kn->endLo = k.lo; kn->endHi = k.hi;
            addAndMakeVisible (kn);
        }
        character = std::make_unique<ChoiceChips> (st, "character", tip, s["character"].tip);
        addAndMakeVisible (*character);
        supernova = std::make_unique<LitKey> (st, "supernova", "SUPERNOVA", Panel::Petrol, tip, s["supernova"].tip);
        link = std::make_unique<LitKey> (st, "link", "LINK", Panel::Petrol, tip, s["link"].tip);
        addAndMakeVisible (*supernova); addAndMakeVisible (*link);
        addAndMakeVisible (vu);
        line.setDefault ("DETEC DRIVE - HOVER ANY CONTROL");
        addAndMakeVisible (line);
        addAndMakeVisible (seg);
        for (auto* b : { &prev, &next }) addAndMakeVisible (b);
        prev.onClick = [this] { proc.applyPreset (proc.currentPreset - 1); showPreset(); };
        next.onClick = [this] { proc.applyPreset (proc.currentPreset + 1); showPreset(); };
        showPreset();
        setSize (1180, 420);
    }
    ~DriveEditor() override { setLookAndFeel (nullptr); }

    void showPreset()
    {
        seg.setText (DriveProcessor::presets()[(size_t) proc.currentPreset].name);
        tag = "RACK PRESET 0" + String (proc.currentPreset + 1) + "  " + String (DriveProcessor::presets()[(size_t) proc.currentPreset].name).toUpperCase();
        repaint();
    }

    void paint (Graphics& g) override
    {
        g.fillAll (col::rack);
        auto unit = getLocalBounds().toFloat().reduced (0, 10);
        paintEars (g, unit);
        auto panel = unit.reduced (36.f, 0.f);
        paintPanel (g, panel, Panel::Petrol);
        auto head = panel.reduced (32.f, 0.f).withTrimmedTop (16.f).withHeight (16.f);
        g.setFont (jost (11.f, true).withExtraKerningFactor (0.3f));
        g.setColour (col::cream.withAlpha (0.75f)); g.drawText ("DRIVE", head, Justification::centredLeft, false);
        g.setColour (col::cream); g.drawText ("DETEC", head, Justification::centred, false);
        g.setColour (Colour (0xffff8a70)); g.drawText (tag, head, Justification::centredRight, false);
        g.setColour (col::cream.withAlpha (0.8f)); g.setFont (jost (11.f).withExtraKerningFactor (0.16f));
        g.drawText ("CHARACTER", charLabel, Justification::centred, false);
        g.drawText ("RACK PRESET", segLabel, Justification::centred, false);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (36, 10).reduced (32, 0);
        r.removeFromTop (16 + 16 + 20);
        r.removeFromBottom (20);
        auto row1 = r.removeFromTop (220);
        r.removeFromTop (16);
        auto row2 = r;
        const int side = 368;

        auto l1 = row1.removeFromLeft (side), r1 = row1.removeFromRight (side), m1 = row1.reduced (24, 0);
        hero->setBounds (l1.withSizeKeepingCentre (210, 220));
        vu.setBounds (m1.removeFromTop (110).withSizeKeepingCentre (230, 110));
        m1.removeFromTop (12);
        auto keyRow = m1.removeFromTop (76);
        supernova->setBounds (keyRow.removeFromLeft (keyRow.getWidth() / 2).withSizeKeepingCentre (96, 76));
        link->setBounds (keyRow.withSizeKeepingCentre (96, 76));
        charLabel = r1.removeFromTop (16).toFloat();
        r1.removeFromTop (8);
        character->setBounds (r1.removeFromTop (28));
        r1.removeFromTop (16);
        line.setBounds (r1.removeFromTop (60));

        auto l2 = row2.removeFromLeft (side), r2 = row2.removeFromRight (side), m2 = row2.reduced (24, 0);
        for (int i = 0; i < 3; ++i) knobs[i]->setBounds (l2.removeFromLeft (side / 3));
        for (int i = 3; i < 7; ++i) knobs[i]->setBounds (r2.removeFromLeft (side / 4));
        segLabel = m2.removeFromTop (16).toFloat();
        m2.removeFromTop (8);
        auto segRow = m2.removeFromTop (56);
        prev.setBounds (segRow.removeFromLeft (36).withSizeKeepingCentre (36, 30));
        next.setBounds (segRow.removeFromRight (36).withSizeKeepingCentre (36, 30));
        seg.setBounds (segRow.reduced (10, 0));
    }

private:
    DriveProcessor& proc;
    Look look;
    std::unique_ptr<Knob> hero;
    OwnedArray<Knob> knobs;
    std::unique_ptr<ChoiceChips> character;
    std::unique_ptr<LitKey> supernova, link;
    Vu vu;
    VfdLine line;
    SevenSeg seg;
    TextButton prev { "<" }, next { ">" };
    String tag;
    Rectangle<float> charLabel, segLabel;
};

AudioProcessorEditor* DriveProcessor::createEditor() { return new DriveEditor (*this); }

// =================================================================== Detec Rack
class RackEditor : public AudioProcessorEditor
{
public:
    explicit RackEditor (RackProcessor& p) : AudioProcessorEditor (p), proc (p)
    {
        setLookAndFeel (&look);
        for (int s = 0; s < RackProcessor::numSlots; ++s)
            content.addAndMakeVisible (views.add (new SlotView (p.state, s, p.slots[(size_t) s],
                                       [this] (int a, int b) { proc.swapSlots (a, b); })));
        viewport.setViewedComponent (&content, false);
        viewport.setScrollBarsShown (true, false);
        addAndMakeVisible (viewport);
        out = std::make_unique<Knob> (p.state, "rack_out", "OUT", KnobStyle::Black, Panel::Black, nullptr, String());
        addAndMakeVisible (*out);
        setSize (1320, 860);
    }
    ~RackEditor() override { setLookAndFeel (nullptr); }

    void paint (Graphics& g) override
    {
        g.fillAll (col::rack);
        auto head = getLocalBounds().removeFromTop (100).toFloat().reduced (12, 8);
        paintPanel (g, head, Panel::Black);
        g.setFont (jost (13.f, true).withExtraKerningFactor (0.3f));
        g.setColour (col::cream); g.drawText ("DETEC RACK", head.reduced (24, 0), Justification::centredLeft, false);
        g.setColour (Colour (0xffff8a70)); g.setFont (jost (11.f, true).withExtraKerningFactor (0.3f));
        g.drawText ("4 SLOTS  -  SERIAL  -  TOP TO BOTTOM", head, Justification::centred, false);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto head = r.removeFromTop (100).reduced (12, 8);
        out->setBounds (head.removeFromRight (90).withTrimmedTop (0));
        viewport.setBounds (r.reduced (12, 4));
        const int w = viewport.getWidth() - viewport.getScrollBarThickness();
        content.setSize (w, RackProcessor::numSlots * (SlotView::height + 10));
        for (int i = 0; i < views.size(); ++i)
            views[i]->setBounds (0, i * (SlotView::height + 10), w, SlotView::height);
    }

private:
    RackProcessor& proc;
    Look look;
    Viewport viewport;
    Component content;
    OwnedArray<SlotView> views;
    std::unique_ptr<Knob> out;
};

AudioProcessorEditor* RackProcessor::createEditor() { return new RackEditor (*this); }
} // namespace detec
