// Renders every preset of every module (and every rack preset) through the real DSP.
// Usage: DetecRender <sourceDir> <outDir>   -> writes WAVs + manifest.json
#include "../src/plugins/Plugins.h"
#include <juce_audio_formats/juce_audio_formats.h>
using namespace juce;

static AudioBuffer<float> load (const File& f)
{
    AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (f));
    AudioBuffer<float> b (2, (int) r->lengthInSamples);
    r->read (&b, 0, b.getNumSamples(), 0, true, true);
    return b;
}

static void save (const AudioBuffer<float>& b, const File& f)
{
    f.deleteFile();
    WavAudioFormat wav;
    std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (new FileOutputStream (f), 44100, 2, 16, {}, 0));
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

static AudioBuffer<float> run (detec::RackProcessor& rack, const AudioBuffer<float>& src)
{
    AudioBuffer<float> out (src);
    rack.setPlayConfigDetails (2, 2, 44100, 512);
    rack.prepareToPlay (44100, 512);
    MidiBuffer m;
    for (int pos = 0; pos < out.getNumSamples(); pos += 512)
    {
        const int n = jmin (512, out.getNumSamples() - pos);
        AudioBuffer<float> blk (out.getArrayOfWritePointers(), 2, pos, n);
        rack.processBlock (blk, m);
    }
    // compensate latency so files line up with the dry source
    const int lat = rack.getLatencySamples();
    if (lat > 0)
        for (int c = 0; c < 2; ++c)
        {
            auto* d = out.getWritePointer (c);
            std::memmove (d, d + lat, sizeof (float) * (size_t) (out.getNumSamples() - lat));
            FloatVectorOperations::clear (d + out.getNumSamples() - lat, lat);
        }
    const float pk = out.getMagnitude (0, out.getNumSamples());
    if (pk > 0.95f) out.applyGain (0.95f / pk);   // only to keep the MP3 from clipping
    return out;
}

static void set (detec::RackProcessor& r, const String& id, float v)
{
    auto* p = r.state.getParameter (id);
    p->setValueNotifyingHost (p->convertTo0to1 (v));
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    const File src (argv[1]), dst (argv[2]);
    dst.createDirectory();
    const std::map<String, String> sourceFor { { "drive", "drums_bass.wav" }, { "gate", "pad.wav" }, { "echo", "pluck.wav" }, { "pan", "mix.wav" }, { "filter", "mix.wav" }, { "filter2", "mix.wav" }, { "rack", "mix.wav" } };
    String json = "{\n";

    for (size_t t = 0; t < detec::moduleTypes().size(); ++t)
    {
        const auto& type = detec::moduleTypes()[t];
        const auto source = load (src.getChildFile (sourceFor.at (type.id)));
        json << "  \"" << type.id << "\": {\"source\": \"" << sourceFor.at (type.id).upToFirstOccurrenceOf (".", false, false) << "\", \"presets\": [";
        const auto presets = type.make()->presets();
        for (size_t i = 0; i < presets.size(); ++i)
        {
            detec::RackProcessor rack;
            for (int s = 0; s < 4; ++s) set (rack, "s" + String (s + 1) + "_type", 0.f);
            set (rack, "s1_type", (float) t + 1);
            rack.slots[0][t]->applyPreset (rack.state, "s1_" + type.id + "_", (int) i);
            const auto file = type.id + "_" + String ((int) i + 1).paddedLeft ('0', 2) + ".wav";
            save (run (rack, source), dst.getChildFile (file));
            json << (i ? ", " : "") << "[\"" << presets[i].name << "\", \"" << file.upToFirstOccurrenceOf (".", false, false) << "\"]";
        }
        json << "]},\n";
        printf ("%s: %d presets\n", type.id.toRawUTF8(), (int) presets.size());
    }

    const auto mix = load (src.getChildFile ("mix.wav"));
    json << "  \"rack\": {\"source\": \"mix\", \"presets\": [";
    for (size_t i = 0; i < detec::RackProcessor::rackPresets().size(); ++i)
    {
        detec::RackProcessor rack;
        rack.applyRackPreset ((int) i);
        const auto file = "rack_" + String ((int) i + 1).paddedLeft ('0', 2) + ".wav";
        save (run (rack, mix), dst.getChildFile (file));
        String desc;
        for (auto& sl : detec::RackProcessor::rackPresets()[i].slots)
            if (String (sl.first).isNotEmpty()) desc << (desc.isEmpty() ? "" : " > ") << String (sl.first).toUpperCase() << " " << String (sl.second).toUpperCase();
        json << (i ? ", " : "") << "[\"" << detec::RackProcessor::rackPresets()[i].name << "\", \"" << file.upToFirstOccurrenceOf (".", false, false) << "\", \"" << desc << "\"]";
    }
    json << "]}\n}\n";
    dst.getChildFile ("manifest.json").replaceWithText (json);
    printf ("rack: %d presets\n", (int) detec::RackProcessor::rackPresets().size());
    return 0;
}
