#include "Plugins.h"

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
        for (auto& t : moduleTypes())
            t.make()->addParams (l, pre + t.id + "_");
    }
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "rack_out", 1 }, "Rack Output", NormalisableRange<float> (-24.f, 12.f), 0.f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")));
    return l;
}

RackProcessor::RackProcessor() : DetecProcessor (rackLayout())
{
    for (int s = 0; s < numSlots; ++s)
        for (auto& t : moduleTypes())
        {
            auto m = t.make();
            m->bind (state, "s" + String (s + 1) + "_" + t.id + "_");
            slots[(size_t) s].push_back (std::move (m));
        }
}

void RackProcessor::prepareToPlay (double sr, int block)
{
    for (auto& slot : slots)
        for (auto& m : slot) m->prepare (specFor (sr, block, getTotalNumOutputChannels()));
    outGain.reset (sr, 0.02);
    lastLatency = -1;
}

void RackProcessor::processBlock (AudioBuffer<float>& b, MidiBuffer&)
{
    ScopedNoDenormals nd;
    const auto t = readTime (getPlayHead());
    int latency = 0;
    if (const int r = pendingReset.exchange (0))
        for (int s = 0; s < numSlots; ++s)
            if (r & (1 << s)) for (auto& m : slots[(size_t) s]) m->reset();
    for (int s = 0; s < numSlots; ++s)
    {
        const auto pre = "s" + String (s + 1) + "_";
        const int type = (int) state.getRawParameterValue (pre + "type")->load();
        const bool on = state.getRawParameterValue (pre + "on")->load() > 0.5f;
        if (type <= 0 || ! on) continue;
        auto& m = *slots[(size_t) s][(size_t) type - 1];
        m.process (b, t);
        latency += m.latency();
    }
    if (latency != lastLatency) { lastLatency = latency; setLatencySamples (latency); }

    outGain.setTargetValue (Decibels::decibelsToGain (state.getRawParameterValue ("rack_out")->load()));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float g = outGain.getNextValue();
        for (int c = 0; c < b.getNumChannels(); ++c) b.getWritePointer (c)[i] *= g;
    }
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
        { "TREMOLO DREAM",  { { { "gate", "SOFT TREM" }, { "echo", "DARK HALLWAY" }, { "pan", "SLOW SWAY" }, { "", "" } } } },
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
        if (type > 0)
        {
            auto& m = *slots[(size_t) s][(size_t) type - 1];
            const auto list = m.presets();
            for (size_t k = 0; k < list.size(); ++k)
                if (list[k].name == presetName) m.applyPreset (state, pre + modId + "_", (int) k);
        }
    }
}

void RackProcessor::swapSlots (int a, int c)
{
    if (a < 0 || c < 0 || a >= numSlots || c >= numSlots || a == c) return;
    const auto pa = "s" + String (a + 1) + "_", pc = "s" + String (c + 1) + "_";
    for (auto* prm : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (prm))
            if (r->getParameterID().startsWith (pa))
                if (auto* other = state.getParameter (pc + r->getParameterID().substring (pa.length())))
                {
                    const float va = r->getValue(), vc = other->getValue();
                    r->beginChangeGesture(); other->beginChangeGesture();
                    r->setValueNotifyingHost (vc); other->setValueNotifyingHost (va);
                    r->endChangeGesture(); other->endChangeGesture();
                }
    pendingReset.fetch_or ((1 << a) | (1 << c));
}
} // namespace detec

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
#if DETEC_RACK
    return new detec::RackProcessor();
#else
    return new detec::DriveProcessor();
#endif
}
