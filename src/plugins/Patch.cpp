#include "Patch.h"

namespace detec
{
using namespace juce;

static const double modBeats[] = { 4.0, 2.0, 1.0, 0.5, 0.25, 2.0 / 3.0, 1.0 / 3.0, 8.0, 16.0 };

static AudioProcessorValueTreeState::ParameterLayout patchLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    StringArray typeNames { "Empty" };
    for (auto& t : moduleTypes()) typeNames.add (t.name);
    for (int k = 0; k < PatchProcessor::numNodes; ++k)
    {
        const auto pre = "n" + String (k + 1) + "_";
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { pre + "type", 1 }, "Node " + String (k + 1) + " Module", typeNames, 0));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { pre + "on", 1 }, "Node " + String (k + 1) + " On", true));
        for (auto& t : moduleTypes()) t.make()->addParams (l, pre + t.id + "_");
    }
    for (int m = 0; m < PatchProcessor::numMods; ++m)
    {
        const auto pre = "m" + String (m + 1) + "_";
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { pre + "type", 1 }, "Mod " + String (m + 1) + " Type", StringArray { "LFO", "Follow", "Random" }, m == 1 ? 1 : (m == 2 ? 2 : 0)));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { pre + "rate", 1 }, "Mod " + String (m + 1) + " Rate",
                                                      StringArray { "1/1", "1/2", "1/4", "1/8", "1/16", "1/4T", "1/8T", "2/1", "4/1" }, 2));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { pre + "shape", 1 }, "Mod " + String (m + 1) + " Shape",
                                                      StringArray { "Sine", "Tri", "Saw", "Square", "Step" }, 0));
    }
    for (int r = 0; r < PatchProcessor::numRoutes; ++r)
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "r" + String (r + 1) + "_amt", 1 }, "Mod Cable " + String (r + 1) + " Amount",
                                                      NormalisableRange<float> (-1.f, 1.f), 0.5f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "patch_mix", 1 }, "Patch Mix", NormalisableRange<float> (0.f, 1.f), 1.f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "patch_out", 1 }, "Patch Output", NormalisableRange<float> (-24.f, 12.f), 0.f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")));
    return l;
}

PatchProcessor::PatchProcessor() : DetecProcessor (patchLayout())
{
    for (int k = 0; k < numNodes; ++k)
    {
        for (auto& t : moduleTypes())
        {
            auto m = t.make();
            m->bind (state, "n" + String (k + 1) + "_" + t.id + "_");
            nodes[(size_t) k].push_back (std::move (m));
        }
        inMask[(size_t) k] = 0;
    }
    applyPatchPreset (0);
}

void PatchProcessor::prepareToPlay (double s, int block)
{
    sr = s;
    const int ch = jmax (2, getTotalNumOutputChannels());
    for (auto& node : nodes) for (auto& m : node) m->prepare ({ s, (uint32) block, (uint32) ch });
    for (auto& b : nodeOut) { b.setSize (ch, block); b.clear(); }
    nodeIn.setSize (ch, block); inCopy.setSize (ch, block);
    outGain.reset (s, 0.02); mix.reset (s, 0.02);
}

// ------------------------------------------------------------------ cables
void PatchProcessor::toggleCable (int src, int dest)
{
    const uint32_t bit = 1u << (uint32_t) (src + 1);
    auto& mask = dest >= numNodes ? outMask : inMask[(size_t) dest];
    mask.store (mask.load() ^ bit);
}

bool PatchProcessor::hasCable (int src, int dest) const
{
    const uint32_t bit = 1u << (uint32_t) (src + 1);
    return ((dest >= numNodes ? outMask.load() : inMask[(size_t) dest].load()) & bit) != 0;
}

void PatchProcessor::clearInputs (int dest) { (dest >= numNodes ? outMask : inMask[(size_t) dest]).store (0); }

// ------------------------------------------------------------------ mod cables
int PatchProcessor::addRoute (int src, const String& paramId)
{
    // paramId looks like "n3_filter_cutoff"
    if (! paramId.startsWith ("n")) return -1;
    const int node = paramId.substring (1).getIntValue() - 1;
    if (node < 0 || node >= numNodes) return -1;
    const auto rest = paramId.fromFirstOccurrenceOf ("_", false, false);
    for (size_t t = 0; t < moduleTypes().size(); ++t)
    {
        const auto& id = moduleTypes()[t].id;
        if (! rest.startsWith (id + "_")) continue;
        const auto key = rest.substring (id.length() + 1);
        const auto& keys = nodes[(size_t) node][t]->paramKeys();
        const int ki = (int) (std::find (keys.begin(), keys.end(), key) - keys.begin());
        if (ki >= (int) keys.size()) continue;
        if (ki < 0) continue;
        for (int r = 0; r < numRoutes; ++r)
            if (routes[(size_t) r].src.load() < 0)
            {
                routes[(size_t) r].node = node; routes[(size_t) r].type = (int) t; routes[(size_t) r].key = ki;
                routes[(size_t) r].src = src;
                return r;
            }
    }
    return -1;
}

void PatchProcessor::removeRoute (int r) { routes[(size_t) r].src = -1; }

String PatchProcessor::routeLabel (int r) const
{
    const auto& rt = routes[(size_t) r];
    if (rt.src.load() < 0) return {};
    const auto& keys = nodes[(size_t) rt.node.load()][(size_t) rt.type.load()]->paramKeys();
    const int ki = rt.key.load();
    return "M" + String (rt.src.load() + 1) + " > N" + String (rt.node.load() + 1) + " "
           + moduleTypes()[(size_t) rt.type.load()].name.toUpperCase() + " " + (ki >= 0 && ki < (int) keys.size() ? keys[(size_t) ki].toUpperCase() : String());
}

// ------------------------------------------------------------------ modulation sources
float PatchProcessor::computeMod (int m, double ppq, bool playing, float level, int n)
{
    const auto pre = "m" + String (m + 1) + "_";
    const int type = (int) state.getRawParameterValue (pre + "type")->load();
    const int shape = (int) state.getRawParameterValue (pre + "shape")->load();
    const double beats = modBeats[jlimit (0, 8, (int) state.getRawParameterValue (pre + "rate")->load())];
    const double ph = ppq / beats;
    if (type == 1)
    {   // follow: envelope of the patch input, 0..1
        const float a = std::exp (-(float) n / (0.01f * (float) sr)), r = std::exp (-(float) n / (0.25f * (float) sr));
        const float x = jmin (1.f, level * 3.f);
        env[(size_t) m] = x > env[(size_t) m] ? x + a * (env[(size_t) m] - x) : x + r * (env[(size_t) m] - x);
        return env[(size_t) m];
    }
    if (type == 2)
    {   // random: new value per step; "Step" holds, other shapes glide
        const auto step = (long long) std::floor (ph);
        if (step != randStep[(size_t) m]) { randStep[(size_t) m] = step; randTarget[(size_t) m] = rng.nextFloat() * 2.f - 1.f; }
        if (shape == 4) randHeld[(size_t) m] = randTarget[(size_t) m];
        else randHeld[(size_t) m] += (randTarget[(size_t) m] - randHeld[(size_t) m]) * 0.15f;
        return randHeld[(size_t) m];
    }
    (void) playing;
    const double x = ph - std::floor (ph);
    switch (shape)
    {
        case 0: return (float) std::sin (x * MathConstants<double>::twoPi);
        case 1: return (float) (x < .5 ? x * 4 - 1 : 3 - x * 4);
        case 2: return (float) (1 - x * 2);
        case 3: return x < .5 ? 1.f : -1.f;
        default:
        {
            const auto step = (long long) std::floor (ph * 4.0);
            if (step != randStep[(size_t) m]) { randStep[(size_t) m] = step; randHeld[(size_t) m] = rng.nextFloat() * 2.f - 1.f; }
            return randHeld[(size_t) m];
        }
    }
}

// ------------------------------------------------------------------ audio
void PatchProcessor::processBlock (AudioBuffer<float>& b, MidiBuffer&)
{
    ScopedNoDenormals nd;
    const auto t = readTime (getPlayHead());
    const int n = b.getNumSamples(), chans = jmin (b.getNumChannels(), nodeIn.getNumChannels());
    if (n > nodeIn.getNumSamples()) return;
    for (int c = 0; c < chans; ++c) inCopy.copyFrom (c, 0, b, c, 0, n);
    float level = 0.f;
    for (int c = 0; c < chans; ++c) level = jmax (level, b.getMagnitude (c, 0, n));

    const double ppq = t.playing ? t.ppq : freePpq;
    float mv[numMods];
    for (int m = 0; m < numMods; ++m) { mv[m] = computeMod (m, ppq, t.playing, level, n); modValue[(size_t) m] = mv[m]; }
    if (! t.playing) freePpq += t.bpm / 60.0 / sr * n;

    // mod cables into the modules
    for (auto& node : nodes) for (auto& m : node) m->clearMod();
    for (int r = 0; r < numRoutes; ++r)
    {
        const auto& rt = routes[(size_t) r];
        const int src = rt.src.load();
        if (src < 0) continue;
        const int node = rt.node.load(), type = rt.type.load();
        if (nodeType (node) != type + 1) continue;
        const float amt = state.getRawParameterValue ("r" + String (r + 1) + "_amt")->load();
        nodes[(size_t) node][(size_t) type]->addMod (rt.key.load(), mv[src] * amt * 0.5f);
    }

    // nodes in order; a cable from a later node (or itself) carries last block's audio = feedback
    for (int k = 0; k < numNodes; ++k)
    {
        const uint32_t mask = inMask[(size_t) k].load();
        const int type = nodeType (k);
        nodeIn.clear();
        int count = 0;
        if (mask & 1u) { for (int c = 0; c < chans; ++c) nodeIn.addFrom (c, 0, inCopy, c, 0, n); ++count; }
        for (int j = 0; j < numNodes; ++j)
            if (mask & (1u << (uint32_t) (j + 1))) { for (int c = 0; c < chans; ++c) nodeIn.addFrom (c, 0, nodeOut[(size_t) j], c, 0, n); ++count; }
        if (count > 1) nodeIn.applyGain (0, n, 1.f / (float) count);
        // keep feedback loops from blowing up
        for (int c = 0; c < chans; ++c)
        {
            auto* d = nodeIn.getWritePointer (c);
            for (int i = 0; i < n; ++i) if (std::abs (d[i]) > 1.5f) d[i] = 1.5f * std::tanh (d[i] / 1.5f);
        }
        auto& out = nodeOut[(size_t) k];
        for (int c = 0; c < chans; ++c) out.copyFrom (c, 0, nodeIn, c, 0, n);
        const bool on = state.getRawParameterValue ("n" + String (k + 1) + "_on")->load() > 0.5f;
        if (type > 0 && on && count > 0)
        {
            AudioBuffer<float> view (out.getArrayOfWritePointers(), chans, n);
            nodes[(size_t) k][(size_t) type - 1]->process (view, t);
        }
    }

    // output: sum of cabled nodes (and/or the dry input)
    const uint32_t om = outMask.load();
    AudioBuffer<float> wet (nodeIn.getArrayOfWritePointers(), chans, n);
    wet.clear();
    int count = 0;
    if (om & 1u) { for (int c = 0; c < chans; ++c) wet.addFrom (c, 0, inCopy, c, 0, n); ++count; }
    for (int j = 0; j < numNodes; ++j)
        if (om & (1u << (uint32_t) (j + 1))) { for (int c = 0; c < chans; ++c) wet.addFrom (c, 0, nodeOut[(size_t) j], c, 0, n); ++count; }
    if (count > 1) wet.applyGain (1.f / std::sqrt ((float) count));
    outGain.setTargetValue (Decibels::decibelsToGain (state.getRawParameterValue ("patch_out")->load()));
    mix.setTargetValue (state.getRawParameterValue ("patch_mix")->load());
    for (int i = 0; i < n; ++i)
    {
        const float g = outGain.getNextValue(), mx = mix.getNextValue();
        for (int c = 0; c < chans; ++c)
        {
            float y = (inCopy.getSample (c, i) * (1.f - mx) + wet.getSample (c, i) * mx) * g;
            if (std::abs (y) > 0.9f) y = (y > 0 ? 1.f : -1.f) * (0.9f + 0.1f * std::tanh ((std::abs (y) - 0.9f) * 10.f));
            b.setSample (c, i, y);
        }
    }
}

// ------------------------------------------------------------------ state (graph lives beside the parameters)
void PatchProcessor::getStateInformation (MemoryBlock& dest)
{
    auto st = state.copyState();
    ValueTree g ("graph");
    for (int k = 0; k < numNodes; ++k) g.setProperty ("in" + String (k), (int) inMask[(size_t) k].load(), nullptr);
    g.setProperty ("out", (int) outMask.load(), nullptr);
    for (int r = 0; r < numRoutes; ++r)
    {
        const auto& rt = routes[(size_t) r];
        if (rt.src.load() < 0) continue;
        ValueTree rv ("route");
        rv.setProperty ("slot", r, nullptr);
        rv.setProperty ("src", rt.src.load(), nullptr);
        rv.setProperty ("node", rt.node.load(), nullptr);
        rv.setProperty ("module", moduleTypes()[(size_t) rt.type.load()].id, nullptr);
        rv.setProperty ("key", nodes[0][(size_t) rt.type.load()]->paramKeys()[(size_t) rt.key.load()], nullptr);
        g.appendChild (rv, nullptr);
    }
    st.removeChild (st.getChildWithName ("graph"), nullptr);
    st.appendChild (g, nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary (*xml, dest);
}

void PatchProcessor::setStateInformation (const void* d, int size)
{
    auto xml = getXmlFromBinary (d, size);
    if (xml == nullptr) return;
    auto st = ValueTree::fromXml (*xml);
    auto g = st.getChildWithName ("graph");
    state.replaceState (st);
    if (! g.isValid()) return;
    for (int k = 0; k < numNodes; ++k) inMask[(size_t) k] = (uint32_t) (int) g.getProperty ("in" + String (k), 0);
    outMask = (uint32_t) (int) g.getProperty ("out", 0);
    for (auto& rt : routes) rt.src = -1;
    for (const auto& rv : g)
        if (rv.hasType ("route"))
        {
            const int r = rv.getProperty ("slot");
            const auto id = "n" + String ((int) rv.getProperty ("node") + 1) + "_" + rv.getProperty ("module").toString() + "_" + rv.getProperty ("key").toString();
            const int got = addRoute ((int) rv.getProperty ("src"), id);
            if (got >= 0 && got != r && r >= 0 && r < numRoutes && routes[(size_t) r].src.load() < 0)
            {   // keep the original slot so its amount parameter still matches
                routes[(size_t) r].node = routes[(size_t) got].node.load(); routes[(size_t) r].type = routes[(size_t) got].type.load();
                routes[(size_t) r].key = routes[(size_t) got].key.load(); routes[(size_t) r].src = routes[(size_t) got].src.load();
                routes[(size_t) got].src = -1;
            }
        }
}

// ------------------------------------------------------------------ patch presets
// in/out masks: bit 0 = patch input, bit k = node k (1-based). Mod: {type 0 LFO 1 Follow 2 Random, rate idx, shape idx}
static constexpr uint32_t IN = 1u;
static constexpr uint32_t N (int k) { return 1u << k; }

const std::vector<PatchProcessor::PatchPreset>& PatchProcessor::patchPresets()
{
    static const std::vector<PatchPreset> p {
        { "CHAIN",
          { { { "drive", "dUSt" }, { "filter", "WOBBLE 8THS" }, { "echo", "PING 8THS" }, { "", "" }, { "", "" }, { "", "" }, { "", "" }, { "", "" } } },
          { IN, N (1), N (2), 0, 0, 0, 0, 0 }, N (3), {},
          { { { 0, 2, 0 }, { 1, 2, 0 }, { 2, 4, 4 }, { 0, 1, 1 } } } },
        { "SPLIT BANDS",
          { { { "filter", "DARK STATIC" }, { "filter", "THIN HIGHPASS" }, { "drive", "SMASH" }, { "echo", "DUB SPACE" }, { "", "" }, { "", "" }, { "", "" }, { "", "" } } },
          { IN, IN, N (2), N (1), 0, 0, 0, 0 }, N (3) | N (4), {},
          { { { 0, 2, 0 }, { 1, 2, 0 }, { 2, 4, 4 }, { 0, 1, 1 } } } },
        { "PARALLEL ECHOES",
          { { { "echo", "SLAPBACK" }, { "echo", "GALLOP RHYTHM" }, { "echo", "DUB SPACE" }, { "", "" }, { "", "" }, { "", "" }, { "", "" }, { "", "" } } },
          { IN, IN, IN, 0, 0, 0, 0, 0 }, N (1) | N (2) | N (3), {},
          { { { 0, 2, 0 }, { 1, 2, 0 }, { 2, 4, 4 }, { 0, 1, 1 } } } },
        { "MOD STORM",
          { { { "drive", "tAPE" }, { "gate", "CLASSIC 16THS" }, { "filter", "SLOW SWEEP" }, { "echo", "DOTTED LEAD" }, { "", "" }, { "", "" }, { "", "" }, { "", "" } } },
          { IN, N (1), N (2), N (3), 0, 0, 0, 0 }, N (4),
          { { 0, 2, "cutoff", .7f }, { 2, 3, "feedback", .35f }, { 1, 0, "drive", .5f }, { 3, 1, "depth", -.8f } },
          { { { 0, 2, 0 }, { 1, 2, 0 }, { 2, 4, 4 }, { 0, 6, 3 } } } },
        { "FEEDBACK GARDEN",
          { { { "echo", "SHORT ROOM" }, { "filter", "RANDOM BUBBLES" }, { "pan", "RANDOM DOTS" }, { "", "" }, { "", "" }, { "", "" }, { "", "" }, { "", "" } } },
          { IN | N (3), N (1), N (2), 0, 0, 0, 0, 0 }, N (1) | N (3),
          { { 0, 1, "cutoff", .6f } },
          { { { 0, 1, 1 }, { 1, 2, 0 }, { 2, 4, 4 }, { 0, 1, 1 } } } },
        { "GLITCH LOOP",
          { { { "gate", "STUTTER" }, { "echo", "STUTTER TAPS" }, { "filter2", "CROSS STEPS" }, { "", "" }, { "", "" }, { "", "" }, { "", "" }, { "", "" } } },
          { IN | N (2), N (1), N (2), 0, 0, 0, 0, 0 }, N (3),
          { { 2, 1, "feedback", .3f }, { 0, 2, "cuta", .5f } },
          { { { 0, 1, 2 }, { 1, 2, 0 }, { 2, 4, 4 }, { 0, 1, 1 } } } },
        { "SINGING NETWORK",
          { { { "filter", "SINGING STEPS" }, { "echo", "DOTTED LEAD" }, { "filter2", "ROBOT CHOIR" }, { "pan", "8TH BOUNCE" }, { "", "" }, { "", "" }, { "", "" }, { "", "" } } },
          { IN, N (1), IN, N (2) | N (3), 0, 0, 0, 0 }, N (4),
          { { 0, 0, "reso", .15f }, { 1, 2, "cuta", .4f } },
          { { { 0, 0, 0 }, { 1, 2, 0 }, { 2, 4, 4 }, { 0, 1, 1 } } } },
    };
    return p;
}

void PatchProcessor::applyPatchPreset (int i)
{
    const int n = (int) patchPresets().size();
    currentPreset = (i % n + n) % n;
    const auto& pp = patchPresets()[(size_t) currentPreset];
    auto set = [this] (const String& id, float v) {
        if (auto* prm = state.getParameter (id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); } };
    for (int k = 0; k < numNodes; ++k)
    {
        const String modId = pp.nodes[(size_t) k].first, presetName = pp.nodes[(size_t) k].second;
        int type = 0;
        for (size_t t = 0; t < moduleTypes().size(); ++t) if (moduleTypes()[t].id == modId) type = (int) t + 1;
        const auto pre = "n" + String (k + 1) + "_";
        set (pre + "type", (float) type);
        set (pre + "on", 1.f);
        if (type > 0)
        {
            auto& m = *nodes[(size_t) k][(size_t) type - 1];
            const auto list = m.presets();
            for (size_t q = 0; q < list.size(); ++q) if (list[q].name == presetName) m.applyPreset (state, pre + modId + "_", (int) q);
        }
        inMask[(size_t) k] = pp.in[(size_t) k];
    }
    outMask = pp.out;
    for (int m = 0; m < numMods; ++m)
    {
        const auto pre = "m" + String (m + 1) + "_";
        set (pre + "type", (float) pp.mods[(size_t) m][0]);
        set (pre + "rate", (float) pp.mods[(size_t) m][1]);
        set (pre + "shape", (float) pp.mods[(size_t) m][2]);
    }
    for (auto& rt : routes) rt.src = -1;
    for (auto& rd : pp.routes)
    {
        const int typeIdx = nodeType (rd.node) - 1;
        if (typeIdx < 0) continue;
        const int r = addRoute (rd.src, "n" + String (rd.node + 1) + "_" + moduleTypes()[(size_t) typeIdx].id + "_" + rd.key);
        if (r >= 0) set ("r" + String (r + 1) + "_amt", rd.amount);
    }
}
} // namespace detec
