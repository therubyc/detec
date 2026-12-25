#include "Views.h"
#include "../core/MixTools.h"
#include "../core/DetecFx.h"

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
    if (t == "Capacitor" || t == "Pressure" || t == "Point" || t == "Galactic" || t == "ToTape") return Panel::Petrol;
    if (t == "Console Ch" || t == "Console Buss" || t == "Channel9" || t == "Buss Colors") return Panel::Grey;   // consoles: desk cream
    if (t == "Ensemble" || t == "Vibrato" || t == "Melt" || t == "MatrixVerb" || t == "TapeDelay" || t == "Air") return Panel::Navy;   // fx
    if (t == "Prism" || t == "Phase" || t == "Shift" || t == "Plate" || t == "Chamber" || t == "Verbity"
        || t == "Flutter" || t == "Chorus" || t == "Taps") return Panel::Navy;
    if (t == "Righteous" || t == "Desk" || t == "Coils" || t == "Interstage" || t == "EQ") return Panel::Grey;
    if (t == "Comp") return Panel::Black;
    if (t == "Alter" || t == "DeEss") return Panel::Petrol;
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
// EQ: the frequency response, drawn like a VFD trace
class EqCurve : public Component, private Timer
{
public:
    explicit EqCurve (EqModule& m) : eq (m) { startTimerHz (15); }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        paintVfd (g, r);
        auto a = r.reduced (10.f, 8.f);
        auto xOf = [&a] (double hz) { return a.getX() + (float) (std::log (hz / 20.0) / std::log (1000.0)) * a.getWidth(); };
        auto yOf = [&a] (double db) { return a.getCentreY() - (float) juce::jlimit (-15.0, 15.0, db) / 15.f * a.getHeight() * 0.5f; };
        g.setColour (col::teal.withAlpha (0.12f));
        for (double hz : { 100.0, 1000.0, 10000.0 }) g.drawVerticalLine ((int) xOf (hz), a.getY(), a.getBottom());
        g.drawHorizontalLine ((int) yOf (0.0), a.getX(), a.getRight());
        Path p;
        for (int i = 0; i <= 160; ++i)
        {
            const double hz = 20.0 * std::pow (1000.0, i / 160.0);
            const float x = xOf (hz), y = yOf (eq.responseDb (hz));
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (col::teal.withAlpha (0.3f)); g.strokePath (p, PathStrokeType (5.f));
        g.setColour (col::teal); g.strokePath (p, PathStrokeType (1.8f));
        g.setFont (vt (14.f)); g.setColour (col::teal.withAlpha (0.6f));
        g.drawText ("100", Rectangle<float> (xOf (100) + 3, a.getBottom() - 14, 40, 14), Justification::left, false);
        g.drawText ("1K", Rectangle<float> (xOf (1000) + 3, a.getBottom() - 14, 40, 14), Justification::left, false);
        g.drawText ("10K", Rectangle<float> (xOf (10000) + 3, a.getBottom() - 14, 40, 14), Justification::left, false);
    }
private:
    void timerCallback() override { repaint(); }
    EqModule& eq;
};

// compressors: gain reduction bar (amber) under the output level (teal)
class GrMeter : public Component, private Timer
{
public:
    GrMeter (std::atomic<float>& gr, std::atomic<float>& lvl) : reduction (gr), level (lvl) { startTimerHz (30); }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        paintVfd (g, r);
        auto a = r.reduced (12.f, 10.f);
        auto row = [&] (Rectangle<float> b, float frac, Colour c, const String& label, bool fromRight) {
            glowText (g, label, b.removeFromLeft (52.f), vt (16.f), c, Justification::centredLeft);
            g.setColour (c.withAlpha (0.12f)); g.fillRect (b.reduced (0, 4));
            const float w = b.getWidth() * juce::jlimit (0.f, 1.f, frac);
            g.setColour (c); g.fillRect (fromRight ? b.reduced (0, 4).removeFromRight (w) : b.reduced (0, 4).removeFromLeft (w));
        };
        const float h = a.getHeight() / 2.f;
        row (a.removeFromTop (h), shownGr / 20.f, col::amber, "GR", true);
        const float lvlDb = juce::Decibels::gainToDecibels (shownLvl, -60.f);
        row (a, (lvlDb + 60.f) / 60.f, col::teal, "OUT", false);
        glowText (g, "-" + String (shownGr, 1) + " DB", getLocalBounds().toFloat().reduced (14.f, 6.f).removeFromTop (18.f), vt (16.f), col::amber, Justification::centredRight);
    }
private:
    void timerCallback() override
    {
        const float gr = reduction.load(), lv = level.load();
        shownGr = gr > shownGr ? gr : shownGr * 0.9f + gr * 0.1f;
        shownLvl = lv > shownLvl ? lv : shownLvl * 0.85f + lv * 0.15f;
        repaint();
    }
    std::atomic<float>& reduction;
    std::atomic<float>& level;
    float shownGr = 0.f, shownLvl = 0.f;
};

ModuleView::ModuleView (AudioProcessorValueTreeState& st, Module& m, const String& pre, std::function<float (const String&)> mo)
    : modOffset (std::move (mo)), module (m), panel (panelFor (m.typeName()))
{
    if (modOffset) startTimerHz (20);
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
    else if (auto* e = dynamic_cast<EchoModule*> (&m))
    {
        escope = std::make_unique<EchoScope> (*e);
        addAndMakeVisible (*escope);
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
    else if (auto* eq = dynamic_cast<EqModule*> (&m))
    {
        custom = std::make_unique<EqCurve> (*eq);
        addAndMakeVisible (*custom);
    }
    else if (auto* comp = dynamic_cast<CompModule*> (&m))
    {
        custom = std::make_unique<GrMeter> (comp->reduction, m.meter);
        addAndMakeVisible (*custom);
    }
    else if (auto* crush = dynamic_cast<CrushModule*> (&m))
    {
        custom = std::make_unique<GrMeter> (crush->reduction, m.meter);
        addAndMakeVisible (*custom);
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
    line.setDefault (m.description().isNotEmpty() ? m.description() : m.typeName() + " - HOVER A CONTROL");
    addAndMakeVisible (line);
}

void ModuleView::timerCallback()
{
    auto update = [this] (Knob* k) {
        const float off = modOffset (k->slider.getProperties()["pid"].toString());
        const var old = k->slider.getProperties()["mod"];
        if (std::isnan (off)) { if (! old.isVoid()) { k->slider.getProperties().remove ("mod"); k->slider.repaint(); } return; }
        if (old.isVoid() || std::abs ((float) old - off) > 0.002f) { k->slider.getProperties().set ("mod", off); k->slider.repaint(); }
    };
    if (hero) update (hero.get());
    for (auto* k : knobs) update (k);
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
    const int rowsFit = jmax (1, (getHeight() - 42) / (kh + 4));
    const int cols = jlimit (4, 6, (knobs.size() + rowsFit - 1) / rowsFit);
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
        int y = 0;
        for (int i = 0; i < chips.size(); i += cols)
        {
            int lines = 1;
            for (int k = i; k < jmin (chips.size(), i + cols); ++k) lines = jmax (lines, chips[k]->lineCount ((float) mid.getWidth() / (float) cols - 8.f));
            for (int k = i; k < jmin (chips.size(), i + cols); ++k)
            {
                auto row = mid.withHeight (rowH * lines + (lines - 1) * 3).translated (0, y);
                if (cols == 2) row = (k % 2 == 0) ? row.withWidth (row.getWidth() / 2 - 4) : row.withTrimmedLeft (row.getWidth() / 2 + 4);
                chips[k]->setBounds (row);
            }
            y += rowH * lines + (lines - 1) * 3 + gap;
        }
        mid.removeFromTop (y);
    }
    if (steps)
    {
        rand->setBounds (mid.removeFromRight (56).withSizeKeepingCentre (56, 28));
        mid.removeFromRight (8);
        steps->setBounds (mid);
    }
    else if (scope)
        scope->setBounds (mid);
    else if (escope)
        escope->setBounds (mid);
    else if (custom)
    {
        custom->setVisible (mid.getHeight() >= 40);
        custom->setBounds (mid);
    }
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

// =================================================================== TypePicker
TypePicker::TypePicker (AudioProcessorValueTreeState& st, const String& pid)
{
    auto* root = getRootMenu();
    root->addItem (1, "EMPTY");
    for (auto& cat : moduleCategories())
    {
        PopupMenu sub;
        for (size_t t = 0; t < moduleTypes().size(); ++t)
            if (moduleCategory (moduleTypes()[t].id) == cat) sub.addItem ((int) t + 2, moduleTypes()[t].name.toUpperCase());
        if (sub.getNumItems() > 0) root->addSubMenu (cat, sub);
    }
    setTextWhenNothingSelected ("EMPTY");
    att = std::make_unique<ParameterAttachment> (*st.getParameter (pid),
        [this] (float v) { setSelectedId ((int) std::round (v) + 1, dontSendNotification); });
    onChange = [this] {
        if (getSelectedId() > 0) att->setValueAsCompleteGesture ((float) (getSelectedId() - 1));
        if (onPicked) onPicked();
    };
    att->sendInitialUpdate();
}

// =================================================================== SlotView
SlotView::SlotView (AudioProcessorValueTreeState& st, AudioProcessorValueTreeState& in, int idx, std::vector<std::unique_ptr<Module>>& mods,
                    std::function<void (int, int)> onSwap, std::function<float (const String&)> mo)
    : state (st), inner (in), index (idx), modules (mods), modFn (std::move (mo)),
      typeWatch (*st.getParameter ("s" + String (idx + 1) + "_type"), [this] (float v) { rebuild ((int) v); })
{
    const auto pre = "s" + String (idx + 1) + "_";
    picker = std::make_unique<TypePicker> (st, pre + "type");
    addAndMakeVisible (*picker);
    power = std::make_unique<LitKey> (st, pre + "on", "ON", Panel::Black, nullptr, String());
    addAndMakeVisible (*power);
    route = std::make_unique<ChoiceChips> (st, pre + "route", nullptr, String());
    addAndMakeVisible (*route);
    startTimerHz (8);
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
        view = std::make_unique<ModuleView> (inner, *modules[(size_t) type - 1], "s" + String (index + 1) + "_" + t.id + "_", modFn);
        addAndMakeVisible (*view);
        jmaxHeight = modules[(size_t) type - 1]->uiHeight();
    }
    if (onHeightChange) onHeightChange();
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
    auto label = side.removeFromTop (34.f);
    g.drawText ("SLOT " + String (index + 1), label, Justification::centred, false);
    g.setColour (col::cream.withAlpha (0.3f));   // grip: drag here to move the slot
    for (int k = 0; k < 3; ++k) g.fillRect (label.getX() + 8.f, label.getCentreY() - 4.f + k * 4.f, 8.f, 1.5f);
    if (parallel)
    {   // teal link to the slot above
        g.setColour (col::teal);
        g.fillRect (r.getX() + 34.f, r.getY() - 10.f, 4.f, 40.f);
        glowText (g, "PAR", Rectangle<float> (r.getX() + 2.f, r.getY() + 34.f, 32.f, 16.f), vt (16.f), col::teal, Justification::centred);
    }
    if (! view)
    {
        auto e = r.reduced (36.f, 0.f).withTrimmedLeft (96.f);
        paintPanel (g, e, Panel::Black);
        glowText (g, "EMPTY  -  PICK A MODULE ON THE LEFT", e.reduced (40.f, 90.f), vt (24.f), col::teal.withAlpha (0.6f), Justification::centred);
    }
}

void SlotView::paintOverChildren (Graphics& g)
{
    if (dragHover) { g.setColour (col::teal); g.drawRect (getLocalBounds().reduced (36, 0), 3); }
}

void SlotView::timerCallback()
{
    const bool p = state.getRawParameterValue ("s" + String (index + 1) + "_route")->load() > 0.5f && index > 0;
    if (p != parallel) { parallel = p; repaint(); }
}

void SlotView::mouseDrag (const MouseEvent& e)
{
    // drag starts on the SLOT label at the top of the side panel
    if (e.mouseDownPosition.y < 34 && e.mouseDownPosition.x > 36 && e.mouseDownPosition.x < 132)
        if (auto* c = DragAndDropContainer::findParentDragContainerFor (this))
            if (! c->isDragAndDropActive())
                c->startDragging ("detec-slot:" + String (index), this);
}

bool SlotView::isInterestedInDragSource (const SourceDetails& d)
{
    return d.description.toString().startsWith ("detec-slot:") && d.description.toString().fromFirstOccurrenceOf (":", false, false).getIntValue() != index;
}

void SlotView::itemDropped (const SourceDetails& d)
{
    dragHover = false; repaint();
    if (onMove) onMove (d.description.toString().fromFirstOccurrenceOf (":", false, false).getIntValue(), index);
}

void SlotView::resized()
{
    auto r = getLocalBounds().reduced (36, 0);
    auto side = r.removeFromLeft (96).reduced (10, 0);
    side.removeFromTop (34);
    picker->setBounds (side.removeFromTop (24));
    side.removeFromTop (12);
    power->setBounds (side.removeFromTop (76));
    side.removeFromTop (8);
    auto mv = side.removeFromTop (24);
    up.setBounds (mv.removeFromLeft (mv.getWidth() / 2 - 2));
    down.setBounds (mv.removeFromRight (mv.getWidth() - 4));
    side.removeFromTop (8);
    route->setBounds (side.removeFromTop (22));
    route->setVisible (index > 0);
    if (view) view->setBounds (r);
}

// =================================================================== EchoScope
void EchoScope::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    paintVfd (g, r);
    auto in = r.reduced (12.f, 8.f);
    const int mode = echo.shownMode.load(), styleIdx = echo.shownStyle.load(), div = echo.shownDiv.load();
    const float msL = echo.shownMsL.load(), msR = echo.shownMsR.load(), fb = jmin (1.1f, echo.shownFb.load());
    auto head = in.removeFromTop (20.f);
    const String timeText = div >= 0 ? EchoModule::divName (div) + "  " + String (roundToInt (msL)) + " MS" : String (roundToInt (msL)) + " MS";
    glowText (g, String (EchoModule::styles[styleIdx].name).toUpperCase() + "  -  " + timeText, head, vt (19.f), col::teal, Justification::centredLeft);
    static const char* modes[] = { "SINGLE", "DUAL", "PING", "RHYTHM" };
    glowText (g, mode == 1 ? "R " + String (roundToInt (msR)) + " MS" : String (modes[jlimit (0, 3, mode)]), head, vt (19.f), col::amber, Justification::centredRight);
    in.removeFromTop (4.f);
    const float cy = in.getCentreY(), h = in.getHeight() * 0.45f;
    g.setColour (col::teal.withAlpha (0.25f)); g.drawHorizontalLine ((int) cy, in.getX(), in.getRight());
    glowText (g, "L", in.withWidth (14.f).withHeight (16.f), vt (16.f), col::teal.withAlpha (0.6f), Justification::topLeft);
    glowText (g, "R", in.withWidth (14.f).withTrimmedTop (in.getHeight() - 16.f), vt (16.f), col::teal.withAlpha (0.6f), Justification::bottomLeft);
    // time axis: show ~4 repeats (or 2 rhythm cycles)
    const float span = mode == 3 ? msL * 2.f : jmax (msL, msR) * 4.5f;
    auto xFor = [&] (float ms) { return in.getX() + 18.f + (in.getWidth() - 24.f) * jmin (1.f, ms / span); };
    auto tap = [&] (float ms, float lvl, bool up) {
        const float x = xFor (ms);
        const float y2 = up ? cy - h * lvl : cy + h * lvl;
        g.setColour (col::teal.withAlpha (0.3f)); g.drawLine (x, cy, x, y2, 5.f);
        g.setColour (col::teal); g.drawLine (x, cy, x, y2, 2.f);
    };
    if (mode == 3)
    {
        const auto& p = EchoModule::patterns[jlimit (0, 7, echo.shownPattern.load())];
        for (int rep = 0; rep < 2; ++rep)
            for (int k = 0; k < p.n; ++k)
            {
                const float lvl = p.lvl[k] * std::pow (jmax (0.05f, fb), (float) rep);
                const float ms = msL * (rep + p.pos[k]);
                tap (ms, lvl, k % 2 == 0); tap (ms, lvl * 0.7f, k % 2 == 1);
            }
    }
    else
    {
        float tl = 0.f, tr = 0.f, a = 1.f;
        for (int k = 1; k <= 12; ++k, a *= fb)
        {
            if (mode == 2)
            {   // ping-pong alternates: L at msL, R at msL+msR, L ...
                const float t = (k % 2 == 1) ? (tl += (k == 1 ? msL : msR)) : (tl += msL);
                tap (t, a, k % 2 == 1);
            }
            else
            {
                tl += msL; tr += mode == 1 ? msR : msL;
                tap (tl, a, true); tap (tr, a, false);
            }
            if (a < 0.03f) break;
        }
    }
}
} // namespace detec::ui
