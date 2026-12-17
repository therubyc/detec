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

const std::vector<DriveProcessor::Preset>& DriveProcessor::presets()
{
    // character: 0 Tube 1 Tape 2 Fold 3 Density 4 Spiral 5 Purest 6 Mojo 7 DeRez
    static const std::vector<Preset> p {
        { "EArtH", { { "drive", 3.f }, { "character", 0.f }, { "algoa", .45f }, { "algob", .2f }, { "lowcut", 30.f }, { "tone", .7f }, { "highcut", 12000.f }, { "mix", 100.f }, { "output", -2.f }, { "supernova", 0.f }, { "anti", 0.f }, { "raw", 0.f } } },
        { "dUSt",  { { "drive", 6.2f }, { "character", 3.f }, { "algoa", .5f }, { "algob", .15f }, { "lowcut", 120.f }, { "tone", .55f }, { "highcut", 7000.f }, { "mix", 80.f }, { "output", -4.f }, { "supernova", 0.f }, { "anti", 0.f }, { "raw", 1.f } } },
        { "rUSt",  { { "drive", 6.f }, { "character", 0.f }, { "algoa", .8f }, { "algob", .6f }, { "lowcut", 80.f }, { "tone", .8f }, { "highcut", 9000.f }, { "mix", 100.f }, { "output", -8.f }, { "supernova", 0.f }, { "anti", 0.f }, { "raw", 0.f } } },
        { "HEAt",  { { "drive", 7.5f }, { "character", 6.f }, { "algoa", .4f }, { "algob", 0.f }, { "lowcut", 40.f }, { "tone", 1.f }, { "highcut", 16000.f }, { "mix", 100.f }, { "output", -10.f }, { "supernova", 0.f }, { "anti", 0.f }, { "raw", 0.f } } },
        { "SCrAP", { { "drive", 5.f }, { "character", 7.f }, { "algoa", .6f }, { "algob", .5f }, { "lowcut", 200.f }, { "tone", .9f }, { "highcut", 6000.f }, { "mix", 60.f }, { "output", -6.f }, { "supernova", 1.f }, { "anti", 0.f }, { "raw", 1.f } } },
        { "SoFt",  { { "drive", 2.f }, { "character", 4.f }, { "algoa", .4f }, { "algob", 0.f }, { "lowcut", 20.f }, { "tone", .85f }, { "highcut", 18000.f }, { "mix", 50.f }, { "output", 0.f }, { "supernova", 0.f }, { "anti", 0.f }, { "raw", 0.f } } },
    };
    return p;
}

void DriveProcessor::applyPreset (int i)
{
    currentPreset = (i + (int) presets().size()) % (int) presets().size();
    for (auto& [k, v] : presets()[(size_t) currentPreset].values)
        if (auto* prm = state.getParameter (k))
        {
            prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture();
        }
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
