#include "Plugins.h"
#include "Patch.h"

namespace detec
{
using namespace juce;

TimeInfo readTime (AudioPlayHead* ph)
{
    TimeInfo t;
    if (ph != nullptr)
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) t.bpm = *b;
            if (auto q = pos->getPpqPosition()) t.ppq = *q;
            t.playing = pos->getIsPlaying();
        }
    return t;
}

ModEngine::Target resolveParam (const String& pid, const String& prefix, int count,
                                const std::function<std::vector<std::unique_ptr<Module>>& (int)>& slotModules)
{
    ModEngine::Target t;
    if (! pid.startsWith (prefix)) return t;
    const int slot = pid.substring (prefix.length()).getIntValue() - 1;
    if (slot < 0 || slot >= count) return t;
    const auto rest = pid.fromFirstOccurrenceOf ("_", false, false);
    for (size_t ty = 0; ty < moduleTypes().size(); ++ty)
    {
        const auto& id = moduleTypes()[ty].id;
        if (! rest.startsWith (id + "_")) continue;
        const auto key = rest.substring (id.length() + 1);
        const auto& keys = slotModules (slot)[ty]->paramKeys();
        const auto it = std::find (keys.begin(), keys.end(), key);
        if (it == keys.end()) continue;
        t.slot = slot; t.type = (int) ty; t.key = (int) (it - keys.begin());
        return t;
    }
    return t;
}

DetecProcessor::DetecProcessor (AudioProcessorValueTreeState::ParameterLayout l)
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "Detec", std::move (l))
{
}

bool DetecProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return (out == AudioChannelSet::mono() || out == AudioChannelSet::stereo()) && out == l.getMainInputChannelSet();
}

void DetecProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = state.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void DetecProcessor::setStateInformation (const void* d, int n)
{
    if (auto xml = getXmlFromBinary (d, n)) state.replaceState (ValueTree::fromXml (*xml));
}

static dsp::ProcessSpec specFor (double sr, int block, int ch) { return { sr, (uint32) block, (uint32) jmax (1, ch) }; }

// =================================================================== DRIVE plugin
static AudioProcessorValueTreeState::ParameterLayout driveLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    DriveModule().addParams (l, "");
    return l;
}

DriveProcessor::DriveProcessor() : DetecProcessor (driveLayout()) { drive.bind (state, ""); }

void DriveProcessor::prepareToPlay (double sr, int block)
{
    drive.prepare (specFor (sr, block, getTotalNumOutputChannels()));
    setLatencySamples (drive.latency());
}

void DriveProcessor::processBlock (AudioBuffer<float>& b, MidiBuffer&)
{
    ScopedNoDenormals nd;
    drive.process (b, readTime (getPlayHead()));
}

void DriveProcessor::applyPreset (int i)
{
    const int n = (int) drive.presets().size();
    currentPreset = (i % n + n) % n;
    drive.applyPreset (state, "", currentPreset);
}

// =================================================================== RACK plugin
static AudioProcessorValueTreeState::ParameterLayout rackLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    StringArray typeNames { "Empty" };
    for (auto& t : moduleTypes()) typeNames.add (t.name);
    const int defaults[] = { 1, 2, 3, 4 };   // Drive, Gate, Echo, Pan
    for (int s = 0; s < RackProcessor::numSlots; ++s)
    {
        const auto pre = "s" + String (s + 1) + "_";
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { pre + "type", 1 }, "Slot " + String (s + 1) + " Module", typeNames, defaults[s]));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { pre + "on", 1 }, "Slot " + String (s + 1) + " On", true));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { pre + "route", 1 }, "Slot " + String (s + 1) + " Routing", StringArray { "Serial", "Parallel" }, 0));
        SlotParams::addMacros (l, pre, "S" + String (s + 1) + " ");   // the current module's controls
    }
    ModEngine::addParams (l);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "rack_out", 1 }, "Rack Output", NormalisableRange<float> (-24.f, 12.f), 0.f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")));
    return l;
}

RackProcessor::RackProcessor() : DetecProcessor (rackLayout())
{
    inner = std::make_unique<InnerState> ("s", numSlots);
    for (int s = 0; s < numSlots; ++s)
    {
        for (auto& t : moduleTypes())
        {
            auto m = t.make();
            m->bind (inner->state, "s" + String (s + 1) + "_" + t.id + "_");
            slots[(size_t) s].push_back (std::move (m));
        }
        slotParams[(size_t) s] = std::make_unique<SlotParams> ("s" + String (s + 1) + "_", state, inner->state);
        slotParams[(size_t) s]->onInfoChanged = [this] { updateHostDisplay (ChangeDetails().withParameterInfoChanged (true)); };
    }
    mods = std::make_unique<ModEngine> (state,
        [this] (const String& pid) { return resolveParam (pid, "s", numSlots, [this] (int k) -> std::vector<std::unique_ptr<Module>>& { return slots[(size_t) k]; }); },
        [this] (int slot, int type) -> Module* {
            const auto pre = "s" + String (slot + 1) + "_";
            if ((int) state.getRawParameterValue (pre + "type")->load() != type + 1) return nullptr;
            return slots[(size_t) slot][(size_t) type].get(); });
    mods->names = &inner->state;
}

void RackProcessor::getStateInformation (MemoryBlock& dest)
{
    auto st = state.copyState();
    mods->save (st);
    st.removeChild (st.getChildWithName ("INNER"), nullptr);
    st.appendChild (inner->state.copyState(), nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary (*xml, dest);
}

void RackProcessor::setStateInformation (const void* d, int n)
{
    if (auto xml = getXmlFromBinary (d, n))
    {
        auto st = ValueTree::fromXml (*xml);
        auto in = st.getChildWithName ("INNER");
        if (in.isValid()) inner->state.replaceState (in.createCopy());
        else inner->loadLegacy (st);     // project saved before v0.12
        state.replaceState (st);
        mods->load (st);
        for (auto& sp : slotParams) sp->refresh();
    }
}

void RackProcessor::prepareToPlay (double sr, int block)
{
    for (auto& slot : slots)
        for (auto& m : slot) m->prepare (specFor (sr, block, getTotalNumOutputChannels()));
    outGain.reset (sr, 0.02);
    lastLatency = -1;
    mods->prepare (sr);
    const int ch = jmax (2, getTotalNumOutputChannels());
    groupIn.setSize (ch, block);
    for (auto& br : branch) br.setSize (ch, block);
    for (auto& d : comp) { d.prepare ({ sr, (uint32) block, (uint32) ch }); d.setMaximumDelayInSamples (2048); d.reset(); }
}

void RackProcessor::processBlock (AudioBuffer<float>& b, MidiBuffer&)
{
    ScopedNoDenormals nd;
    const auto t = readTime (getPlayHead());
    const int n = b.getNumSamples(), chans = jmin (b.getNumChannels(), groupIn.getNumChannels());
    if (n > groupIn.getNumSamples()) return;   // host broke its block-size promise
    if (const int r = pendingReset.exchange (0))
        for (int s = 0; s < numSlots; ++s)
            if (r & (1 << s)) for (auto& m : slots[(size_t) s]) m->reset();

    for (auto& sp : slotParams) sp->process();   // host automation -> module controls

    // modulation first: every module starts clean, then the mod cables add their offsets
    for (auto& slot : slots) for (auto& m : slot) m->clearMod();
    {
        float level = 0.f;
        for (int c = 0; c < chans; ++c) level = jmax (level, b.getMagnitude (c, 0, n));
        mods->process (n, t, level);
    }

    // Slots run top to bottom. A slot set to PARALLEL runs side by side with the slot(s) above it:
    // all get the same input, their outputs are averaged. Shorter branches are delayed to line up.
    int latency = 0;
    std::array<std::pair<int, int>, numSlots> group {};   // (slot, latency)
    int groupSize = 0;
    auto finishGroup = [&]
    {
        if (groupSize == 0) return;
        int lmax = 0;
        for (int k = 0; k < groupSize; ++k) lmax = jmax (lmax, group[(size_t) k].second);
        b.clear();
        for (int k = 0; k < groupSize; ++k)
        {
            const auto [s, lat] = group[(size_t) k];
            auto& br = branch[s];
            if (groupSize > 1 && lmax > lat)
            {
                comp[(size_t) s].setDelay ((float) (lmax - lat));
                for (int c = 0; c < chans; ++c)
                {
                    auto* d = br.getWritePointer (c);
                    for (int i = 0; i < n; ++i) { comp[(size_t) s].pushSample (c, d[i]); d[i] = comp[(size_t) s].popSample (c); }
                }
            }
            for (int c = 0; c < chans; ++c) b.addFrom (c, 0, br, c, 0, n, 1.f / (float) groupSize);
        }
        latency += lmax;
        groupSize = 0;
    };

    for (int s = 0; s < numSlots; ++s)
    {
        const auto pre = "s" + String (s + 1) + "_";
        const int type = (int) state.getRawParameterValue (pre + "type")->load();
        const bool on = state.getRawParameterValue (pre + "on")->load() > 0.5f;
        const bool parallel = state.getRawParameterValue (pre + "route")->load() > 0.5f;
        if (type <= 0 || ! on) continue;
        if (! parallel || groupSize == 0)
        {
            finishGroup();
            for (int c = 0; c < chans; ++c) groupIn.copyFrom (c, 0, b, c, 0, n);
        }
        auto& br = branch[s];
        for (int c = 0; c < chans; ++c) br.copyFrom (c, 0, groupIn, c, 0, n);
        AudioBuffer<float> view (br.getArrayOfWritePointers(), chans, n);
        auto& m = *slots[(size_t) s][(size_t) type - 1];
        m.process (view, t);
        group[(size_t) groupSize++] = { s, m.latency() };
    }
    if (groupSize > 0) finishGroup();
    if (latency != lastLatency) { lastLatency = latency; setLatencySamples (latency); }

    outGain.setTargetValue (Decibels::decibelsToGain (state.getRawParameterValue ("rack_out")->load()));
    for (int i = 0; i < n; ++i)
    {
        const float g = outGain.getNextValue();
        for (int c = 0; c < b.getNumChannels(); ++c) b.getWritePointer (c)[i] *= g;
    }
}

void RackProcessor::moveSlot (int from, int to)
{
    if (from == to || from < 0 || to < 0 || from >= numSlots || to >= numSlots) return;
    const int dir = to > from ? 1 : -1;
    for (int s = from; s != to; s += dir) swapSlots (s, s + dir);
}

RackProcessor::ConsoleCheck RackProcessor::consoleCheck()
{
    ConsoleCheck c;
    int chType = 0, bussType = 0;
    for (size_t t = 0; t < moduleTypes().size(); ++t)
    {
        if (moduleTypes()[t].id == "conch") chType = (int) t + 1;
        if (moduleTypes()[t].id == "conbus") bussType = (int) t + 1;
    }
    std::vector<int> active;   // slots that do something, in order
    int ch = -1, buss = -1;
    for (int s = 0; s < numSlots; ++s)
    {
        const auto pre = "s" + String (s + 1) + "_";
        const int type = (int) state.getRawParameterValue (pre + "type")->load();
        if (type <= 0 || state.getRawParameterValue (pre + "on")->load() < 0.5f) continue;
        active.push_back (s);
        if (type == chType && ch < 0) ch = s;
        if (type == bussType && buss < 0) buss = s;
    }
    if (ch < 0 && buss < 0) return c;
    c.present = true;
    const float outDb = state.getRawParameterValue ("rack_out")->load();
    auto setParam = [this] (const String& id, float v) { if (auto* p = state.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture(); } };

    if (buss >= 0 && buss != active.front())
    {
        const int first = active.front();
        c.problem = true;
        c.text = "CONSOLE BUSS MUST BE FIRST - SLOT " + String (first + 1) + " CHANGES THE SOUND BEFORE IT. PRESS FIX TO MOVE CONSOLE BUSS TO THE FRONT";
        c.fix = [this, buss, first] { moveSlot (buss, first); };
        return c;
    }
    if (ch >= 0 && ch != active.back())
    {
        const int last = active.back();
        c.problem = true;
        c.text = "CONSOLE CH MUST BE LAST - SLOT " + String (last + 1) + " COMES AFTER IT AND CHANGES THE LEVEL. PRESS FIX TO MOVE CONSOLE CH TO THE END";
        c.fix = [this, ch, last] { moveSlot (ch, last); };
        return c;
    }
    if (ch >= 0 && state.getRawParameterValue ("s" + String (ch + 1) + "_route")->load() > 0.5f)
    {
        c.problem = true;
        c.text = "CONSOLE CH MUST NOT RUN IN PARALLEL - ITS OUTPUT HAS TO BE THE OUTPUT. PRESS FIX TO SET IT TO SERIAL";
        c.fix = [setParam, ch] { setParam ("s" + String (ch + 1) + "_route", 0.f); };
        return c;
    }
    if (ch >= 0 && std::abs (outDb) > 0.05f)
    {
        c.problem = true;
        c.text = "RACK OUT IS AT " + String (outDb, 1) + " DB AFTER CONSOLE CH - THE LEVEL MAY NOT CHANGE AFTER CONSOLE. PRESS FIX FOR 0 DB, MIX WITH THE CONSOLE FADER";
        c.fix = [setParam] { setParam ("rack_out", 0.f); };
        return c;
    }
    if (ch >= 0 && buss >= 0)
        c.text = "CONSOLE GROUP SETUP OK - BUSS FIRST, CH LAST. EVERY TRACK INTO THIS GROUP NEEDS CONSOLE CH, AND KEEP ALL DAW FADERS AT 0 DB";
    else if (ch >= 0)
        c.text = "CONSOLE CH OK - IT IS LAST. FROM HERE ON DO NOT CHANGE THE LEVEL: DAW FADER AND RACK OUT STAY AT 0 DB, MIX WITH THE CONSOLE FADER. CONSOLE BUSS GOES FIRST ON THE MASTER";
    else
        c.text = "CONSOLE BUSS OK - IT IS FIRST. PUT THIS RACK FIRST ON THE MASTER. EVERY TRACK NEEDS CONSOLE CH AS ITS LAST DEVICE, WITH ITS DAW FADER AT 0 DB";
    return c;
}

String RackProcessor::chainText() const
{
    String out;
    bool open = false;
    int count = 0;
    for (int s = 0; s < numSlots; ++s)
    {
        const auto pre = "s" + String (s + 1) + "_";
        const int type = (int) state.getRawParameterValue (pre + "type")->load();
        const bool on = state.getRawParameterValue (pre + "on")->load() > 0.5f;
        const bool parallel = state.getRawParameterValue (pre + "route")->load() > 0.5f;
        if (type <= 0 || ! on) continue;
        const String name = String (s + 1) + " " + moduleTypes()[(size_t) type - 1].name.toUpperCase();
        if (parallel && count > 0)
        {
            if (! open)
            {   // wrap the previous item into a group
                const int lastArrow = out.lastIndexOf (" > ");
                out = (lastArrow < 0 ? String() : out.substring (0, lastArrow + 3)) + "( " + (lastArrow < 0 ? out : out.substring (lastArrow + 3));
                open = true;
            }
            out << " | " << name;
        }
        else
        {
            if (open) { out << " )"; open = false; }
            out << (count ? " > " : "") << name;
        }
        ++count;
    }
    if (open) out << " )";
    return count ? "IN > " + out + " > OUT" : "IN > OUT";
}

const std::vector<RackProcessor::RackPreset>& RackProcessor::rackPresets()
{
    static const std::vector<RackPreset> p {
        { "INIT",           { { { "drive", "EArtH" }, { "", "" }, { "", "" }, { "", "" } } } },
        { "TRANCE CHOP",    { { { "drive", "GLUE" }, { "gate", "CLASSIC 16THS" }, { "echo", "PING 8THS" }, { "pan", "SUBTLE WIDTH" } } } },
        { "PUMPING BASS",   { { { "drive", "bASS" }, { "gate", "OFFBEAT PUMP" }, { "", "" }, { "", "" } } } },
        { "DUB STATION",    { { { "drive", "tAPE" }, { "echo", "DUB SPACE" }, { "pan", "SLOW SWAY" }, { "", "" } } } },
        { "LOFI BOUNCE",    { { { "drive", "rAdIo" }, { "gate", "SWING HOUSE" }, { "echo", "WARBLE TAPE" }, { "pan", "RANDOM DOTS" } } } },
        { "STUTTER SPACE",  { { { "gate", "STUTTER" }, { "echo", "TRIPLET BOUNCE" }, { "pan", "HIT PONG" }, { "", "" } } } },
        { "WIDE LEAD",      { { { "drive", "SoFt" }, { "echo", "DOTTED LEAD" }, { "pan", "QUARTER SWING" }, { "", "" } } } },
        { "DIRTY DRUMS",    { { { "drive", "SMASH" }, { "echo", "SHORT ROOM" }, { "pan", "HIT DRIFT" }, { "", "" } } } },
        { "BROKEN RADIO",   { { { "drive", "SCrAP" }, { "gate", "BROKEN BEAT" }, { "echo", "BROKEN MACHINE" }, { "pan", "DRUNK" } } } },
        { "WOBBLE MACHINE", { { { "drive", "bASS" }, { "filter", "WOBBLE 8THS" }, { "echo", "SHORT ROOM" }, { "", "" } } } },
        { "ACID LINE",      { { { "filter", "ACID SQUELCH" }, { "drive", "FUZZ" }, { "echo", "DOTTED LEAD" }, { "", "" } } } },
        { "VOWEL DUB",      { { { "filter2", "VOWELS" }, { "echo", "DUB SPACE" }, { "pan", "SLOW SWAY" }, { "", "" } } } },
        { "SINGING RACK",   { { { "filter", "SINGING STEPS" }, { "echo", "PING 8THS" }, { "pan", "8TH BOUNCE" }, { "", "" } } } },
        { "SPLIT DELAYS",   { { { "drive", "tAPE" }, { "echo", "DOTTED LEAD" }, { "echo", "GALLOP RHYTHM" }, { "pan", "SLOW SWAY" } } }, { { false, false, true, false } } },
        { "FILTER | PUMP",  { { { "drive", "bASS" }, { "filter", "WOBBLE 8THS" }, { "gate", "OFFBEAT PUMP" }, { "echo", "SHORT ROOM" } } }, { { false, false, true, false } } },
        { "TREMOLO DREAM",  { { { "gate", "SOFT TREM" }, { "echo", "DARK HALLWAY" }, { "pan", "SLOW SWAY" }, { "", "" } } } },
        // Airwindows racks, some with mod cables
        { "CONSOLE STRIP",  { { { "channel9", "NEVE WARMTH" }, { "busscol", "DARK GLUE" }, { "air", "OPEN UP" }, { "", "" } } } },
        { "AMP IN A BOX",   { { { "distort", "CLASSIC" }, { "cabs", "STACK" }, { "matrixverb", "ROOM" }, { "", "" } } }, {},
          { { 1, "s1_distort_a", .35f } } },
        { "DUB SIREN TAPE", { { { "tapedelay", "DUB" }, { "galactic", "DARK ROOM" }, { "", "" }, { "", "" } } }, {},
          { { 0, "s1_tapedelay_c", .5f }, { 2, "s1_tapedelay_d", .35f } }, ModSetup { { { 0, 1, 0 }, { 1, 4, 0 }, { 2, 4, 0 }, { 3, 5, 0 } } } },
        { "MELTING KEYS",   { { { "vibrato", "TAPE WARP" }, { "melt", "SOFT MELT" }, { "ensemble", "SUBTLE" }, { "", "" } } }, {},
          { { 0, "s2_melt_a", .4f } }, ModSetup { { { 0, 0, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } } },
        { "TUBE PUMP",      { { { "tube2", "THICK" }, { "pressure", "PUMP" }, { "", "" }, { "", "" } } }, {},
          { { 3, "s1_tube2_b", .5f } } },
        { "SHIMMER WASH",   { { { "ensemble", "WIDE" }, { "matrixverb", "SHIMMER" }, { "", "" }, { "", "" } } }, {},
          { { 0, "s2_matrixverb_g", .3f }, { 1, "s2_matrixverb_e", -.3f } }, ModSetup { { { 0, 2, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } } },
        { "GRIT AND AIR",   { { { "mackity", "GRIT" }, { "capacitor", "WARM TOP" }, { "air", "SPARKLE" }, { "", "" } } } },
        // Console system: CH presets go LAST on a track, BUSS presets FIRST on the master, GROUP on a group track
        { "CONSOLE TRACK",  { { { "channel9", "NEVE WARMTH" }, { "conch", "UNITY" }, { "", "" }, { "", "" } } } },
        { "CONSOLE DRUMS",  { { { "point", "SNAPPY DRUMS" }, { "channel9", "API PUNCH" }, { "conch", "UNITY" }, { "", "" } } } },
        { "CONSOLE BASS",   { { { "tube2", "WARM" }, { "capacitor", "MUFFLED" }, { "conch", "UNITY" }, { "", "" } } } },
        { "CONSOLE VOCAL",  { { { "pressure", "VOCAL LEVEL" }, { "air", "OPEN UP" }, { "conch", "UNITY" }, { "", "" } } } },
        { "CONSOLE SYNTH",  { { { "ensemble", "SUBTLE" }, { "channel9", "SSL TIGHT" }, { "conch", "TUCKED IN" }, { "", "" } } } },
        { "CONSOLE GROUP",  { { { "conbus", "UNITY" }, { "busscol", "DARK GLUE" }, { "conch", "UNITY" }, { "", "" } } } },
        { "CONSOLE MASTER", { { { "conbus", "UNITY" }, { "busscol", "LUSH BUSS" }, { "totape", "CLEAN TAPE" }, { "", "" } } } },
        // ---- v0.13 effect-rack style presets, by theme
        // vocals
        { "VOCAL CHAIN",    { { { "deess", "VOCAL" }, { "pressure", "VOCAL LEVEL" }, { "air", "OPEN UP" }, { "plate", "VOCAL PLATE" } } } },
        { "VOCAL DOUBLE",   { { { "shift", "HUGE VOCAL" }, { "echo", "DUCKED VOCAL" }, { "plate", "VOCAL PLATE" }, { "", "" } } }, {}, {}, ModSetup { { { 0, 4, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } }, 4.5f },
        { "RADIO VOICE",    { { { "filter", "TELEPHONE" }, { "mackity", "EDGE" }, { "echo", "SLAPBACK" }, { "", "" } } } },
        { "MONSTER VOX",    { { { "alter", "MONSTER" }, { "crush", "ROOM SMASH" }, { "verbity", "DARK" }, { "", "" } } }, {},
          { { 0, "s1_alter_formant", .15f } }, ModSetup { { { 0, 1, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } } },
        { "CHIPMUNK CHOIR", { { { "alter", "CHIPMUNK" }, { "ensemble", "WIDE" }, { "galactic", "SPACE PAD" }, { "", "" } } } },
        { "ROBOT TALK",     { { { "alter", "ROBOT" }, { "phaser", "STEP PHASE" }, { "taps", "SLAP" }, { "", "" } } }, {}, {}, ModSetup { { { 0, 4, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } }, 3.0f },
        { "HARMONY CLOUD",  { { { "alter", "FIFTH HARMONY" }, { "prism", "OCTAVE GLASS" }, { "plate", "DARK LONG" }, { "", "" } } }, {}, {}, ModSetup { { { 0, 4, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } }, 5.0f },
        { "DUCKED PLATE",   { { { "shift", "BREATHING" }, { "plate", "DARK LONG" }, { "", "" }, { "", "" } } }, {},
          { { 1, "s2_plate_mix", -.35f } } },
        // drums
        { "DRUM BUS",       { { { "point", "SNAPPY DRUMS" }, { "crush", "DRUM GLUE" }, { "busscol", "PUNCH BUSS" }, { "", "" } } } },
        { "ROOM CRUSH",     { { { "crush", "ROOM SMASH" }, { "chamber", "STONE ROOM" }, { "", "" }, { "", "" } } } },
        { "LOFI BEAT",      { { { "capacitor", "MUFFLED" }, { "drive", "tAPE" }, { "flutter", "WORN" }, { "crush", "LOFI CRUSHED" } } } },
        { "SNARE SPACE",    { { { "point", "SNAPPY DRUMS" }, { "plate", "SNARE PLATE" }, { "", "" }, { "", "" } } } },
        { "BREAK SMASH",    { { { "huge", "FAT" }, { "crush", "PARALLEL" }, { "gate", "STUTTER" }, { "", "" } } }, {}, {}, ModSetup { { { 0, 4, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } }, 3.5f },
        { "SMASH OR SPACE", { { { "crush", "ROOM SMASH" }, { "plate", "SHORT BRIGHT" }, { "", "" }, { "", "" } } }, { false, true, false, false } },
        // bass
        { "BASS GROWL",     { { { "tube2", "THICK" }, { "coils", "THICK" }, { "crush", "BASS LOCK" }, { "", "" } } } },
        { "FUZZ BASS",      { { { "gringer", "OCTAVE FUZZ" }, { "filter", "DARK STATIC" }, { "cabs", "BASS CAB" }, { "", "" } } }, {}, {}, ModSetup { { { 0, 4, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } }, 5.5f },
        { "STEP BASS",      { { { "filter", "ACID SQUELCH" }, { "desk", "PUSHED" }, { "", "" }, { "", "" } } }, {},
          { { 3, "s1_filter_cutoff", .4f } } },
        // synths and keys
        { "DREAM KEYS",     { { { "vibrato", "TAPE WARP" }, { "chorus", "LUSH" }, { "plate", "DARK LONG" }, { "", "" } } } },
        { "JET SWEEP",      { { { "phaser", "JET" }, { "tapedelay", "DUB" }, { "", "" }, { "", "" } } }, {},
          { { 0, "s1_phaser_feedback", .2f } }, ModSetup { { { 0, 0, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } } },
        { "CRYSTAL PAD",    { { { "prism", "SHIMMER CLIMB" }, { "galactic", "SPACE PAD" }, { "", "" }, { "", "" } } }, {},
          { { 0, "s1_prism_mix", .3f } }, ModSetup { { { 0, 1, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } } },
        { "REVERSE BLOOM",  { { { "prism", "BACKWARDS" }, { "verbity", "LARGE" }, { "shift", "CLASSIC WIDE" }, { "", "" } } } },
        { "STRING MACHINE", { { { "ensemble", "STRING MACHINE" }, { "phaser", "SLOW SWOOSH" }, { "matrixverb", "HALL" }, { "", "" } } } },
        { "WIDE PLUCK",     { { { "shift", "CLASSIC WIDE" }, { "echo", "PING 8THS" }, { "plate", "SHORT BRIGHT" }, { "", "" } } } },
        // guitar
        { "CRUNCH AMP",     { { { "tube2", "COOKED" }, { "cabs", "VINTAGE" }, { "chamber", "STUDIO ROOM" }, { "", "" } } } },
        { "FUZZ STACK",     { { { "huge", "NASTY" }, { "cabs", "STACK" }, { "tapedelay", "SLAP" }, { "", "" } } }, {}, {}, ModSetup { { { 0, 4, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } }, 3.5f },
        { "PHASE GUITAR",   { { { "phaser", "SLOW SWOOSH" }, { "mackity", "EDGE" }, { "cabs", "BOUTIQUE" }, { "plate", "SMALL ROOMY" } } }, {}, {}, ModSetup { { { 0, 4, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } }, 7.5f },
        // ambient and creative
        { "GLITTER RAIN",   { { { "prism", "GLITTER" }, { "taps", "FADING 4" }, { "galactic", "BRIGHT HALL" }, { "", "" } } }, {},
          { { 2, "s1_prism_pitch", .25f } }, ModSetup { { { 0, 4, 0 }, { 1, 4, 0 }, { 2, 5, 0 }, { 3, 5, 0 } } } },
        { "UNDERWATER",     { { { "capacitor", "MUFFLED" }, { "melt", "PUDDLE" }, { "phaser", "HOLLOW" }, { "", "" } } }, {},
          { { 0, "s1_capacitor_a", .3f } }, ModSetup { { { 0, 2, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } } },
        { "TAPE DREAMS",    { { { "totape", "WORN MACHINE" }, { "flutter", "OLD TAPE" }, { "tapedelay", "WARBLE" }, { "verbity", "MEDIUM" } } } },
        { "CRYSTAL CAVE",   { { { "prism", "CRYSTAL CAVE" }, { "plate", "ENDLESS" }, { "", "" }, { "", "" } } } },
        { "DYING TRANSISTOR", { { { "capacitor", "TELEPHONE" }, { "distort", "SPIKY" }, { "flutter", "BROKEN" }, { "gate", "BROKEN BEAT" } } }, {}, {}, ModSetup { { { 0, 4, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } }, 4.0f },
        { "STEP SWOOSH",    { { { "phaser", "STEP PHASE" }, { "filter", "STEP SEQUENCE" }, { "echo", "TRIPLET BOUNCE" }, { "", "" } } }, {}, {}, ModSetup { { { 0, 4, 0 }, { 1, 4, 0 }, { 2, 6, 0 }, { 3, 5, 0 } } }, 6.5f },
        // mix bus
        { "MIX GLUE",       { { { "coils", "IRON" }, { "righteous", "GENTLE" }, { "air", "OPEN UP" }, { "", "" } } } },
        { "OLD DESK MIX",   { { { "desk", "WARM DESK" }, { "interstage", "ON" }, { "totape", "CLEAN TAPE" }, { "", "" } } } },
        { "LOUD MASTER",    { { { "busscol", "PUNCH BUSS" }, { "righteous", "HOT" }, { "air", "SPARKLE" }, { "", "" } } } },
    };
    return p;
}

void RackProcessor::applyRackPreset (int i)
{
    const int n = (int) rackPresets().size();
    currentRackPreset = (i % n + n) % n;
    const auto& rp = rackPresets()[(size_t) currentRackPreset];
    for (int s = 0; s < numSlots; ++s)
    {
        const auto pre = "s" + String (s + 1) + "_";
        const String modId = rp.slots[(size_t) s].first, presetName = rp.slots[(size_t) s].second;
        int type = 0;
        for (size_t t = 0; t < moduleTypes().size(); ++t) if (moduleTypes()[t].id == modId) type = (int) t + 1;
        auto set = [this] (const String& id, float v) { if (auto* prm = state.getParameter (id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); } };
        set (pre + "type", (float) type);
        set (pre + "on", 1.f);
        set (pre + "route", rp.parallel[(size_t) s] ? 1.f : 0.f);
        if (type > 0)
        {
            auto& m = *slots[(size_t) s][(size_t) type - 1];
            const auto list = m.presets();
            for (size_t k = 0; k < list.size(); ++k)
                if (list[k].name == presetName) m.applyPreset (inner->state, pre + modId + "_", (int) k);
        }
    }
    // mod setup + cables travel with the rack preset
    auto set = [this] (const String& id, float v) { if (auto* prm = state.getParameter (id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); } };
    set ("rack_out", rp.outDb);
    mods->clearRoutes();
    for (int r = 0; r < ModEngine::numRoutes; ++r) set ("r" + String (r + 1) + "_amt", 0.5f);
    for (int m = 0; m < ModEngine::numMods; ++m)
    {
        const auto pre = "m" + String (m + 1) + "_";
        set (pre + "type", (float) rp.mods[(size_t) m][0]); set (pre + "rate", (float) rp.mods[(size_t) m][1]); set (pre + "shape", (float) rp.mods[(size_t) m][2]);
    }
    for (auto& rd : rp.routes)
    {
        const int r = mods->addRoute (rd.src, rd.param);
        jassert (r >= 0);
        if (r >= 0) set ("r" + String (r + 1) + "_amt", rd.amount);
    }
}

void RackProcessor::swapSlots (int a, int c)
{
    if (a < 0 || c < 0 || a >= numSlots || c >= numSlots || a == c) return;
    const auto pa = "s" + String (a + 1) + "_", pc = "s" + String (c + 1) + "_";
    auto swapIn = [&] (AudioProcessor& proc, AudioProcessorValueTreeState& st, bool skipMacros) {
        for (auto* prm : proc.getParameters())
            if (auto* r = dynamic_cast<RangedAudioParameter*> (prm))
            {
                const auto id = r->getParameterID();
                if (! id.startsWith (pa) || (skipMacros && dynamic_cast<MacroParam*> (r) != nullptr)) continue;
                if (auto* other = st.getParameter (pc + id.substring (pa.length())))
                {
                    const float va = r->getValue(), vc = other->getValue();
                    r->beginChangeGesture(); other->beginChangeGesture();
                    r->setValueNotifyingHost (vc); other->setValueNotifyingHost (va);
                    r->endChangeGesture(); other->endChangeGesture();
                }
            }
    };
    swapIn (inner->dummy, inner->state, false);   // module controls
    swapIn (*this, state, true);                  // type, on, routing (macros refill themselves)
    slotParams[(size_t) a]->refresh(); slotParams[(size_t) c]->refresh();
    pendingReset.fetch_or ((1 << a) | (1 << c));
    // mod cables follow their module
    mods->renameRoutes ([&] (const String& id) -> String {
        if (id.startsWith (pa)) return pc + id.substring (pa.length());
        if (id.startsWith (pc)) return pa + id.substring (pc.length());
        return {}; });
}
} // namespace detec

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
#if DETEC_PLUGIN == 2
    return new detec::PatchProcessor();
#elif DETEC_PLUGIN == 1
    return new detec::RackProcessor();
#else
    return new detec::DriveProcessor();
#endif
}
