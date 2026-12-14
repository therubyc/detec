#include "PluginProcessor.h"
#include "Saturation.h"

namespace id
{
    static const juce::String input = "input", lowCut = "lowcut", tone = "tone", drive = "drive",
        supernova = "supernova", character = "character", bias = "bias", highCut = "highcut",
        mix = "mix", output = "output";
}

DetecDriveProcessor::DetecDriveProcessor()
    : AudioProcessor (BusesProperties()
          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "DetecDrive", makeLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout DetecDriveProcessor::makeLayout()
{
    using namespace juce;
    auto hz = [] (float lo, float hi) { NormalisableRange<float> r (lo, hi); r.setSkewForCentre (std::sqrt (lo * hi)); return r; };

    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { id::input, 1 }, "Input", NormalisableRange<float> (-24.f, 24.f), 0.f, AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { id::lowCut, 1 }, "Low Cut", hz (20.f, 1000.f), 20.f, AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { id::tone, 1 }, "Tone", NormalisableRange<float> (0.f, 1.f), 1.f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { id::drive, 1 }, "Drive", NormalisableRange<float> (0.f, 24.f), 6.f, AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { id::supernova, 1 }, "Supernova", false));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { id::character, 1 }, "Character", StringArray { "Smooth", "Tube", "Fold", "Hard" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { id::bias, 1 }, "Bias", NormalisableRange<float> (0.f, 1.f), 0.3f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { id::highCut, 1 }, "High Cut", hz (1000.f, 20000.f), 20000.f, AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { id::mix, 1 }, "Mix", NormalisableRange<float> (0.f, 100.f), 100.f, AudioParameterFloatAttributes().withLabel ("%")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { id::output, 1 }, "Output", NormalisableRange<float> (-24.f, 12.f), 0.f, AudioParameterFloatAttributes().withLabel ("dB")));
    return l;
}

bool DetecDriveProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
        && out == layouts.getMainInputChannelSet();
}

void DetecDriveProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    const auto ch = (juce::uint32) juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels());
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, ch };

    lowCut.prepare (spec);  lowCut.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    highCut.prepare (spec); highCut.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    tone.prepare (spec);    tone.setType (juce::dsp::FirstOrderTPTFilterType::lowpass);

    oversampling.initProcessing ((size_t) samplesPerBlock);
    oversampling.reset();

    mixer.prepare (spec);
    mixer.setWetLatency ((float) oversampling.getLatencyInSamples());
    setLatencySamples ((int) std::round (oversampling.getLatencyInSamples()));

    for (auto* s : { &inGain, &drive, &outGain, &bias })
        s->reset (sampleRate, 0.02);   // 20 ms glide: no zipper noise when modulated
}

void DetecDriveProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    auto p = [this] (const juce::String& k) { return params.getRawParameterValue (k)->load(); };

    const auto n = buffer.getNumSamples();
    const auto chans = buffer.getNumChannels();

    inGain.setTargetValue (juce::Decibels::decibelsToGain (p (id::input)));
    drive.setTargetValue (juce::Decibels::decibelsToGain (p (id::drive) + (p (id::supernova) > 0.5f ? 20.f : 0.f)));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (p (id::output)));
    bias.setTargetValue (p (id::bias) * 0.6f);
    lowCut.setCutoffFrequency (p (id::lowCut));
    highCut.setCutoffFrequency (juce::jmin (p (id::highCut), (float) sr * 0.45f));
    tone.setCutoffFrequency (800.f * std::pow (25.f, p (id::tone)));   // 800 Hz .. 20 kHz
    mixer.setWetMixProportion (p (id::mix) / 100.f);
    const auto character = (detec::Character) (int) p (id::character);

    juce::dsp::AudioBlock<float> block (buffer);

    // input trim (per sample, so it can be modulated smoothly later)
    for (int i = 0; i < n; ++i)
    {
        const auto g = inGain.getNextValue();
        for (int c = 0; c < chans; ++c) buffer.getWritePointer (c)[i] *= g;
    }
    mixer.pushDrySamples (block);

    juce::dsp::ProcessContextReplacing<float> ctx (block);
    lowCut.process (ctx);
    tone.process (ctx);

    // drive runs at 4x sample rate to keep aliasing down
    auto up = oversampling.processSamplesUp (block);
    const auto upN = (int) up.getNumSamples();
    const auto step = n > 0 ? (float) n / (float) upN : 1.f;
    float acc = 0.f;
    for (int i = 0; i < upN; ++i)
    {
        acc += step;
        const bool advance = acc >= 1.f;
        if (advance) acc -= 1.f;
        const auto d = advance ? drive.getNextValue() : drive.getCurrentValue();
        const auto b = advance ? bias.getNextValue() : bias.getCurrentValue();
        for (size_t c = 0; c < up.getNumChannels(); ++c)
        {
            auto* s = up.getChannelPointer (c);
            s[i] = detec::saturate (character, s[i] * d, b);
        }
    }
    oversampling.processSamplesDown (block);

    highCut.process (ctx);
    mixer.mixWetSamples (block);

    for (int i = 0; i < n; ++i)
    {
        const auto g = outGain.getNextValue();
        for (int c = 0; c < chans; ++c) buffer.getWritePointer (c)[i] *= g;
    }
}

juce::AudioProcessorEditor* DetecDriveProcessor::createEditor()
{
    // Placeholder: JUCE's generic sliders. The Detec hardware UI from the mockup comes next.
    return new juce::GenericAudioProcessorEditor (*this);
}

void DetecDriveProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = params.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void DetecDriveProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        params.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DetecDriveProcessor();
}
