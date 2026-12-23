#include "Module.h"

namespace detec
{
void Module::addParams (juce::AudioProcessorValueTreeState::ParameterLayout& l, const juce::String& pre) const
{
    using namespace juce;
    const auto modName = typeName();
    for (auto& s : specs())
    {
        const ParameterID id { pre + s.key, 1 };
        const auto name = pre.isEmpty() ? s.name : pre.toUpperCase().trimCharactersAtEnd ("_") + " " + modName + " " + s.name;
        if (s.kind == ParamSpec::Float)
        {
            NormalisableRange<float> r (s.lo, s.hi);
            if (s.centre > 0) r.setSkewForCentre (s.centre);
            l.add (std::make_unique<AudioParameterFloat> (id, name, r, s.def, AudioParameterFloatAttributes().withLabel (s.unit)));
        }
        else if (s.kind == ParamSpec::Choice)
            l.add (std::make_unique<AudioParameterChoice> (id, name, s.choices, (int) s.def));
        else
            l.add (std::make_unique<AudioParameterBool> (id, name, s.def > 0.5f));
    }
}

void Module::bind (juce::AudioProcessorValueTreeState& st, const juce::String& pre)
{
    prefix = pre;
    for (auto& s : specs())
    {
        raw[s.key] = st.getRawParameterValue (pre + s.key);
        keys.push_back (s.key);
        mod[s.key] = 0.f;
        if (auto* prm = st.getParameter (pre + s.key)) ranges[s.key] = prm->getNormalisableRange();
    }
}

void Module::applyPreset (juce::AudioProcessorValueTreeState& st, const juce::String& pre, int index) const
{
    const auto list = presets();
    if (list.empty()) return;
    const auto& ps = list[(size_t) juce::jlimit (0, (int) list.size() - 1, index)];
    for (auto& s : specs())
        if (auto* prm = st.getParameter (pre + s.key))
        {
            float v = s.def;
            for (auto& [k, val] : ps.values) if (k == s.key) v = val;
            prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture();
        }
}

float Module::p (const juce::String& key) const
{
    auto it = raw.find (key);
    jassert (it != raw.end() && it->second != nullptr);
    const float v = it->second->load();
    auto m = mod.find (key);
    if (m == mod.end() || m->second == 0.f) return v;
    const auto& r = ranges.at (key);   // modulate in the knob's own (skewed) travel, like turning it
    return r.convertFrom0to1 (juce::jlimit (0.f, 1.f, r.convertTo0to1 (juce::jlimit (r.start, r.end, v)) + m->second));
}

void Module::updateMeter (const juce::AudioBuffer<float>& b)
{
    float pk = 0.f;
    for (int c = 0; c < b.getNumChannels(); ++c)
        pk = juce::jmax (pk, b.getMagnitude (c, 0, b.getNumSamples()));
    const float m = meter.load();
    meter.store (pk > m ? pk : m * 0.9f + pk * 0.1f);
}
} // namespace detec
