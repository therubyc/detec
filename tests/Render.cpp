// Renders every preset of every module (and every rack preset) through the real DSP.
// Usage: DetecRender <sourceDir> <outDir>   -> writes WAVs + manifest.json
#include "../src/plugins/Plugins.h"
#include "../src/plugins/Patch.h"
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

static AudioBuffer<float> run (AudioProcessor& rack, const AudioBuffer<float>& src)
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
    if (argc > 1 && String (argv[1]) == "--sweep")
    {   // stability + self-oscillation check of the analog core
        Random r (3);
        for (int model = 0; model < 4; ++model)
            for (int mode = 0; mode < 6; ++mode)
                for (float reso : { 0.f, 0.6f, 1.0f, 1.2f })
                {
                    detec::AnalogFilter f; f.prepare (44100); f.set (model, mode, reso, 1.f);
                    float pk = 0, tail = 0; bool bad = false;
                    for (int i = 0; i < 88200; ++i)
                    {
                        const float x = i < 44100 ? (r.nextFloat() * 2 - 1) * 0.8f : 0.f;   // 1 s noise, then silence
                        const float fc = 200.f * std::pow (2.f, 6.f * (float) (i % 22050) / 22050.f);
                        const float y = f.process (x, 0, i < 44100 ? fc : 440.f);
                        if (! std::isfinite (y)) bad = true;
                        pk = jmax (pk, std::abs (y));
                        if (i > 80000) tail = jmax (tail, std::abs (y));
                    }
                    printf ("model %d mode %d reso %.1f  peak %6.2f  tail-in-silence %6.3f %s\n", model, mode, reso, pk, tail, bad ? "NAN" : "");
                }
        return 0;
    }
    const File src (argv[1]), dst (argv[2]);
    dst.createDirectory();
    const std::map<String, String> sourceFor { { "drive", "drums_bass.wav" }, { "gate", "pad.wav" }, { "echo", "pluck.wav" }, { "pan", "mix.wav" }, { "filter", "mix.wav" }, { "filter2", "mix.wav" }, { "rack", "mix.wav" }, { "capacitor", "mix.wav" }, { "pressure", "drums_bass.wav" }, { "point", "drums_bass.wav" }, { "galactic", "pluck.wav" }, { "totape", "mix.wav" }, { "conch", "mix.wav" }, { "conbus", "mix.wav" }, { "channel9", "mix.wav" }, { "busscol", "mix.wav" }, { "tube2", "drums_bass.wav" }, { "mackity", "drums_bass.wav" }, { "distort", "drums_bass.wav" }, { "cabs", "drums_bass.wav" }, { "ensemble", "pad.wav" }, { "vibrato", "pad.wav" }, { "melt", "pluck.wav" }, { "matrixverb", "pluck.wav" }, { "tapedelay", "pluck.wav" }, { "air", "mix.wav" }, { "prism", "pluck.wav" }, { "phaser", "pad.wav" }, { "shift", "pluck.wav" }, { "plate", "pluck.wav" }, { "crush", "drums_bass.wav" }, { "alter", "voice.wav" }, { "righteous", "mix.wav" }, { "desk", "mix.wav" }, { "coils", "mix.wav" }, { "interstage", "mix.wav" }, { "huge", "drums_bass.wav" }, { "gringer", "drums_bass.wav" }, { "chamber", "pluck.wav" }, { "verbity", "pluck.wav" }, { "deess", "voice.wav" }, { "flutter", "pad.wav" }, { "chorus", "pad.wav" }, { "taps", "pluck.wav" }, { "eq", "mix.wav" }, { "comp", "drums_bass.wav" } };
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
            rack.slots[0][t]->applyPreset (rack.inner->state, "s1_" + type.id + "_", (int) i);
            const auto file = type.id + "_" + String ((int) i + 1).paddedLeft ('0', 2) + ".wav";
            save (run (rack, source), dst.getChildFile (file));
            json << (i ? ", " : "") << "[\"" << presets[i].name << "\", \"" << file.upToFirstOccurrenceOf (".", false, false) << "\"]";
        }
        json << "]},\n";
        printf ("%s: %d presets\n", type.id.toRawUTF8(), (int) presets.size());
    }

    const auto mix = load (src.getChildFile ("mix.wav"));
    json << "  \"rack\": {\"source\": \"mix\", \"presets\": [";
    auto descOf = [] (size_t i) {
        String desc;
        for (auto& sl : detec::RackProcessor::rackPresets()[i].slots)
            if (String (sl.first).isNotEmpty()) desc << (desc.isEmpty() ? "" : " > ") << String (sl.first).toUpperCase() << " " << String (sl.second).toUpperCase();
        return desc; };
    bool first = true;
    for (size_t i = 0; i < detec::RackProcessor::rackPresets().size(); ++i)
    {
        if (detec::RackProcessor::rackPresetCategory ((int) i).startsWith ("DDS CLAUDE MIX")) continue;
        detec::RackProcessor rack;
        rack.applyRackPreset ((int) i);
        const auto file = "rack_" + String ((int) i + 1).paddedLeft ('0', 2) + ".wav";
        save (run (rack, mix), dst.getChildFile (file));
        json << (first ? "" : ", ") << "[\"" << detec::RackProcessor::rackPresets()[i].name << "\", \"" << file.upToFirstOccurrenceOf (".", false, false) << "\", \"" << descOf (i) << "\"]";
        first = false;
    }
    json << "]},\n";
    // DDs Claude Mix bank: one section per instrument, each with a fitting source
    const std::vector<std::pair<String, String>> banks { { "VOCALS", "voice" }, { "DRUMS", "drums_bass" }, { "BASS", "drums_bass" },
        { "GUITARS", "pluck" }, { "KEYS AND SYNTHS", "pad" }, { "BUSSES AND MASTER", "mix" }, { "FX RETURNS", "pluck" } };
    for (auto& [sub, source] : banks)
    {
        const auto srcBuf = load (src.getChildFile (source + ".wav"));
        json << "  \"mix_" << sub.toLowerCase().replace (" ", "_") << "\": {\"source\": \"" << source << "\", \"presets\": [";
        bool f = true;
        for (size_t i = 0; i < detec::RackProcessor::rackPresets().size(); ++i)
        {
            if (detec::RackProcessor::rackPresetCategory ((int) i) != "DDS CLAUDE MIX/" + sub) continue;
            detec::RackProcessor rack;
            rack.applyRackPreset ((int) i);
            const auto file = "mixbank_" + String ((int) i + 1).paddedLeft ('0', 3) + ".wav";
            save (run (rack, srcBuf), dst.getChildFile (file));
            json << (f ? "" : ", ") << "[\"" << detec::RackProcessor::rackPresets()[i].name << "\", \"" << file.upToFirstOccurrenceOf (".", false, false) << "\", \"" << descOf (i) << "\"]";
            f = false;
        }
        json << "]},\n";
    }
    json << "  \"patch\": {\"source\": \"mix\", \"presets\": [";
    for (size_t i = 0; i < detec::PatchProcessor::patchPresets().size(); ++i)
    {
        detec::PatchProcessor pp;
        pp.applyPatchPreset ((int) i);
        const auto file = "patch_" + String ((int) i + 1).paddedLeft ('0', 2) + ".wav";
        save (run (pp, mix), dst.getChildFile (file));
        json << (i ? ", " : "") << "[\"" << detec::PatchProcessor::patchPresets()[i].name << "\", \"" << file.upToFirstOccurrenceOf (".", false, false) << "\"]";
    }
    json << "]},\n";

    // Console demo: three stems summed plainly vs. through the Console system (Ch on every stem, Buss on the sum)
    {
        auto rackWith = [] (const char* preset) {
            auto r = std::make_unique<detec::RackProcessor>();
            for (int i = 0; i < (int) detec::RackProcessor::rackPresets().size(); ++i)
                if (String (detec::RackProcessor::rackPresets()[(size_t) i].name) == preset) r->applyRackPreset (i);
            return r; };
        auto onlyModule = [] (const char* id, const char* preset) {
            auto r = std::make_unique<detec::RackProcessor>();
            for (int s = 0; s < 4; ++s) set (*r, "s" + String (s + 1) + "_type", 0.f);
            for (size_t t = 0; t < detec::moduleTypes().size(); ++t)
                if (detec::moduleTypes()[t].id == id)
                {
                    set (*r, "s1_type", (float) t + 1);
                    const auto ps = r->slots[0][t]->presets();
                    for (size_t q = 0; q < ps.size(); ++q) if (ps[q].name == preset) r->slots[0][t]->applyPreset (r->inner->state, "s1_" + String (id) + "_", (int) q);
                }
            return r; };
        const char* stems[] = { "drums_bass.wav", "pad.wav", "pluck.wav" };
        auto sum = [&] (std::function<AudioBuffer<float> (int, const AudioBuffer<float>&)> perStem) {
            AudioBuffer<float> out;
            for (int i = 0; i < 3; ++i)
            {
                auto b = perStem (i, load (src.getChildFile (stems[i])));
                if (out.getNumSamples() == 0) { out.setSize (2, b.getNumSamples()); out.clear(); }
                for (int c = 0; c < 2; ++c) out.addFrom (c, 0, b, c, 0, jmin (b.getNumSamples(), out.getNumSamples()), 0.5f);
            }
            return out; };
        auto plain = sum ([] (int, const AudioBuffer<float>& b) { return b; });
        auto bare = sum ([&] (int, const AudioBuffer<float>& b) { auto r = onlyModule ("conch", "UNITY"); return run (*r, b); });
        { auto r = onlyModule ("conbus", "UNITY"); bare = run (*r, bare); }
        const char* trackPresets[] = { "CONSOLE DRUMS", "CONSOLE SYNTH", "CONSOLE TRACK" };
        auto full = sum ([&] (int i, const AudioBuffer<float>& b) { auto r = rackWith (trackPresets[i]); return run (*r, b); });
        { auto r = rackWith ("CONSOLE MASTER"); full = run (*r, full); }
        save (plain, dst.getChildFile ("console_01.wav"));
        save (bare, dst.getChildFile ("console_02.wav"));
        save (full, dst.getChildFile ("console_03.wav"));
        json << "  \"consoledemo\": {\"source\": \"mix\", \"presets\": [[\"PLAIN SUM (NO CONSOLE)\", \"console_01\"], "
                "[\"CONSOLE CH ON EACH STEM + CONSOLE BUSS\", \"console_02\"], [\"CONSOLE TRACK PRESETS + CONSOLE MASTER\", \"console_03\"]]}\n";
    }
    json << "}\n";
    dst.getChildFile ("manifest.json").replaceWithText (json);
    printf ("rack: %d presets\n", (int) detec::RackProcessor::rackPresets().size());
    return 0;
}
