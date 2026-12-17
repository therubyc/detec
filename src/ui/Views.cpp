#include "Views.h"

namespace detec::ui
{
using namespace juce;

Panel panelFor (const String& t)
{
    if (t == "Drive") return Panel::Petrol;
    if (t == "Gate")  return Panel::Grey;
    if (t == "Echo")  return Panel::Navy;
    if (t == "Pan")   return Panel::Black;
    if (t == "Filter" || t == "Dual Filter") return Panel::Grey;
    return Panel::Black;
}

static std::pair<String, String> endsFor (const ParamSpec& s)
{
    auto fmt = [&s] (float v) {
        if (s.unit == "Hz") return v >= 1000.f ? String (v / 1000.f, v >= 10000.f ? 0 : 1) + "K" : String ((int) v);
        if (s.unit == "dB") return (v > 0 ? "+" : "") + String ((int) v);
        if (s.unit == "ms") return String (v, v < 1.f ? 1 : 0) + "MS";
        if (s.key == "mix") return String (v <= 0.f ? "DRY" : "WET");
        return String (v, 0);
    };
    return { fmt (s.lo), fmt (s.hi) };
}

// =================================================================== ModuleView
ModuleView::ModuleView (AudioProcessorValueTreeState& st, Module& m, const String& pre)
    : module (m), panel (panelFor (m.typeName()))
{
    auto tipFn = [this] (const String& t) { tip (t); };
    bool first = true;
    for (auto& s : m.specs())
    {
        if (s.key.startsWith ("st") && s.key.substring (2).containsOnly ("0123456789")) continue;   // gate steps live in the step editor
        if (s.kind == ParamSpec::Float)
        {
            auto style = first ? KnobStyle::Hero : (s.key == "mix" || s.key == "output" || s.key == "input" ? KnobStyle::Black : KnobStyle::Alu);
            if (first && panel == Panel::Grey) style = KnobStyle::Cap;
            auto* k = new Knob (st, pre + s.key, s.name, first && style != KnobStyle::Cap ? style : style, panel, tipFn, s.tip);
            auto e = endsFor (s);
            if (! first) { k->endLo = e.first; k->endHi = e.second; }
            if (first) hero.reset (k); else knobs.add (k);
            addAndMakeVisible (k);
            first = false;
        }
        else if (s.kind == ParamSpec::Choice)
            addAndMakeVisible (chips.add (new ChoiceChips (st, pre + s.key, tipFn, s.tip)));
        else
            addAndMakeVisible (keys.add (new LitKey (st, pre + s.key, s.name, panel, tipFn, s.tip)));
    }
    if (auto* gate = dynamic_cast<GateModule*> (&m))
    {
        steps = std::make_unique<StepEditor> (st, pre, gate->currentStep);
        addAndMakeVisible (*steps);
        rand = std::make_unique<TextButton> ("RAND");
        auto& stRef = st;
        rand->onClick = [this, &stRef, pre] { GateModule::randomise (stRef, pre); presetName.setDefault ("PRESET  RANDOM"); steps->repaint(); };
        addAndMakeVisible (*rand);
    }
    else if (auto* f = dynamic_cast<FilterModule*> (&m))
    {
        fscope = std::make_unique<FilterScope> (f->cutA, f->cutB, f->modeA, f->modeB, f->resoShown);
        addAndMakeVisible (*fscope);
    }
    else if (auto* f2 = dynamic_cast<DualFilterModule*> (&m))
    {
        fscope = std::make_unique<FilterScope> (f2->cutA, f2->cutB, f2->modeA, f2->modeB, f2->resoShown);
        addAndMakeVisible (*fscope);
    }
    else if (auto* pan = dynamic_cast<PanModule*> (&m))
    {
        scope = std::make_unique<PanScope> (pan->position);
        addAndMakeVisible (*scope);
    }
    else
    {
        vu = std::make_unique<Vu> (m.meter);
        addAndMakeVisible (*vu);
    }
    {
        auto& stRef = st;
        auto go = [this, &stRef, pre] (int d) {
            const int n = (int) module.presets().size();
            if (n == 0) return;
            presetIndex = presetIndex < 0 ? (d > 0 ? 0 : n - 1) : (presetIndex + d + n) % n;
            module.applyPreset (stRef, pre, presetIndex);
            presetName.setDefault (String (presetIndex + 1).paddedLeft ('0', 2) + "  " + module.presets()[(size_t) presetIndex].name.toUpperCase());
            if (steps) steps->repaint(); };
        presetPrev.onClick = [go] { go (-1); };
        presetNext.onClick = [go] { go (1); };
        presetName.setDefault ("PRESETS  " + String ((int) m.presets().size()));
        for (auto* c : std::initializer_list<Component*> { &presetPrev, &presetNext, &presetName }) addAndMakeVisible (c);
    }
    line.setDefault (m.typeName() + " - HOVER A CONTROL");
    addAndMakeVisible (line);
}

void ModuleView::paint (Graphics& g)
{
    paintPanel (g, getLocalBounds().toFloat(), panel);
    g.setColour (legendFor (panel).withAlpha (0.75f));
    g.setFont (jost (11.f, true).withExtraKerningFactor (0.3f));
    g.drawText (module.typeName().toUpperCase() + "  -  DETEC", getLocalBounds().reduced (32, 10).removeFromTop (16), Justification::centredLeft, false);
}

void ModuleView::resized()
{
    auto r = getLocalBounds().reduced (32, 10);
    auto headRow = r.removeFromTop (22);
    {
        auto pb = headRow.withTrimmedLeft (190 + 18).withWidth (360).withHeight (24).translated (0, -4);
        presetPrev.setBounds (pb.removeFromLeft (28));
        presetNext.setBounds (pb.removeFromRight (28));
        presetName.setBounds (pb.reduced (4, 0));
    }
    auto left = r.removeFromLeft (190);
    if (hero) hero->setBounds (left.withSizeKeepingCentre (180, jmin (left.getHeight(), 196)));

    // right: small knobs in a grid (4 per row), keys underneath / beside
    const int kw = 84, kh = 96;
    const int cols = 4;
    const int keyCols = keys.size() > 3 ? 2 : (keys.isEmpty() ? 0 : 1);
    auto right = r.removeFromRight (cols * kw + keyCols * 70);
    if (! keys.isEmpty())
    {
        auto kArea = right.removeFromRight (keyCols * 70);
        const int rows = (keys.size() + keyCols - 1) / keyCols;
        const int kH = kArea.getHeight() / jmax (1, rows);
        for (int i = 0; i < keys.size(); ++i)
            keys[i]->setBounds (kArea.getX() + (i % keyCols) * 70, kArea.getY() + (i / keyCols) * kH, 70, kH);
    }
    for (int i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds (right.getX() + (i % cols) * kw, right.getY() + (i / cols) * (kh + 4), kw, kh);

    // centre: display stack
    auto mid = r.reduced (18, 6);
    line.setBounds (mid.removeFromBottom (28));
    mid.removeFromBottom (12);
    {
        const int cols = chips.size() > 4 ? 2 : 1;
        const int rows = (chips.size() + cols - 1) / cols;
        const int rowH = rows > 3 ? 22 : 24, gap = rows > 3 ? 5 : 8;
        for (int i = 0; i < chips.size(); ++i)
        {
            auto row = mid.withHeight (rowH).translated (0, (i / cols) * (rowH + gap));
            if (cols == 2) row = (i % 2 == 0) ? row.withWidth (row.getWidth() / 2 - 4) : row.withTrimmedLeft (row.getWidth() / 2 + 4);
            chips[i]->setBounds (row);
        }
        mid.removeFromTop (rows * (rowH + gap));
    }
    if (steps)
    {
        rand->setBounds (mid.removeFromRight (56).withSizeKeepingCentre (56, 28));
        mid.removeFromRight (8);
        steps->setBounds (mid);
    }
    else if (scope)
        scope->setBounds (mid);
    else if (fscope)
    {
        fscope->setVisible (mid.getHeight() >= 40);
        fscope->setBounds (mid);
    }
    else if (vu)
    {
        vu->setVisible (mid.getHeight() >= 60);
        vu->setBounds (mid.withSizeKeepingCentre (jmin (mid.getWidth(), 200), jmin (mid.getHeight(), 92)));
    }
}

// =================================================================== SlotView
SlotView::SlotView (AudioProcessorValueTreeState& st, int idx, std::vector<std::unique_ptr<Module>>& mods,
                    std::function<void (int, int)> onSwap)
    : state (st), index (idx), modules (mods),
      typeWatch (*st.getParameter ("s" + String (idx + 1) + "_type"), [this] (float v) { rebuild ((int) v); })
{
    const auto pre = "s" + String (idx + 1) + "_";
    picker.addItem ("EMPTY", 1);
    for (auto& t : moduleTypes()) picker.addItem (t.name.toUpperCase(), picker.getNumItems() + 1);
    addAndMakeVisible (picker);
    pickerAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (st, pre + "type", picker);
    power = std::make_unique<LitKey> (st, pre + "on", "ON", Panel::Black, nullptr, String());
    addAndMakeVisible (*power);
    up.onClick = [onSwap, idx] { if (idx > 0) onSwap (idx, idx - 1); };
    down.onClick = [onSwap, idx] { onSwap (idx, idx + 1); };
    addAndMakeVisible (up); addAndMakeVisible (down);
    typeWatch.sendInitialUpdate();
}

void SlotView::rebuild (int type)
{
    if (type == currentType) return;
    currentType = type;
    view.reset();
    if (type > 0 && type <= (int) modules.size())
    {
        const auto& t = moduleTypes()[(size_t) type - 1];
        view = std::make_unique<ModuleView> (state, *modules[(size_t) type - 1], "s" + String (index + 1) + "_" + t.id + "_");
        addAndMakeVisible (*view);
    }
    resized();
    repaint();
}

void SlotView::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRect (r.translated (0, 4));
    paintEars (g, r);
    auto side = r.reduced (36.f, 0.f).removeFromLeft (96.f);
    paintPanel (g, side, Panel::Black);
    g.setColour (col::cream.withAlpha (0.6f));
    g.setFont (jost (11.f, true).withExtraKerningFactor (0.3f));
    g.drawText ("SLOT " + String (index + 1), side.removeFromTop (34.f), Justification::centred, false);
    if (! view)
    {
        auto e = r.reduced (36.f, 0.f).withTrimmedLeft (96.f);
        paintPanel (g, e, Panel::Black);
        glowText (g, "EMPTY  -  PICK A MODULE ON THE LEFT", e.reduced (40.f, 90.f), vt (24.f), col::teal.withAlpha (0.6f), Justification::centred);
    }
}

void SlotView::resized()
{
    auto r = getLocalBounds().reduced (36, 0);
    auto side = r.removeFromLeft (96).reduced (10, 0);
    side.removeFromTop (34);
    picker.setBounds (side.removeFromTop (24));
    side.removeFromTop (12);
    power->setBounds (side.removeFromTop (76));
    side.removeFromTop (8);
    auto mv = side.removeFromTop (24);
    up.setBounds (mv.removeFromLeft (mv.getWidth() / 2 - 2));
    down.setBounds (mv.removeFromRight (mv.getWidth() - 4));
    if (view) view->setBounds (r);
}
} // namespace detec::ui
