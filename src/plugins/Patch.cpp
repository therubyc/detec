#include "Patch.h"

namespace detec
{
using namespace juce;

static AudioProcessorValueTreeState::ParameterLayout patchLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    StringArray typeNames { "Empty" };
    for (auto& t : moduleTypes()) typeNames.add (t.name);
    for (int k = 0; k < PatchProcessor::numNodes; ++k)
    {
        const auto pre = "n" + String (k + 1) + "_";
        const auto nm = "Node " + String (k + 1) + " ";
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { pre + "type", 1 }, nm + "Module", typeNames, 0));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { pre + "on", 1 }, nm + "On", true));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { pre + "level", 1 }, nm + "Level", NormalisableRange<float> (-24.f, 12.f), 0.f,
                                                      AudioParameterFloatAttributes().withLabel ("dB")));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { pre + "pan", 1 }, nm + "Pan", NormalisableRange<float> (-1.f, 1.f), 0.f));
        SlotParams::addMacros (l, pre, "N" + String (k + 1) + " ");   // the current module's controls
    }
    ModEngine::addParams (l);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "patch_in", 1 }, "Patch Input", NormalisableRange<float> (-24.f, 12.f), 0.f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "patch_mix", 1 }, "Patch Mix", NormalisableRange<float> (0.f, 1.f), 1.f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "patch_out", 1 }, "Patch Output", NormalisableRange<float> (-24.f, 12.f), 0.f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")));
    return l;
}

PatchProcessor::PatchProcessor() : DetecProcessor (patchLayout())
{
    inner = std::make_unique<InnerState> ("n", numNodes);
    for (int k = 0; k < numNodes; ++k)
    {
        for (auto& t : moduleTypes())
        {
            auto m = t.make();
            m->bind (inner->state, "n" + String (k + 1) + "_" + t.id + "_");
            nodes[(size_t) k].push_back (std::move (m));
        }
        inMask[(size_t) k] = 0;
        nodeParams[(size_t) k] = std::make_unique<SlotParams> ("n" + String (k + 1) + "_", state, inner->state);
        nodeParams[(size_t) k]->onInfoChanged = [this] { updateHostDisplay (ChangeDetails().withParameterInfoChanged (true)); };
    }
    mods = std::make_unique<ModEngine> (state,
        [this] (const String& pid) { return resolveParam (pid, "n", numNodes, [this] (int k) -> std::vector<std::unique_ptr<Module>>& { return nodes[(size_t) k]; }); },
        [this] (int node, int type) -> Module* { return nodeType (node) == type + 1 ? nodes[(size_t) node][(size_t) type].get() : nullptr; });
    mods->names = &inner->state;
    applyPatchPreset (0);
}

String PatchProcessor::nodePrefix (int k) const
{
    const int t = nodeType (k);
    return t > 0 ? "n" + String (k + 1) + "_" + moduleTypes()[(size_t) t - 1].id + "_" : String();
}

String PatchProcessor::nodeName (int k) const
{
    const int t = nodeType (k);
    return "N" + String (k + 1) + (t > 0 ? " " + moduleTypes()[(size_t) t - 1].name.toUpperCase() : String (" EMPTY"));
}

void PatchProcessor::prepareToPlay (double s, int block)
{
    sr = s;
    const int ch = jmax (2, getTotalNumOutputChannels());
    for (auto& node : nodes) for (auto& m : node) m->prepare ({ s, (uint32) block, (uint32) ch });
    for (auto& b : nodeOut) { b.setSize (ch, block); b.clear(); }
    nodeIn.setSize (ch, block); inCopy.setSize (ch, block); wet.setSize (ch, block);
    for (auto* v : { &inGain, &outGain, &mix }) v->reset (s, 0.02);
    for (int k = 0; k < numNodes; ++k) { lvlL[(size_t) k].reset (s, 0.02); lvlR[(size_t) k].reset (s, 0.02); }
    for (auto& d : dryDelay) d.setSize ((int) (s * 0.5));
    mods->prepare (s);
}

void PatchProcessor::toggleCable (int src, int dest)
{
    const uint32_t bit = 1u << (uint32_t) (src + 1);
    auto& mask = dest >= numNodes ? outMask : inMask[(size_t) dest];
    mask.store (mask.load() ^ bit);
    currentPreset = -1; presetText = "EDITED";
}

bool PatchProcessor::hasCable (int src, int dest) const
{
    const uint32_t bit = 1u << (uint32_t) (src + 1);
    return ((dest >= numNodes ? outMask.load() : inMask[(size_t) dest].load()) & bit) != 0;
}

String PatchProcessor::sourcesText (int dest) const
{
    StringArray s;
    if (hasCable (-1, dest)) s.add ("IN");
    for (int j = 0; j < numNodes; ++j) if (hasCable (j, dest)) s.add ("N" + String (j + 1));
    return s.isEmpty() ? String ("NOTHING") : s.joinIntoString (" + ");
}

void PatchProcessor::processBlock (AudioBuffer<float>& b, MidiBuffer&)
{
    ScopedNoDenormals nd;
    const auto t = readTime (getPlayHead());
    const int n = b.getNumSamples(), chans = jmin (b.getNumChannels(), nodeIn.getNumChannels());
    if (n > nodeIn.getNumSamples()) return;
    inGain.setTargetValue (Decibels::decibelsToGain (state.getRawParameterValue ("patch_in")->load()));
    for (int i = 0; i < n; ++i)
    {
        const float g = inGain.getNextValue();
        for (int c = 0; c < chans; ++c) inCopy.setSample (c, i, b.getSample (c, i) * g);
    }
    float level = 0.f;
    for (int c = 0; c < chans; ++c) level = jmax (level, inCopy.getMagnitude (c, 0, n));

    for (auto& np : nodeParams) np->process();   // host automation -> module controls
    for (auto& node : nodes) for (auto& m : node) m->clearMod();
    mods->process (n, t, level);

    // nodes in order; a cable from a later node (or itself) carries last block's audio = feedback
    for (int k = 0; k < numNodes; ++k)
    {
        const auto pre = "n" + String (k + 1) + "_";
        const uint32_t mask = inMask[(size_t) k].load();
        nodeIn.clear();
        int count = 0;
        if (mask & 1u) { for (int c = 0; c < chans; ++c) nodeIn.addFrom (c, 0, inCopy, c, 0, n); ++count; }
        for (int j = 0; j < numNodes; ++j)
            if (mask & (1u << (uint32_t) (j + 1))) { for (int c = 0; c < chans; ++c) nodeIn.addFrom (c, 0, nodeOut[(size_t) j], c, 0, n); ++count; }
        if (count > 1) nodeIn.applyGain (0, n, 1.f / std::sqrt ((float) count));
        for (int c = 0; c < chans; ++c)
        {   // keep feedback loops from running away
            auto* d = nodeIn.getWritePointer (c);
            for (int i = 0; i < n; ++i) if (std::abs (d[i]) > 1.2f) d[i] = 1.2f * std::tanh (d[i] / 1.2f);
        }
        auto& out = nodeOut[(size_t) k];
        for (int c = 0; c < chans; ++c) out.copyFrom (c, 0, nodeIn, c, 0, n);
        const int type = nodeType (k);
        const bool on = state.getRawParameterValue (pre + "on")->load() > 0.5f;
        if (type > 0 && on && count > 0)
        {
            AudioBuffer<float> view (out.getArrayOfWritePointers(), chans, n);
            nodes[(size_t) k][(size_t) type - 1]->process (view, t);
        }
        // node level + pan (constant power, centre = unity)
        const float g = Decibels::decibelsToGain (state.getRawParameterValue (pre + "level")->load());
        const float pan = state.getRawParameterValue (pre + "pan")->load();
        const float th = (pan + 1.f) * MathConstants<float>::pi * 0.25f;
        lvlL[(size_t) k].setTargetValue (g * std::cos (th) * 1.41421356f);
        lvlR[(size_t) k].setTargetValue (g * std::sin (th) * 1.41421356f);
        for (int i = 0; i < n; ++i)
        {
            const float gl = lvlL[(size_t) k].getNextValue(), gr = lvlR[(size_t) k].getNextValue();
            if (chans > 1) { out.setSample (0, i, out.getSample (0, i) * gl); out.setSample (1, i, out.getSample (1, i) * gr); }
            else out.setSample (0, i, out.getSample (0, i) * g);
        }
    }

    // latency: the slowest active node decides; the dry signal is delayed to match
    int lat = 0;
    for (int k = 0; k < numNodes; ++k)
        if (auto* m = nodeModule (k)) if (state.getRawParameterValue ("n" + String (k + 1) + "_on")->load() > 0.5f) lat = jmax (lat, m->latency());
    lat = jmin (lat, dryDelay[0].mask - 1);
    if (lat != latency) { latency = lat; setLatencySamples (lat); }
    for (int c = 0; c < chans && c < 2; ++c)
        for (int i = 0; i < n; ++i) { dryDelay[(size_t) c].push (inCopy.getSample (c, i)); inCopy.setSample (c, i, dryDelay[(size_t) c].at (latency)); }

    const uint32_t om = outMask.load();
    wet.clear();
    int count = 0;
    if (om & 1u) { for (int c = 0; c < chans; ++c) wet.addFrom (c, 0, inCopy, c, 0, n); ++count; }
    for (int j = 0; j < numNodes; ++j)
        if (om & (1u << (uint32_t) (j + 1))) { for (int c = 0; c < chans; ++c) wet.addFrom (c, 0, nodeOut[(size_t) j], c, 0, n); ++count; }
    if (count > 1) wet.applyGain (0, n, 1.f / std::sqrt ((float) count));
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

// ------------------------------------------------------------------ state
void PatchProcessor::getStateInformation (MemoryBlock& dest)
{
    auto st = state.copyState();
    ValueTree g ("graph");
    for (int k = 0; k < numNodes; ++k) g.setProperty ("in" + String (k), (int) inMask[(size_t) k].load(), nullptr);
    g.setProperty ("out", (int) outMask.load(), nullptr);
    st.removeChild (st.getChildWithName ("graph"), nullptr);
    st.appendChild (g, nullptr);
    mods->save (st);
    st.removeChild (st.getChildWithName ("INNER"), nullptr);
    st.appendChild (inner->state.copyState(), nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary (*xml, dest);
}

void PatchProcessor::setStateInformation (const void* d, int size)
{
    auto xml = getXmlFromBinary (d, size);
    if (xml == nullptr) return;
    auto st = ValueTree::fromXml (*xml);
    auto in = st.getChildWithName ("INNER");
    if (in.isValid()) inner->state.replaceState (in.createCopy());
    else inner->loadLegacy (st);     // project saved before v0.12
    state.replaceState (st);
    auto g = st.getChildWithName ("graph");
    if (g.isValid())
    {
        for (int k = 0; k < numNodes; ++k) inMask[(size_t) k] = (uint32_t) (int) g.getProperty ("in" + String (k), 0);
        outMask = (uint32_t) (int) g.getProperty ("out", 0);
    }
    mods->load (st);
    for (auto& np : nodeParams) np->refresh();
}

// ------------------------------------------------------------------ presets, random, init
void PatchProcessor::set (const String& id, float v)
{
    if (auto* prm = state.getParameter (id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); }
}

static constexpr uint32_t IN = 1u;
static constexpr uint32_t N (int k) { return 1u << k; }

// mods: {type 0 LFO 1 Follow 2 Random 3 Steps, rate (0 4/1, 1 2/1, 2 1/1, 3 1/2, 4 1/4, 5 1/8, 6 1/16, 7 1/32, 8 1/4T, 9 1/8T, 10 1/16T), shape}
const std::vector<PatchProcessor::PatchPreset>& PatchProcessor::patchPresets()
{
    using M = std::array<std::array<int, 3>, ModEngine::numMods>;
    static const M std4 { { { 0, 4, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } };
    static const std::vector<PatchPreset> p {
        { "CHAIN", "IN > DRIVE > FILTER > ECHO > OUT. THE CLASSIC ORDER",
          { { { "drive", "dUSt" }, { "filter", "WOBBLE 8THS" }, { "echo", "PING 8THS" }, {}, {}, {}, {}, {} } },
          { IN, N (1), N (2), 0, 0, 0, 0, 0 }, N (3), {}, std4 },
        { "SPLIT BANDS", "LOWS GO TO AN ECHO, HIGHS GET SMASHED, BOTH MEET AT OUT",
          { { { "filter", "DARK STATIC" }, { "filter", "THIN HIGHPASS" }, { "drive", "SMASH" }, { "echo", "DUB SPACE" }, {}, {}, {}, {} } },
          { IN, IN, N (2), N (1), 0, 0, 0, 0 }, N (3) | N (4), {}, std4 },
        { "PARALLEL ECHOES", "THREE ECHOES SIDE BY SIDE: SLAP, GALLOP RHYTHM AND DUB",
          { { { "echo", "SLAPBACK" }, { "echo", "GALLOP RHYTHM" }, { "echo", "DUB SPACE" }, {}, {}, {}, {}, {} } },
          { IN, IN, IN, 0, 0, 0, 0, 0 }, N (1) | N (2) | N (3), {}, std4 },
        { "MOD STORM", "A CHAIN WHERE FOUR MODS MOVE CUTOFF, FEEDBACK, DRIVE AND GATE DEPTH",
          { { { "drive", "tAPE" }, { "gate", "CLASSIC 16THS" }, { "filter", "SLOW SWEEP" }, { "echo", "DOTTED LEAD" }, {}, {}, {}, {} } },
          { IN, N (1), N (2), N (3), 0, 0, 0, 0 }, N (4),
          { { 0, "n3_filter_cutoff", .7f }, { 2, "n4_echo_feedback", .35f }, { 1, "n1_drive_drive", .5f }, { 3, "n2_gate_depth", -.8f } },
          M { { { 0, 4, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 0, 9, 3 } } } },
        { "FEEDBACK GARDEN", "ECHO > FILTER > PAN, AND PAN FEEDS BACK INTO THE ECHO (AMBER IN THE MATRIX)",
          { { { "echo", "SHORT ROOM" }, { "filter", "RANDOM BUBBLES" }, { "pan", "RANDOM DOTS" }, {}, {}, {}, {}, {} } },
          { IN | N (3), N (1), N (2), 0, 0, 0, 0, 0 }, N (1) | N (3),
          { { 0, "n2_filter_cutoff", .6f } }, M { { { 0, 3, 1 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } } },
        { "TAPE SPACE", "AIRWINDOWS: TAPE MACHINE INTO A HUGE REVERB, AN LFO SWAYS THE REVERB BRIGHTNESS",
          { { { "totape", "HOT TAPE" }, { "galactic", "SPACE PAD" }, { "pressure", "GENTLE GLUE" }, {}, {}, {}, {}, {} } },
          { IN, N (1), N (2), 0, 0, 0, 0, 0 }, N (3),
          { { 0, "n2_galactic_b", .4f } }, M { { { 0, 2, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } } },
        { "PUNCH AND GLUE", "AIRWINDOWS: POINT SHARPENS HITS, PRESSURE GLUES, CAPACITOR WARMS THE TOP",
          { { { "point", "SNAPPY DRUMS" }, { "pressure", "DRUM SMASH" }, { "capacitor", "WARM TOP" }, {}, {}, {}, {}, {} } },
          { IN, N (1), N (2), 0, 0, 0, 0, 0 }, N (3), {}, std4 },
        { "GLITCH LOOP", "STUTTER GATE AND STUTTER ECHO FEED EACH OTHER, RANDOM MOVES THE FEEDBACK",
          { { { "gate", "STUTTER" }, { "echo", "STUTTER TAPS" }, { "filter2", "CROSS STEPS" }, {}, {}, {}, {}, {} } },
          { IN | N (2), N (1), N (2), 0, 0, 0, 0, 0 }, N (3),
          { { 2, "n2_echo_feedback", .3f }, { 0, "n3_filter2_cuta", .5f } }, M { { { 0, 3, 2 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } } },
        { "SINGING NETWORK", "SINGING FILTERS ON TWO PATHS, CROSSING INTO A BOUNCING PAN",
          { { { "filter", "SINGING STEPS" }, { "echo", "DOTTED LEAD" }, { "filter2", "ROBOT CHOIR" }, { "pan", "8TH BOUNCE" }, {}, {}, {}, {} } },
          { IN, N (1), IN, N (2) | N (3), 0, 0, 0, 0 }, N (4),
          { { 0, "n1_filter_reso", .15f }, { 3, "n3_filter2_cuta", .4f } }, std4 },
        { "CRYSTAL NETWORK", "PRISM CRYSTALS INTO A PLATE THAT FEEDS BACK INTO THE PRISM, PLUS A WIDE DRY COPY",
          { { { "prism", "OCTAVE GLASS" }, { "plate", "DARK LONG" }, { "shift", "CLASSIC WIDE" }, {}, {}, {}, {}, {} } },
          { IN | N (2), N (1), IN, 0, 0, 0, 0, 0 }, N (2) | N (3),
          { { 0, "n1_prism_mix", .3f } }, M { { { 0, 2, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } } },
        { "VOX MACHINE", "THE VOICE AN OCTAVE DOWN AND A FIFTH UP AT ONCE, BOTH INTO ONE PLATE, DRY VOICE ON TOP",
          { { { "alter", "OCTAVE DOWN" }, { "alter", "CHIPMUNK" }, { "plate", "VOCAL PLATE" }, {}, {}, {}, {}, {} } },
          { IN, IN, N (1) | N (2), 0, 0, 0, 0, 0 }, IN | N (3), {}, std4 },
        { "PHASE GARDEN", "TWO PHASERS ON TWO PATHS: ONE INTO A DUB ECHO THAT FEEDS BACK, ONE INTO A BIG REVERB",
          { { { "phaser", "SLOW SWOOSH" }, { "phaser", "STEP PHASE" }, { "tapedelay", "DUB" }, { "verbity", "LARGE" }, {}, {}, {}, {} } },
          { IN | N (3), IN, N (1), N (2), 0, 0, 0, 0 }, N (3) | N (4),
          { { 0, "n3_tapedelay_c", .4f } }, std4 },
    };
    return p;
}

void PatchProcessor::initPatch()
{
    for (int k = 0; k < numNodes; ++k)
    {
        const auto pre = "n" + String (k + 1) + "_";
        set (pre + "type", 0.f); set (pre + "on", 1.f); set (pre + "level", 0.f); set (pre + "pan", 0.f);
        inMask[(size_t) k] = 0;
    }
    outMask = IN;
    mods->clearRoutes();
    for (int r = 0; r < ModEngine::numRoutes; ++r) set ("r" + String (r + 1) + "_amt", 0.5f);
    currentPreset = -1; presetText = "INIT - IN GOES STRAIGHT TO OUT";
}

void PatchProcessor::applyPatchPreset (int i)
{
    const int n = (int) patchPresets().size();
    const int idx = (i % n + n) % n;
    const auto& pp = patchPresets()[(size_t) idx];
    initPatch();
    for (int k = 0; k < numNodes; ++k)
    {
        const String modId = pp.nodes[(size_t) k].first ? pp.nodes[(size_t) k].first : "";
        const String presetName = pp.nodes[(size_t) k].second ? pp.nodes[(size_t) k].second : "";
        int type = 0;
        for (size_t t = 0; t < moduleTypes().size(); ++t) if (moduleTypes()[t].id == modId) type = (int) t + 1;
        set ("n" + String (k + 1) + "_type", (float) type);
        if (type > 0)
        {
            auto& m = *nodes[(size_t) k][(size_t) type - 1];
            const auto list = m.presets();
            for (size_t q = 0; q < list.size(); ++q) if (list[q].name == presetName) m.applyPreset (inner->state, "n" + String (k + 1) + "_" + modId + "_", (int) q);
        }
        inMask[(size_t) k] = pp.in[(size_t) k];
    }
    outMask = pp.out;
    for (int m = 0; m < ModEngine::numMods; ++m)
    {
        const auto pre = "m" + String (m + 1) + "_";
        set (pre + "type", (float) pp.mods[(size_t) m][0]); set (pre + "rate", (float) pp.mods[(size_t) m][1]); set (pre + "shape", (float) pp.mods[(size_t) m][2]);
    }
    for (auto& rd : pp.routes)
    {
        const int r = mods->addRoute (rd.src, rd.param);
        jassert (r >= 0);
        if (r >= 0) set ("r" + String (r + 1) + "_amt", rd.amount);
    }
    currentPreset = idx;
    presetText = String (idx + 1).paddedLeft ('0', 2) + "  " + pp.name;
}

void PatchProcessor::randomise()
{
    // random but always audible: 3-5 modules, a main path IN..OUT, maybe a side path, maybe feedback, 1-3 mod cables
    initPatch();
    const int count = 3 + rng.nextInt (3);
    for (int k = 0; k < count; ++k)
    {
        const int type = 1 + rng.nextInt ((int) moduleTypes().size());
        set ("n" + String (k + 1) + "_type", (float) type);
        auto& m = *nodes[(size_t) k][(size_t) type - 1];
        const auto list = m.presets();
        if (! list.empty()) m.applyPreset (inner->state, "n" + String (k + 1) + "_" + moduleTypes()[(size_t) type - 1].id + "_", rng.nextInt ((int) list.size()));
        set ("n" + String (k + 1) + "_pan", (rng.nextFloat() - 0.5f) * 0.6f);
    }
    inMask[0] = IN;
    for (int k = 1; k < count; ++k)
        inMask[(size_t) k] = rng.nextFloat() < 0.75f ? N (k) : (rng.nextBool() ? IN : N (rng.nextInt (k) + 1));
    outMask = N (count);
    if (rng.nextFloat() < 0.5f) outMask = outMask.load() | N (1 + rng.nextInt (count - 1));
    if (rng.nextFloat() < 0.35f) inMask[0] = inMask[0].load() | N (count);   // feedback
    for (int i = 0, nr = 1 + rng.nextInt (3); i < nr; ++i)
    {
        const int k = rng.nextInt (count);
        auto* m = nodeModule (k);
        if (m == nullptr) continue;
        const auto& keys = m->paramKeys();
        if (keys.empty()) continue;
        const int r = mods->addRoute (rng.nextInt (ModEngine::numMods), nodePrefix (k) + keys[(size_t) rng.nextInt ((int) keys.size())]);
        if (r >= 0) set ("r" + String (r + 1) + "_amt", (rng.nextBool() ? 1.f : -1.f) * (0.2f + rng.nextFloat() * 0.5f));
    }
    currentPreset = -1;
    presetText = "RANDOM PATCH";
}
} // namespace detec
