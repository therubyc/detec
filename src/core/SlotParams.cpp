#include "SlotParams.h"

namespace detec
{
using namespace juce;

static AudioProcessorValueTreeState::ParameterLayout innerLayout (const String& letter, int count)
{
    AudioProcessorValueTreeState::ParameterLayout l;
    for (int s = 0; s < count; ++s)
        for (auto& t : moduleTypes())
            t.make()->addParams (l, letter + String (s + 1) + "_" + t.id + "_");
    return l;
}

InnerState::InnerState (const String& letter, int count) : state (dummy, nullptr, "INNER", innerLayout (letter, count)) {}

void InnerState::loadLegacy (const ValueTree& host)
{
    for (int i = 0; i < host.getNumChildren(); ++i)
    {
        auto c = host.getChild (i);
        if (! c.hasType ("PARAM")) continue;
        if (auto* prm = state.getParameter (c["id"].toString()))
            prm->setValueNotifyingHost (prm->convertTo0to1 ((float) c["value"]));
    }
}

// ------------------------------------------------------------------ MacroParam
MacroParam::MacroParam (const String& id, const String& fallback)
    : AudioParameterFloat (ParameterID { id, 1 }, fallback, NormalisableRange<float> (0.f, 1.f), 0.f) {}

String MacroParam::getName (int maxLen) const
{
    if (auto* t = target.load()) return (slotTag + t->getName (64).fromFirstOccurrenceOf (" ", false, false)).substring (0, maxLen);
    return AudioParameterFloat::getName (maxLen);
}

String MacroParam::getText (float v, int maxLen) const
{
    if (auto* t = target.load())
    {
        String s;
        if (dynamic_cast<AudioParameterFloat*> (t) != nullptr)
        {   // compact number: 1200 Hz, 12.5 ms, 0.35
            const float x = t->convertFrom0to1 (v), a = std::abs (x);
            s = String (x, a >= 100.f ? 0 : (a >= 10.f ? 1 : 2));
        }
        else s = t->getText (v, maxLen);
        if (t->getLabel().isNotEmpty()) s << " " << t->getLabel();
        return s;
    }
    return "-";
}

// ------------------------------------------------------------------ SlotParams
static AudioProcessorParameter* base (MacroParam* m) { return m; }   // getValue/setValue are private in AudioParameterFloat
int SlotParams::numMacros()
{
    static const int n = [] {
        size_t m = 0;
        for (auto& t : moduleTypes()) m = std::max (m, t.make()->specs().size());
        return (int) m;
    }();
    return n;
}

void SlotParams::addMacros (AudioProcessorValueTreeState::ParameterLayout& l, const String& pre, const String& tag)
{
    for (int k = 0; k < numMacros(); ++k)
        l.add (std::make_unique<MacroParam> (macroId (pre, k), tag + "P" + String (k + 1)));
}

SlotParams::SlotParams (const String& p, AudioProcessorValueTreeState& host, AudioProcessorValueTreeState& inner)
    : pre (p), typeParam (host.getRawParameterValue (p + "type")), last ((size_t) numMacros())
{
    const auto tag = pre.toUpperCase().upToFirstOccurrenceOf ("_", false, false) + " ";
    for (int k = 0; k < numMacros(); ++k)
    {
        auto* m = dynamic_cast<MacroParam*> (host.getParameter (macroId (pre, k)));
        jassert (m != nullptr);
        m->slotTag = tag;
        macros.push_back (m);
        last[(size_t) k] = 0.f;
    }
    perType.resize (moduleTypes().size() + 1);
    for (size_t t = 0; t < moduleTypes().size(); ++t)
    {
        const auto specs = moduleTypes()[t].make()->specs();
        for (size_t k = 0; k < specs.size(); ++k)
            if (auto* prm = inner.getParameter (pre + moduleTypes()[t].id + "_" + specs[k].key))
            {
                perType[t + 1].push_back (prm);
                where[prm->getParameterIndex()] = { (int) t + 1, (int) k };
                prm->addListener (this);
            }
    }
    startTimerHz (8);
}

SlotParams::~SlotParams()
{
    stopTimer();
    cancelPendingUpdate();
    for (auto& list : perType) for (auto* prm : list) prm->removeListener (this);
}

void SlotParams::checkType()
{
    const int t = currentType();
    int old = lastType.load();
    if (t == old || ! lastType.compare_exchange_strong (old, t)) return;
    // freeze: until the macros hold the new module's values, nothing flows host -> inner
    for (size_t k = 0; k < macros.size(); ++k) last[k] = base (macros[k])->getValue();
    triggerAsyncUpdate();
}

void SlotParams::process()
{
    checkType();
    const int t = lastType.load();
    if (t <= 0 || t >= (int) perType.size() || isUpdatePending()) return;
    const auto& list = perType[(size_t) t];
    for (size_t k = 0; k < list.size() && k < macros.size(); ++k)
    {
        const float mv = base (macros[k])->getValue();
        if (mv == last[k].load()) continue;
        last[k] = mv;                                // host automation moved the macro
        list[k]->setValue (mv);
        list[k]->sendValueChangedMessageToListeners (mv);
    }
}

void SlotParams::refresh()
{
    lastType = -1;
    checkType();
}

void SlotParams::handleAsyncUpdate()
{
    const int t = lastType.load();
    const auto* list = (t > 0 && t < (int) perType.size()) ? &perType[(size_t) t] : nullptr;
    for (size_t k = 0; k < macros.size(); ++k)
    {
        RangedAudioParameter* tgt = (list != nullptr && k < list->size()) ? (*list)[k] : nullptr;
        macros[k]->target = tgt;
        const float v = tgt != nullptr ? tgt->getValue() : 0.f;
        last[k] = v;
        if (std::abs (base (macros[k])->getValue() - v) > 1.0e-6f) macros[k]->setValueNotifyingHost (v);
    }
    if (onInfoChanged) onInfoChanged();
}

// a knob or preset changed an inner control -> tell the host through the macro
void SlotParams::parameterValueChanged (int index, float v)
{
    const auto it = where.find (index);
    if (it == where.end() || it->second.first != lastType.load() || isUpdatePending()) return;
    const auto k = (size_t) it->second.second;
    if (k >= macros.size() || std::abs (base (macros[k])->getValue() - v) < 1.0e-6f) return;   // came from the macro itself
    last[k] = v;
    if (MessageManager::getInstance()->isThisTheMessageThread()) macros[k]->setValueNotifyingHost (v);
    else { base (macros[k])->setValue (v); }
}

void SlotParams::parameterGestureChanged (int index, bool starting)
{
    const auto it = where.find (index);
    if (it == where.end() || it->second.first != lastType.load()) return;
    const auto k = (size_t) it->second.second;
    if (k >= macros.size()) return;
    if (starting) macros[k]->beginChangeGesture(); else macros[k]->endChangeGesture();
}
} // namespace detec
