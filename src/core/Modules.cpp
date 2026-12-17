#include "Modules.h"
#include "../Saturation.h"

namespace detec
{
const std::vector<ModuleType>& moduleTypes()
{
    static const std::vector<ModuleType> t {
        { "drive", "Drive", [] { return std::make_unique<DriveModule>(); } },
        { "gate",  "Gate",  [] { return std::make_unique<GateModule>(); } },
        { "echo",  "Echo",  [] { return std::make_unique<EchoModule>(); } },
        { "pan",   "Pan",   [] { return std::make_unique<PanModule>(); } },
        { "filter", "Filter",  [] { return std::make_unique<FilterModule>(); } },
        { "filter2", "Dual", [] { return std::make_unique<DualFilterModule>(); } },
    };
    return t;
}

using PS = ParamSpec;
static PS fl (const char* k, const char* n, float lo, float hi, float def, const char* unit = "", float centre = -1, const char* tip = "")
{
    PS s; s.key = k; s.name = n; s.lo = lo; s.hi = hi; s.def = def; s.unit = unit; s.centre = centre; s.tip = tip; return s;
}
static PS ch (const char* k, const char* n, juce::StringArray c, int def, const char* tip = "")
{
    PS s; s.key = k; s.name = n; s.kind = PS::Choice; s.choices = c; s.def = (float) def; s.hi = (float) (c.size() - 1); s.tip = tip; return s;
}
static PS bo (const char* k, const char* n, bool def, const char* tip = "")
{
    PS s; s.key = k; s.name = n; s.kind = PS::Bool; s.def = def ? 1.f : 0.f; s.tip = tip; return s;
}

// =================================================================== DRIVE
const DriveModule::CharInfo DriveModule::characters[numCharacters] = {
    { "Tube",    "OUR OWN TRIODE STAGE",          "DETEC",      "BIAS",      "SAG" },
    { "Tape",    "SOFT KNEE, SQUASHES BEFORE IT CLIPS", "DETEC", "KNEE",     "" },
    { "Fold",    "WAVEFOLDER, GOES METALLIC",     "DETEC",      "SYMMETRY",  "" },
    { "Density", "SMOOTHEST SATURATION",          "AIRWINDOWS", "DENSITY",   "HIGHPASS" },
    { "Spiral",  "SMOOTH, NO HARD EDGE",          "AIRWINDOWS", "",          "" },
    { "Purest",  "DRIVE THAT ONLY ACTS ON PEAKS", "AIRWINDOWS", "INTENSITY", "" },
    { "Mojo",    "FAT, LOUD, BEEFY",              "AIRWINDOWS", "",          "" },
    { "DeRez",   "SAMPLE RATE AND BIT CRUSH",     "AIRWINDOWS", "RATE",      "REZ" },
};

std::vector<ParamSpec> DriveModule::specs() const
{
    juce::StringArray names;
    for (auto& c : characters) names.add (c.name);
    return {
        fl ("drive", "Drive", 0.f, 10.f, 2.5f, "", -1, "DRIVE - HOW HARD THE STAGE IS PUSHED (UP TO +24 DB)"),
        ch ("character", "Character", names, 0, "CHARACTER - THE CIRCUIT. DETEC OWN OR AIRWINDOWS"),
        fl ("algoa", "Algo A", 0.f, 1.f, 0.4f, "", -1, "ALGO A - FIRST CONTROL OF THE CHOSEN CHARACTER"),
        fl ("algob", "Algo B", 0.f, 1.f, 0.f, "", -1, "ALGO B - SECOND CONTROL OF THE CHOSEN CHARACTER"),
        bo ("supernova", "Supernova", false, "SUPERNOVA - +20 DB MORE DRIVE"),
        bo ("anti", "Anti", false, "ANTI - HEAR ONLY WHAT THE DRIVE ADDS"),
        bo ("raw", "Raw", false, "RAW - NO OVERSAMPLING, GRITTIER ALIASING"),
        bo ("inout", "In/Out", true, "IN / OUT - CLICK-FREE BYPASS"),
        bo ("link", "Link", false, "LINK - OUTPUT FOLLOWS DRIVE, LOUDNESS STAYS ROUGHLY EVEN"),
        fl ("input", "Input", -12.f, 12.f, 0.f, "dB", -1, "INPUT - TRIM BEFORE EVERYTHING"),
        fl ("lowcut", "Low Cut", 20.f, 400.f, 20.f, "Hz", 90.f, "LOW CUT - KEEPS LOWS OUT OF THE DRIVE"),
        fl ("tone", "Tone", 0.f, 1.f, 1.f, "", -1, "TONE - DARKENS WHAT HITS THE DRIVE"),
        fl ("highcut", "High Cut", 3000.f, 20000.f, 20000.f, "Hz", 8000.f, "HIGH CUT - TAMES FIZZ AFTER THE DRIVE"),
        fl ("mix", "Mix", 0.f, 100.f, 100.f, "%", -1, "MIX - PARALLEL BLEND WITH THE CLEAN SIGNAL"),
        fl ("output", "Output", -12.f, 12.f, 0.f, "dB", -1, "OUTPUT - FINAL LEVEL"),
    };
}

void DriveModule::prepare (const juce::dsp::ProcessSpec& spec)
{
    sr = spec.sampleRate;
    juce::dsp::ProcessSpec s2 = spec; s2.numChannels = juce::jmax (2u, spec.numChannels);
    lowCut.prepare (s2);  lowCut.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    highCut.prepare (s2); highCut.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    tone.prepare (s2);    tone.setType (juce::dsp::FirstOrderTPTFilterType::lowpass);
    oversampling.initProcessing ((size_t) spec.maximumBlockSize);
    dryDelay.prepare (s2); rawDelay.prepare (s2);
    dryDelay.setDelay (oversampling.getLatencyInSamples());
    rawDelay.setDelay (oversampling.getLatencyInSamples());
    dry.setSize ((int) s2.numChannels, (int) spec.maximumBlockSize);
    for (auto* v : { &inGain, &drive, &outGain, &mix, &active })
        v->reset (sr, 0.02);
    active.setCurrentAndTargetValue (1.f);
    reset();
}

void DriveModule::reset()
{
    lowCut.reset(); highCut.reset(); tone.reset(); oversampling.reset();
    dryDelay.reset(); rawDelay.reset();
    density = {}; purest = {}; derez = {};
    sagEnv[0] = sagEnv[1] = 0.f;
}

void DriveModule::saturateBlock (juce::dsp::AudioBlock<float>& blk, double rate, int character, float a, float b)
{
    const int n = (int) blk.getNumSamples(), chans = juce::jmin (2, (int) blk.getNumChannels());
    const int factor = juce::jmax (1, (int) std::round (rate / sr));
    const double scale = rate / 44100.0;
    const float sagRel = std::exp (-1.f / (0.08f * (float) rate));
    for (int i = 0; i < n; ++i)
    {
        const float d = (i % factor == 0) ? drive.getNextValue() : drive.getCurrentValue();
        double x[2];
        for (int c = 0; c < chans; ++c) x[c] = blk.getSample (c, i) * d;
        if (character == 7)
            derez.processFrame (x, chans, 0.15 + 0.85 * (1.0 - a), 1.0 - b, scale);
        else
            for (int c = 0; c < chans; ++c)
            {
                double& v = x[c];
                switch (character)
                {
                    case 0: {   // Tube: bias + sag (bias rises with level)
                        const float lvl = (float) std::fabs (v);
                        sagEnv[c] = lvl > sagEnv[c] ? lvl : lvl + sagRel * (sagEnv[c] - lvl);
                        v = shapeTube ((float) v, a * 0.6f + b * juce::jmin (1.f, sagEnv[c]) * 0.5f);
                        break; }
                    case 1: v = shapeTape ((float) v, a); break;
                    case 2: v = shapeFold ((float) v, a); break;
                    case 3: v = density.process (v, c, a, b, scale); break;
                    case 4: v = aw::spiral (v); break;
                    case 5: v = purest.process (v, c, a); break;
                    case 6: v = aw::mojo (v); break;
                    default: break;
                }
            }
        for (int c = 0; c < chans; ++c)
            blk.setSample (c, i, (float) (4.0 * std::tanh (x[c] / 4.0)));   // safety ceiling around +12 dB
    }
}

void DriveModule::process (juce::AudioBuffer<float>& buffer, const TimeInfo&)
{
    const auto n = buffer.getNumSamples();
    const auto chans = buffer.getNumChannels();
    const float driveDb = p ("drive") * 2.4f + (p ("supernova") > 0.5f ? 20.f : 0.f);
    const bool raw = p ("raw") > 0.5f, anti = p ("anti") > 0.5f;
    const int character = juce::jlimit (0, numCharacters - 1, (int) p ("character"));

    inGain.setTargetValue (juce::Decibels::decibelsToGain (p ("input")));
    drive.setTargetValue (juce::Decibels::decibelsToGain (driveDb));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (p ("output") - (p ("link") > 0.5f ? driveDb * 0.5f : 0.f)));
    mix.setTargetValue (p ("mix") / 100.f);
    active.setTargetValue (p ("inout") > 0.5f ? 1.f : 0.f);
    const float lc = p ("lowcut"), hc = p ("highcut");
    lowCut.setCutoffFrequency (lc);
    highCut.setCutoffFrequency (juce::jmin (hc, (float) sr * 0.45f));
    tone.setCutoffFrequency (800.f * std::pow (25.f, p ("tone")));

    // dry copy, delayed to line up with the oversampled path
    for (int c = 0; c < chans; ++c)
    {
        auto* d = dry.getWritePointer (c);
        auto* s = buffer.getReadPointer (c);
        for (int i = 0; i < n; ++i) { dryDelay.pushSample (c, s[i]); d[i] = dryDelay.popSample (c); }
    }

    for (int i = 0; i < n; ++i)
    {
        const auto g = inGain.getNextValue();
        for (int c = 0; c < chans; ++c) buffer.getWritePointer (c)[i] *= g;
    }
    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> ctx (block);
    if (lc > 21.f) lowCut.process (ctx);
    tone.process (ctx);

    const float a = p ("algoa"), b = p ("algob");
    if (! raw)
    {
        auto up = oversampling.processSamplesUp (block);
        saturateBlock (up, sr * (double) oversampling.getOversamplingFactor(), character, a, b);
        oversampling.processSamplesDown (block);
    }
    else
    {
        saturateBlock (block, sr, character, a, b);
        for (int c = 0; c < chans; ++c)
        {
            auto* s = buffer.getWritePointer (c);
            for (int i = 0; i < n; ++i) { rawDelay.pushSample (c, s[i]); s[i] = rawDelay.popSample (c); }
        }
    }
    if (hc < 19900.f) highCut.process (ctx);

    for (int i = 0; i < n; ++i)
    {
        const float m = mix.getNextValue(), og = outGain.getNextValue(), on = active.getNextValue();
        for (int c = 0; c < chans; ++c)
        {
            const float d = dry.getSample (c, i);
            float w = buffer.getSample (c, i);
            if (anti) w -= d;
            const float out = (d * (anti ? 0.f : 1.f - m) + w * m) * og;
            buffer.setSample (c, i, d + on * (out - d));
        }
    }
    updateMeter (buffer);
}

// =================================================================== GATE
const float GateModule::patterns[4][numSteps] = {
    { 1, 0, .6f, 0, 1, 0, .6f, 1, 1, 0, .6f, 0, 1, .4f, .6f, 0 },
    { 1, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, .5f, 0, 1, 0 },
    { 1, 0, 0, 0, .7f, 0, 0, 0, 1, 0, 0, .5f, .7f, 0, .5f, 0 },
    { 1, .25f, .5f, .75f, 1, .25f, .5f, .75f, 1, .25f, .5f, .75f, 1, .75f, .5f, .25f },
};


// rate: 0 1/8, 1 1/16, 2 1/32, 3 1/8T, 4 1/16T   mode: 0 Gate, 1 Trem, 2 Pan
const std::vector<GateModule::Pattern>& GateModule::patternList()
{
    static const std::vector<Pattern> p {
        { "CLASSIC 16THS", 1, 0, .5f, 1.f, 15.f, 0.f,   { 1,1,1,1, 1,1,1,1, 1,1,1,1, 1,1,1,1 } },
        { "OFFBEAT PUMP",  1, 0, .95f, 25.f, 40.f, 0.f, { 0,0,1,1, 0,0,1,1, 0,0,1,1, 0,0,1,1 } },
        { "GALLOP",        1, 0, .45f, 1.f, 12.f, 0.f,  { 1,0,1,1, 1,0,1,1, 1,0,1,1, 1,0,1,1 } },
        { "STUTTER",       2, 0, .4f, .5f, 8.f, 0.f,    { 1,1,1,1, 0,0,1,0, 1,1,0,1, 1,0,0,0 } },
        { "TRIPLET CHOP",  4, 0, .5f, 1.f, 10.f, 0.f,   { 1,0,1, 1,0,1, 1,1,0, 1,0,1, 1,0,1,0 } },
        { "DOTTED",        1, 0, .6f, 1.f, 20.f, 0.f,   { 1,0,0,1, 0,0,1,0, 0,1,0,0, 1,0,1,0 } },
        { "HALF-TIME",     0, 0, .7f, 2.f, 30.f, 0.f,   { 1,0,0,1, 0,0,1,0, 1,0,0,1, 0,0,1,0 } },
        { "BROKEN BEAT",   1, 0, .55f, 1.f, 18.f, .3f,  { 1,0,.6f,0, 0,1,0,.6f, 1,0,0,1, 0,.6f,1,0 } },
        { "ROLL UP",       1, 0, .6f, 1.f, 15.f, 0.f,   { .25f,.3f,.35f,.4f, .45f,.5f,.55f,.6f, .65f,.7f,.75f,.8f, .85f,.9f,.95f,1 } },
        { "SWING HOUSE",   1, 0, .6f, 2.f, 25.f, .55f,  { 1,0,1,0, 1,0,1,1, 1,0,1,0, 1,1,1,0 } },
        { "SOFT TREM",     0, 1, 1.f, 10.f, 60.f, 0.f,  { 1,1,1,1, 1,1,1,1, 1,1,1,1, 1,1,1,1 } },
        { "WOBBLE TREM",   1, 1, 1.f, 5.f, 40.f, 0.f,   { 1,.5f,1,.5f, 1,.5f,1,.5f, 1,.5f,1,.5f, 1,.5f,1,.5f } },
        { "PAN BOUNCE",    1, 2, 1.f, 15.f, 15.f, 0.f,  { 0,1,0,1, 0,1,0,1, 0,1,0,1, 0,1,0,1 } },
        { "PAN WALK",      1, 2, 1.f, 30.f, 30.f, 0.f,  { 0,.25f,.5f,.75f, 1,.75f,.5f,.25f, 0,.25f,.5f,.75f, 1,.75f,.5f,.25f } },
        { "DOTS",          1, 0, .2f, .5f, 5.f, 0.f,    { 1,0,0,0, 1,0,0,0, 1,0,0,0, 1,0,0,1 } },
        { "BUILD-UP",      2, 0, .5f, .5f, 8.f, 0.f,    { 1,0,0,0, 1,0,0,0, 1,0,1,0, 1,1,1,1 } },
    };
    return p;
}

static void setParam (juce::AudioProcessorValueTreeState& st, const juce::String& id, float v)
{
    if (auto* prm = st.getParameter (id))
    {
        prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture();
    }
}

std::vector<Preset> GateModule::presets() const
{
    std::vector<Preset> out;
    for (auto& g : patternList())
    {
        Preset p { g.name, { { "rate", (float) g.rate }, { "mode", (float) g.mode }, { "length", g.length },
                             { "attack", g.attack }, { "release", g.release }, { "swing", g.swing } } };
        for (int i = 0; i < numSteps; ++i) p.values.push_back ({ "st" + juce::String (i + 1), g.steps[i] });
        out.push_back (p);
    }
    return out;
}

void GateModule::randomise (juce::AudioProcessorValueTreeState& st, const juce::String& pre)
{
    juce::Random r;
    for (int s = 0; s < numSteps; ++s)
    {
        const float x = r.nextFloat();
        setParam (st, pre + "st" + juce::String (s + 1), s % 4 == 0 ? 1.f : (x < .45f ? 0.f : (x < .75f ? 1.f : .5f)));
    }
}

std::vector<ParamSpec> GateModule::specs() const
{
    std::vector<ParamSpec> v {
        fl ("depth", "Depth", 0.f, 1.f, 1.f, "", -1, "DEPTH - HOW HARD THE PATTERN CUTS"),
        ch ("mode", "Mode", { "Gate", "Trem", "Pan" }, 0, "MODE - VOLUME STEPS, SMOOTH TREMOLO OR PAN JUMPS"),
        ch ("rate", "Rate", { "1/8", "1/16", "1/32", "1/8T", "1/16T" }, 1, "RATE - LENGTH OF ONE STEP"),
        fl ("length", "Length", 0.05f, 1.f, 0.6f, "", -1, "LENGTH - HOW LONG EACH STEP STAYS OPEN"),
        fl ("attack", "Attack", 0.1f, 50.f, 2.f, "ms", 5.f, "ATTACK - SOFTENS THE STEP START"),
        fl ("release", "Release", 1.f, 400.f, 30.f, "ms", 40.f, "RELEASE - SHORT = TRANCE GATE, LONG = PUMP"),
        fl ("swing", "Swing", 0.f, 1.f, 0.f, "", -1, "SWING - PUSHES EVERY 2ND STEP LATE"),
        fl ("mix", "Mix", 0.f, 1.f, 1.f, "", -1, "MIX - BLEND WITH THE UNGATED SIGNAL"),
    };
    for (int i = 0; i < numSteps; ++i)
    {
        auto s = fl ("", "", 0.f, 1.f, patterns[0][i]);
        s.key = "st" + juce::String (i + 1);
        s.name = "Step " + juce::String (i + 1);
        v.push_back (s);
    }
    return v;
}

void GateModule::prepare (const juce::dsp::ProcessSpec& spec)
{
    sr = spec.sampleRate;
    mix.reset (sr, 0.02);
    reset();
}

void GateModule::process (juce::AudioBuffer<float>& buffer, const TimeInfo& t)
{
    const int n = buffer.getNumSamples(), chans = buffer.getNumChannels();
    const double stepPpq = std::array<double, 5> { 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0 } [(size_t) juce::jlimit (0, 4, (int) p ("rate"))];
    const double ppqPerSample = t.bpm / 60.0 / sr;
    double pos = t.playing ? t.ppq : freePpq;
    const int mode = (int) p ("mode");
    const float depth = p ("depth"), len = p ("length"), swing = p ("swing") * 0.5f;
    const float aCoef = std::exp (-1.f / (float) (p ("attack") * 0.001 * sr));
    const float rCoef = std::exp (-1.f / (float) (p ("release") * 0.001 * sr));
    float steps[numSteps];
    for (int i = 0; i < numSteps; ++i) steps[i] = p ("st" + juce::String (i + 1));
    mix.setTargetValue (p ("mix"));

    for (int i = 0; i < n; ++i, pos += ppqPerSample)
    {
        const double stepPos = pos / stepPpq;
        const auto idx = (int) std::floor (stepPos);
        const int step = ((idx % numSteps) + numSteps) % numSteps;
        double phase = stepPos - idx;
        if (step % 2 == 1) phase = (phase - swing) / (1.0 - swing);   // swung steps start late
        const float level = steps[step];

        float target;
        if (mode == 1) target = phase < 0 ? 0.f : level * (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * juce::jmin (1.0, phase / len)));
        else           target = (phase >= 0 && phase < len) ? level : 0.f;
        if (mode == 2) target = level;   // pan: level = position, always "open"

        env = target > env ? target + aCoef * (env - target) : target + rCoef * (env - target);
        const float m = mix.getNextValue();

        if (mode == 2 && chans > 1)
        {
            const float pan = 0.5f + (env - 0.5f) * depth;   // 0 = left, 1 = right
            const float gl = std::cos (pan * juce::MathConstants<float>::halfPi) * 1.4142f;
            const float gr = std::sin (pan * juce::MathConstants<float>::halfPi) * 1.4142f;
            auto* l = buffer.getWritePointer (0); auto* r = buffer.getWritePointer (1);
            l[i] *= 1.f + m * (gl - 1.f);
            r[i] *= 1.f + m * (gr - 1.f);
        }
        else
        {
            const float g = 1.f - depth * (1.f - env);
            for (int c = 0; c < chans; ++c) buffer.getWritePointer (c)[i] *= 1.f + m * (g - 1.f);
        }
        if (i == 0) currentStep.store (step);
    }
    if (! t.playing) freePpq = pos;
    updateMeter (buffer);
}

// =================================================================== PAN
std::vector<ParamSpec> PanModule::specs() const
{
    return {
        fl ("depth", "Depth", 0.f, 1.f, .8f, "", -1, "DEPTH - HOW FAR IT SWINGS LEFT AND RIGHT"),
        ch ("mode", "Mode", { "Auto", "Trigger" }, 0, "MODE - AUTO RUNS WITH THE BEAT, TRIGGER MOVES ON EVERY HIT"),
        ch ("rate", "Rate", { "1/1", "1/2", "1/4", "1/8", "1/16", "1/4T", "1/8T" }, 2, "RATE - ONE FULL LEFT-RIGHT CYCLE"),
        ch ("shape", "Shape", { "Sine", "Tri", "Square", "Ramp", "Random" }, 0, "SHAPE - HOW THE PAN TRAVELS"),
        fl ("center", "Center", -1.f, 1.f, 0.f, "", -1, "CENTER - WHERE THE SWING IS CENTRED"),
        fl ("phase", "Phase", 0.f, 1.f, 0.f, "", -1, "PHASE - START POINT, OFFSET IT ON A SECOND COPY FOR PING-PONG"),
        fl ("smooth", "Smooth", 0.f, 1.f, .2f, "", -1, "SMOOTH - GLIDE BETWEEN POSITIONS"),
        fl ("thresh", "Threshold", -60.f, 0.f, -24.f, "dB", -1, "THRESHOLD - LEVEL THAT COUNTS AS A HIT (TRIGGER MODE)"),
        fl ("mix", "Mix", 0.f, 1.f, 1.f, "", -1, "MIX - BLEND WITH THE UNPANNED SIGNAL"),
    };
}

void PanModule::prepare (const juce::dsp::ProcessSpec& spec)
{
    sr = spec.sampleRate;
    mix.reset (sr, 0.02);
    reset();
}

float PanModule::shape (int s, double ph, long long cycle)
{
    const double x = ph - std::floor (ph);
    switch (s)
    {
        case 0: return (float) std::sin (x * juce::MathConstants<double>::twoPi);
        case 1: return (float) (x < .25 ? x * 4 : (x < .75 ? 2 - x * 4 : x * 4 - 4));
        case 2: return x < .5 ? 1.f : -1.f;
        case 3: return (float) (x * 2 - 1);
        default:
            if (cycle != lastCycle) { lastCycle = cycle; held = rng.nextFloat() * 2.f - 1.f; }
            return held;
    }
}

void PanModule::process (juce::AudioBuffer<float>& buffer, const TimeInfo& t)
{
    const int n = buffer.getNumSamples(), chans = buffer.getNumChannels();
    static const double beats[] = { 4.0, 2.0, 1.0, 0.5, 0.25, 2.0 / 3.0, 1.0 / 3.0 };
    const double cyc = beats[juce::jlimit (0, 6, (int) p ("rate"))];
    const bool trigger = (int) p ("mode") == 1;
    const int shp = (int) p ("shape");
    const float depth = p ("depth"), centre = p ("center"), phase = p ("phase");
    const float smoothMs = 1.f + p ("smooth") * 250.f;
    const float glide = std::exp (-1.f / (smoothMs * 0.001f * (float) sr));
    const float thr = juce::Decibels::decibelsToGain (p ("thresh"));
    const float envRel = std::exp (-1.f / (0.05f * (float) sr));
    const double ppqPerSample = t.bpm / 60.0 / sr;
    double pos = t.playing ? t.ppq : freePpq;
    mix.setTargetValue (p ("mix"));

    for (int i = 0; i < n; ++i, pos += ppqPerSample)
    {
        double ph;
        if (trigger)
        {   // each hit moves half a cycle: left, right, left ... (or a new random spot)
            float lvl = 0.f;
            for (int c = 0; c < chans; ++c) lvl = juce::jmax (lvl, std::abs (buffer.getSample (c, i)));
            env = lvl > env ? lvl : lvl + envRel * (env - lvl);
            if (armed && env > thr) { armed = false; trigPhase += 0.5; }
            else if (! armed && env < thr * 0.5f) armed = true;
            ph = trigPhase + phase + 0.25;   // +0.25: sine starts at a side, not the centre
        }
        else ph = pos / cyc + phase;
        const float target = juce::jlimit (-1.f, 1.f, centre + depth * shape (shp, ph, (long long) std::floor (ph * (trigger ? 2.0 : 1.0))));
        pan = target + glide * (pan - target);
        const float m = mix.getNextValue();

        if (chans > 1)
        {
            const float l = buffer.getSample (0, i), r = buffer.getSample (1, i);
            const float mid = 0.5f * (l + r), side = 0.5f * (l - r);
            const float th = (pan + 1.f) * juce::MathConstants<float>::pi * 0.25f;
            const float gl = std::cos (th) * 1.41421356f, gr = std::sin (th) * 1.41421356f;
            const float keep = 1.f - std::abs (pan);
            const float pl = mid * gl + side * keep, pr = mid * gr - side * keep;
            buffer.setSample (0, i, l + m * (pl - l));
            buffer.setSample (1, i, r + m * (pr - r));
        }
    }
    if (! t.playing) freePpq = pos;
    position.store (pan);
    updateMeter (buffer);
}

// =================================================================== FILTER
static const float modeMakeup[] = { 1.f, 1.f, 2.2f, 3.2f, 1.2f, 1.4f };   // band/high pass lose level; keep modes comparable
static const juce::StringArray filterModes { "LP12", "LP24", "BP12", "BP24", "HP12", "HP24" };
static const double filterRateBeats[] = { 4.0, 2.0, 1.0, 0.5, 0.25, 2.0 / 3.0, 1.0 / 3.0 };
static const juce::StringArray filterRates { "1/1", "1/2", "1/4", "1/8", "1/16", "1/4T", "1/8T" };

float FilterMod::next (int source, int shape, double cycle, double ppq, float level, float sens, int n)
{
    // called once per sub-block of n samples; ppq = position at the start of the sub-block
    if (source == 2)
    {   // envelope follower, ~5 ms attack, ~180 ms release (per sub-block)
        const float x = juce::jmin (1.f, level * sens);
        const float a = std::exp (-(float) n / (0.005f * (float) sr)), r = std::exp (-(float) n / (0.18f * (float) sr));
        env = x > env ? x + a * (env - x) : x + r * (env - x);
        return env;
    }
    const double ph = ppq / cycle;
    const double x = ph - std::floor (ph);
    if (source == 3)
    {   // random steps: one new value per step (cycle = step length)
        const auto step = (long long) std::floor (ph);
        if (step != lastStep) { lastStep = step; held = rng.nextFloat() * 2.f - 1.f; }
        return held;
    }
    switch (shape)
    {
        case 0: return (float) std::sin (x * juce::MathConstants<double>::twoPi);
        case 1: return (float) (x < .5 ? x * 4 - 1 : 3 - x * 4);
        case 2: return (float) (x * 2 - 1);
        case 3: return (float) (1 - x * 2);
        default: return x < .5 ? 1.f : -1.f;
    }
}

static float modulatedCutoff (float base, float depthOct, float m, int source, double sr)
{
    float oct = depthOct * m;
    if (source == 4)
    {   // Notes: snap to a minor pentatonic scale, so self-oscillation plays melodies
        static const int scale[] = { 0, 3, 5, 7, 10 };
        const float semis = oct * 12.f;
        const int octave = (int) std::floor (semis / 12.f);
        const float within = semis - octave * 12.f;
        int best = 0; float bd = 99.f;
        for (int d : scale) if (std::abs (within - d) < bd) { bd = std::abs (within - d); best = d; }
        if (std::abs (within - 12.f) < bd) { best = 12; }
        oct = (octave * 12 + best) / 12.f;
    }
    return juce::jlimit (20.f, (float) sr * 0.45f, base * std::exp2 (oct));
}

static const juce::StringArray filterModels { "Ladder", "Diode", "OTA", "MS" };
static const juce::StringArray filterSources { "Off", "LFO", "Env", "Steps", "Notes" };

std::vector<ParamSpec> FilterModule::specs() const
{
    return {
        fl ("cutoff", "Cutoff", 20.f, 20000.f, 1200.f, "Hz", 900.f, "CUTOFF - WHERE THE FILTER SITS (AND ITS PITCH WHEN IT SINGS)"),
        ch ("model", "Model", filterModels, 0, "MODEL - LADDER, DIODE, OTA OR MS CIRCUIT"),
        ch ("mode", "Mode", filterModes, 1, "MODE - LOW, BAND OR HIGH PASS, 12 OR 24 DB"),
        ch ("source", "Source", filterSources, 1, "SOURCE - LFO, YOUR PLAYING, RANDOM STEPS, OR NOTES (STEPS IN A SCALE)"),
        ch ("rate", "Rate", filterRates, 2, "RATE - SPEED OF THE LFO OR LENGTH OF ONE STEP"),
        ch ("shape", "Shape", { "Sine", "Tri", "Up", "Down", "Square" }, 0, "SHAPE - LFO WAVEFORM"),
        fl ("reso", "Reso", 0.f, 1.2f, .35f, "", -1, "RESO - RESONANCE, ABOVE 1.0 THE FILTER SINGS ON ITS OWN"),
        fl ("drive", "Drive", 0.f, 1.f, .2f, "", -1, "DRIVE - SATURATION INSIDE THE FILTER LOOP"),
        fl ("depth", "Depth", -4.f, 4.f, 2.f, "oct", -1, "DEPTH - HOW MANY OCTAVES THE CUTOFF MOVES, NEGATIVE = INVERTED"),
        fl ("sens", "Sens", -12.f, 24.f, 6.f, "dB", -1, "SENS - HOW STRONGLY YOUR PLAYING OPENS THE FILTER (ENV)"),
        fl ("glide", "Glide", 0.f, 1.f, .05f, "", -1, "GLIDE - SLIDES BETWEEN STEPS AND NOTES"),
        fl ("mix", "Mix", 0.f, 1.f, 1.f, "", -1, "MIX - BLEND WITH THE UNFILTERED SIGNAL"),
        fl ("output", "Output", -12.f, 12.f, 0.f, "dB", -1, "OUTPUT - FINAL LEVEL"),
    };
}

void FilterModule::prepare (const juce::dsp::ProcessSpec& spec)
{
    sr = spec.sampleRate;
    filter.prepare (sr);
    dry.setSize ((int) juce::jmax (2u, spec.numChannels), (int) spec.maximumBlockSize);
    mix.reset (sr, 0.02); out.reset (sr, 0.02);
    reset();
}

static float blockLevel (const juce::AudioBuffer<float>& b, int start, int n)
{
    float l = 0.f;
    for (int c = 0; c < b.getNumChannels(); ++c) l = juce::jmax (l, b.getMagnitude (c, start, n));
    return l;
}

static float glideCoef (float glide, double sr) { return 1.f - std::exp (-1.f / ((0.0015f + glide * glide * 0.4f) * (float) sr)); }

void FilterModule::process (juce::AudioBuffer<float>& buffer, const TimeInfo& t)
{
    const int n = buffer.getNumSamples(), chans = juce::jmin (2, buffer.getNumChannels());
    const int mode = juce::jlimit (0, 5, (int) p ("mode")), source = (int) p ("source"), shape = (int) p ("shape");
    const double cycle = filterRateBeats[juce::jlimit (0, 6, (int) p ("rate"))];
    const float base = p ("cutoff"), depth = p ("depth"), sens = juce::Decibels::decibelsToGain (p ("sens"));
    const float gc = glideCoef (p ("glide"), sr);
    filter.set ((int) p ("model"), mode, p ("reso"), p ("drive"));
    mix.setTargetValue (p ("mix"));
    out.setTargetValue (juce::Decibels::decibelsToGain (p ("output")));
    for (int c = 0; c < chans; ++c) dry.copyFrom (c, 0, buffer, c, 0, n);
    if (logCut > 9.5f) logCut = std::log2 (base);

    double pos = t.playing ? t.ppq : mod.freePpq;
    const double ppqPerSample = t.bpm / 60.0 / sr;
    for (int start = 0; start < n; start += 32)
    {
        const int len = juce::jmin (32, n - start);
        const int src = source == 4 ? 3 : source;
        const float m = source == 0 ? 0.f : mod.next (src, shape, cycle, pos, blockLevel (dry, start, len), sens, len);
        const float target = std::log2 (source == 0 ? base : modulatedCutoff (base, depth, m, source, sr));
        for (int i = start; i < start + len; ++i)
        {
            logCut += (target - logCut) * gc;
            const float fc = std::exp2 (logCut);
            for (int c = 0; c < chans; ++c)
                buffer.setSample (c, i, filter.process (buffer.getSample (c, i), c, fc));
        }
        pos += ppqPerSample * len;
    }
    if (! t.playing) mod.freePpq = pos;
    for (int i = 0; i < n; ++i)
    {
        const float mx = mix.getNextValue(), g = out.getNextValue();
        for (int c = 0; c < chans; ++c)
            buffer.setSample (c, i, (dry.getSample (c, i) * (1.f - mx) + buffer.getSample (c, i) * modeMakeup[mode] * mx) * g);
    }
    cutA.store (std::exp2 (logCut)); modeA.store (mode); resoShown.store (juce::jmin (1.f, p ("reso")));
    updateMeter (buffer);
}

// ---------------- dual
std::vector<ParamSpec> DualFilterModule::specs() const
{
    return {
        fl ("cuta", "Cut A", 20.f, 20000.f, 700.f, "Hz", 900.f, "CUT A - CUTOFF OF FILTER A (WHITE)"),
        ch ("model", "Model", filterModels, 0, "MODEL - CIRCUIT OF BOTH FILTERS: LADDER, DIODE, OTA OR MS"),
        ch ("modea", "Mode A", filterModes, 1, "MODE A - TYPE OF FILTER A"),
        ch ("modeb", "Mode B", filterModes, 4, "MODE B - TYPE OF FILTER B"),
        ch ("routing", "Routing", { "Serial", "Parallel" }, 0, "ROUTING - A INTO B, OR A AND B SIDE BY SIDE"),
        ch ("source", "Source", filterSources, 1, "SOURCE - WHAT MOVES BOTH CUTOFFS (NOTES = STEPS IN A SCALE)"),
        ch ("rate", "Rate", filterRates, 3, "RATE - SPEED OF THE LFO OR LENGTH OF ONE STEP"),
        ch ("shape", "Shape", { "Sine", "Tri", "Up", "Down", "Square" }, 0, "SHAPE - LFO WAVEFORM"),
        fl ("cutb", "Cut B", 20.f, 20000.f, 2500.f, "Hz", 900.f, "CUT B - CUTOFF OF FILTER B (RED)"),
        fl ("resoa", "Reso A", 0.f, 1.2f, .4f, "", -1, "RESO A - RESONANCE OF FILTER A, ABOVE 1.0 IT SINGS"),
        fl ("resob", "Reso B", 0.f, 1.2f, .3f, "", -1, "RESO B - RESONANCE OF FILTER B, ABOVE 1.0 IT SINGS"),
        fl ("drive", "Drive", 0.f, 1.f, .2f, "", -1, "DRIVE - SATURATION INSIDE BOTH FILTERS"),
        fl ("depth", "Depth", -4.f, 4.f, 2.f, "oct", -1, "DEPTH - OCTAVES OF MOVEMENT FOR FILTER A"),
        fl ("spread", "B Follow", -1.f, 1.f, 1.f, "", -1, "B FOLLOW - HOW FILTER B FOLLOWS: 1 = SAME, -1 = OPPOSITE"),
        fl ("mix", "Mix", 0.f, 1.f, 1.f, "", -1, "MIX - BLEND WITH THE UNFILTERED SIGNAL"),
        fl ("output", "Output", -12.f, 12.f, 0.f, "dB", -1, "OUTPUT - FINAL LEVEL"),
    };
}

void DualFilterModule::prepare (const juce::dsp::ProcessSpec& spec)
{
    sr = spec.sampleRate;
    a.prepare (sr); b.prepare (sr);
    dry.setSize ((int) juce::jmax (2u, spec.numChannels), (int) spec.maximumBlockSize);
    mix.reset (sr, 0.02); out.reset (sr, 0.02);
    reset();
}

void DualFilterModule::process (juce::AudioBuffer<float>& buffer, const TimeInfo& t)
{
    const int n = buffer.getNumSamples(), chans = juce::jmin (2, buffer.getNumChannels());
    const int ma = juce::jlimit (0, 5, (int) p ("modea")), mb = juce::jlimit (0, 5, (int) p ("modeb"));
    const int model = (int) p ("model");
    const bool parallel = (int) p ("routing") == 1;
    const int source = (int) p ("source"), shape = (int) p ("shape");
    const double cycle = filterRateBeats[juce::jlimit (0, 6, (int) p ("rate"))];
    const float baseA = p ("cuta"), baseB = p ("cutb"), depth = p ("depth"), follow = p ("spread");
    a.set (model, ma, p ("resoa"), p ("drive"));
    b.set (model, mb, p ("resob"), p ("drive"));
    const float gc = glideCoef (source >= 3 ? 0.12f : 0.f, sr);
    mix.setTargetValue (p ("mix"));
    out.setTargetValue (juce::Decibels::decibelsToGain (p ("output")));
    const float makeup = parallel ? 0.5f * (modeMakeup[ma] + modeMakeup[mb]) : juce::jmax (modeMakeup[ma], modeMakeup[mb]);
    for (int c = 0; c < chans; ++c) dry.copyFrom (c, 0, buffer, c, 0, n);
    if (logA > 9.5f) { logA = std::log2 (baseA); logB = std::log2 (baseB); }

    double pos = t.playing ? t.ppq : mod.freePpq;
    const double ppqPerSample = t.bpm / 60.0 / sr;
    for (int start = 0; start < n; start += 32)
    {
        const int len = juce::jmin (32, n - start);
        const int src = source == 4 ? 3 : source;
        const float m = source == 0 ? 0.f : mod.next (src, shape, cycle, pos, blockLevel (dry, start, len), 4.f, len);
        const float ta = std::log2 (source == 0 ? baseA : modulatedCutoff (baseA, depth, m, source, sr));
        const float tb = std::log2 (source == 0 ? baseB : modulatedCutoff (baseB, depth * follow, m, source, sr));
        for (int i = start; i < start + len; ++i)
        {
            logA += (ta - logA) * gc; logB += (tb - logB) * gc;
            const float fa = std::exp2 (logA), fb = std::exp2 (logB);
            for (int c = 0; c < chans; ++c)
            {
                const float x = buffer.getSample (c, i);
                const float y = parallel ? 0.7f * (a.process (x, c, fa) + b.process (x, c, fb))
                                         : b.process (a.process (x, c, fa), c, fb);
                buffer.setSample (c, i, y);
            }
        }
        pos += ppqPerSample * len;
    }
    if (! t.playing) mod.freePpq = pos;
    for (int i = 0; i < n; ++i)
    {
        const float mx = mix.getNextValue(), g = out.getNextValue();
        for (int c = 0; c < chans; ++c)
            buffer.setSample (c, i, (dry.getSample (c, i) * (1.f - mx) + buffer.getSample (c, i) * makeup * mx) * g);
    }
    cutA.store (std::exp2 (logA)); cutB.store (std::exp2 (logB)); modeA.store (ma); modeB.store (mb);
    resoShown.store (juce::jmin (1.f, juce::jmax (p ("resoa"), p ("resob"))));
    updateMeter (buffer);
}

// mode: 0 LP12 1 LP24 2 BP12 3 BP24 4 HP12 5 HP24   source: 0 Off 1 LFO 2 Env 3 Steps
// rate: 0 1/1 1 1/2 2 1/4 3 1/8 4 1/16 5 1/4T 6 1/8T   shape: 0 Sine 1 Tri 2 Up 3 Down 4 Square
std::vector<Preset> FilterModule::presets() const
{
    return {
        { "DARK STATIC",   { { "cutoff", 600.f }, { "mode", 1.f }, { "source", 0.f }, { "reso", .2f } } },
        { "TELEPHONE",     { { "cutoff", 1500.f }, { "mode", 3.f }, { "source", 0.f }, { "reso", .45f }, { "drive", .5f }, { "output", 4.f } } },
        { "THIN HIGHPASS", { { "cutoff", 700.f }, { "mode", 4.f }, { "source", 0.f }, { "reso", .25f }, { "output", 12.0f } } },
        { "SLOW SWEEP",    { { "cutoff", 900.f }, { "mode", 1.f }, { "source", 1.f }, { "rate", 0.f }, { "shape", 0.f }, { "depth", 2.5f }, { "reso", .5f }, { "output", 2.5f } } },
        { "WOBBLE 8THS",   { { "cutoff", 500.f }, { "mode", 1.f }, { "source", 1.f }, { "rate", 3.f }, { "shape", 0.f }, { "depth", 3.f }, { "reso", .6f }, { "drive", .4f }, { "output", 0.6f } } },
        { "TRIPLET PUMP",  { { "cutoff", 800.f }, { "mode", 1.f }, { "source", 1.f }, { "rate", 6.f }, { "shape", 3.f }, { "depth", 2.5f }, { "reso", .4f }, { "output", 2.5f } } },
        { "CHOP SQUARE",   { { "cutoff", 400.f }, { "mode", 1.f }, { "source", 1.f }, { "rate", 3.f }, { "shape", 4.f }, { "depth", 3.f }, { "reso", .3f }, { "output", 2.4f } } },
        { "AUTO WAH",      { { "cutoff", 400.f }, { "mode", 3.f }, { "source", 2.f }, { "depth", 3.f }, { "sens", 12.f }, { "reso", .6f }, { "output", 6.2f } } },
        { "ACID SQUELCH",  { { "cutoff", 300.f }, { "mode", 1.f }, { "source", 2.f }, { "depth", 3.5f }, { "sens", 10.f }, { "reso", .88f }, { "drive", .6f }, { "output", -0.8f } } },
        { "DUCK UNDER",    { { "cutoff", 12000.f }, { "mode", 1.f }, { "source", 2.f }, { "depth", -4.f }, { "sens", 6.f }, { "reso", .2f } } },
        { "RANDOM BUBBLES",{ { "cutoff", 1200.f }, { "mode", 3.f }, { "source", 3.f }, { "rate", 4.f }, { "depth", 2.f }, { "reso", .7f }, { "output", -11.5f } } },
        { "STEP SEQUENCE", { { "cutoff", 900.f }, { "mode", 1.f }, { "source", 3.f }, { "rate", 3.f }, { "depth", 2.5f }, { "reso", .65f }, { "drive", .3f }, { "output", 1.7f } } },
        { "SCREAMER",      { { "cutoff", 1000.f }, { "mode", 2.f }, { "source", 1.f }, { "rate", 1.f }, { "shape", 1.f }, { "depth", 2.f }, { "reso", .95f }, { "drive", .8f }, { "output", -12.0f } } },
        { "HP RISER",      { { "cutoff", 200.f }, { "mode", 5.f }, { "source", 1.f }, { "rate", 0.f }, { "shape", 2.f }, { "depth", 3.f }, { "reso", .5f } } },
        // self-oscillating: the filter itself becomes the instrument (model: 0 Ladder 1 Diode 2 OTA 3 MS, source 4 = Notes)
        { "SINGING STEPS", { { "cutoff", 440.f }, { "model", 0.f }, { "mode", 1.f }, { "source", 4.f }, { "rate", 4.f }, { "depth", 1.5f }, { "reso", 1.06f }, { "glide", .15f }, { "drive", .3f }, { "output", -2.1f } } },
        { "ACID WHISTLE",  { { "cutoff", 330.f }, { "model", 1.f }, { "mode", 1.f }, { "source", 4.f }, { "rate", 4.f }, { "depth", 1.f }, { "reso", 1.08f }, { "glide", .35f }, { "drive", .6f }, { "output", 3.0f } } },
        { "BLEEP MACHINE", { { "cutoff", 900.f }, { "model", 2.f }, { "mode", 2.f }, { "source", 3.f }, { "rate", 4.f }, { "depth", 2.5f }, { "reso", 1.15f }, { "glide", 0.f }, { "mix", .8f }, { "output", -12.0f } } },
        { "SCREAM ARP",    { { "cutoff", 500.f }, { "model", 3.f }, { "mode", 0.f }, { "source", 4.f }, { "rate", 6.f }, { "depth", 2.f }, { "reso", 1.12f }, { "drive", .7f }, { "glide", .05f }, { "output", -7.2f } } },
        { "BUBBLE SYNTH",  { { "cutoff", 700.f }, { "model", 1.f }, { "mode", 2.f }, { "source", 4.f }, { "rate", 4.f }, { "depth", 2.f }, { "reso", 1.04f }, { "mix", .55f }, { "glide", .1f }, { "output", -12.0f } } },
        { "PING DROPS",    { { "cutoff", 1800.f }, { "model", 0.f }, { "mode", 3.f }, { "source", 2.f }, { "depth", -2.5f }, { "sens", 12.f }, { "reso", 0.99f }, { "mix", .6f }, { "output", -12.0f } } },
        { "SLOW SIREN",    { { "cutoff", 600.f }, { "model", 2.f }, { "mode", 0.f }, { "source", 1.f }, { "rate", 0.f }, { "shape", 1.f }, { "depth", 1.5f }, { "reso", 1.12f }, { "output", -9.0f } } },
        { "SUB DRONE",     { { "cutoff", 110.f }, { "model", 0.f }, { "mode", 1.f }, { "source", 0.f }, { "reso", 1.1f }, { "mix", .6f } } },
    };
}

std::vector<Preset> DualFilterModule::presets() const
{
    return {
        { "BAND WINDOW",   { { "cuta", 3000.f }, { "modea", 1.f }, { "cutb", 300.f }, { "modeb", 4.f }, { "routing", 0.f }, { "source", 0.f }, { "output", 4.7f } } },
        { "TWIN PEAKS",    { { "cuta", 600.f }, { "modea", 3.f }, { "cutb", 2400.f }, { "modeb", 3.f }, { "routing", 1.f }, { "source", 0.f }, { "resoa", .7f }, { "resob", .7f }, { "output", -10.8f } } },
        { "OPPOSITES",     { { "cuta", 800.f }, { "modea", 1.f }, { "cutb", 800.f }, { "modeb", 5.f }, { "routing", 1.f }, { "source", 1.f }, { "rate", 1.f }, { "depth", 2.5f }, { "spread", -1.f }, { "output", 3.0f } } },
        { "VOWELS",        { { "cuta", 700.f }, { "modea", 3.f }, { "cutb", 1200.f }, { "modeb", 3.f }, { "routing", 1.f }, { "source", 1.f }, { "rate", 2.f }, { "shape", 1.f }, { "depth", 1.f }, { "spread", .6f }, { "resoa", .8f }, { "resob", .8f }, { "output", -12.0f } } },
        { "SWEEP PAIR",    { { "cuta", 500.f }, { "modea", 1.f }, { "cutb", 200.f }, { "modeb", 4.f }, { "routing", 0.f }, { "source", 1.f }, { "rate", 0.f }, { "depth", 2.f }, { "spread", 1.f }, { "resoa", .55f }, { "output", 1.6f } } },
        { "PHASER-ISH",    { { "cuta", 900.f }, { "modea", 2.f }, { "cutb", 1800.f }, { "modeb", 2.f }, { "routing", 1.f }, { "source", 1.f }, { "rate", 1.f }, { "depth", 1.5f }, { "spread", .8f }, { "resoa", .6f }, { "resob", .6f }, { "mix", .5f }, { "output", -1.8f } } },
        { "TALKING BASS",  { { "cuta", 400.f }, { "modea", 3.f }, { "cutb", 900.f }, { "modeb", 3.f }, { "routing", 1.f }, { "source", 2.f }, { "depth", 2.5f }, { "spread", .5f }, { "resoa", .75f }, { "resob", .75f }, { "output", -8.1f } } },
        { "SQUELCH STACK", { { "cuta", 300.f }, { "modea", 1.f }, { "cutb", 150.f }, { "modeb", 4.f }, { "routing", 0.f }, { "source", 2.f }, { "depth", 3.5f }, { "spread", .3f }, { "resoa", .85f }, { "drive", .6f }, { "output", -2.5f } } },
        { "CROSS STEPS",   { { "cuta", 900.f }, { "modea", 1.f }, { "cutb", 900.f }, { "modeb", 5.f }, { "routing", 1.f }, { "source", 3.f }, { "rate", 3.f }, { "depth", 2.5f }, { "spread", -1.f }, { "resoa", .6f }, { "resob", .5f }, { "output", 2.8f } } },
        { "GATED WOBBLE",  { { "cuta", 600.f }, { "modea", 1.f }, { "cutb", 300.f }, { "modeb", 4.f }, { "routing", 0.f }, { "source", 1.f }, { "rate", 3.f }, { "shape", 4.f }, { "depth", 2.5f }, { "spread", 0.f }, { "resoa", .5f }, { "output", 12.0f } } },
        { "TRIPLET DANCE", { { "cuta", 1000.f }, { "modea", 3.f }, { "cutb", 2000.f }, { "modeb", 3.f }, { "routing", 1.f }, { "source", 1.f }, { "rate", 6.f }, { "shape", 2.f }, { "depth", 2.f }, { "spread", -.5f }, { "resoa", .7f }, { "resob", .7f }, { "output", -9.5f } } },
        { "ROBOT CHOIR",   { { "model", 2.f }, { "cuta", 330.f }, { "modea", 3.f }, { "cutb", 495.f }, { "modeb", 3.f }, { "routing", 1.f }, { "source", 4.f }, { "rate", 3.f }, { "depth", 1.5f }, { "spread", .5f }, { "resoa", 1.12f }, { "resob", 1.12f }, { "output", -12.0f } } },
        { "CROSS WHISTLE", { { "model", 0.f }, { "cuta", 440.f }, { "modea", 1.f }, { "cutb", 880.f }, { "modeb", 5.f }, { "routing", 1.f }, { "source", 4.f }, { "rate", 4.f }, { "depth", 1.5f }, { "spread", -1.f }, { "resoa", 1.06f }, { "resob", 1.05f }, { "output", -3.8f } } },
        { "TWIN ACID",     { { "model", 1.f }, { "cuta", 300.f }, { "modea", 1.f }, { "cutb", 600.f }, { "modeb", 3.f }, { "routing", 0.f }, { "source", 4.f }, { "rate", 4.f }, { "depth", 1.f }, { "spread", 1.f }, { "resoa", 1.05f }, { "resob", .8f }, { "drive", .5f } } },
        { "DUAL BLEEPS",   { { "model", 3.f }, { "cuta", 800.f }, { "modea", 2.f }, { "cutb", 1200.f }, { "modeb", 2.f }, { "routing", 1.f }, { "source", 3.f }, { "rate", 4.f }, { "depth", 2.5f }, { "spread", -.7f }, { "resoa", 1.15f }, { "resob", 1.15f }, { "output", -12.0f } } },
        { "DIRTY TUNNEL",  { { "cuta", 1500.f }, { "modea", 1.f }, { "cutb", 500.f }, { "modeb", 5.f }, { "routing", 0.f }, { "source", 1.f }, { "rate", 0.f }, { "shape", 1.f }, { "depth", 1.5f }, { "spread", -1.f }, { "resoa", .7f }, { "resob", .6f }, { "drive", .9f }, { "mix", .9f }, { "output", -3.3f } } },
    };
}

// =================================================================== ECHO
static const double echoBeats[] = { 0.25, 1.0 / 3.0, 0.5, 0.75, 1.0, 1.5, 2.0 };

std::vector<ParamSpec> EchoModule::specs() const
{
    return {
        ch ("time", "Time", { "1/16", "1/8T", "1/8", "1/8D", "1/4", "1/4D", "1/2" }, 3, "TIME - SYNCED TO THE DAW TEMPO"),
        fl ("feedback", "Feedback", 0.f, 1.1f, 0.45f, "", -1, "FEEDBACK - ABOVE 1.0 IT RUNS AWAY, THE LOOP SATURATES IT"),
        fl ("tone", "Tone", 500.f, 16000.f, 4500.f, "Hz", 3000.f, "TONE - FILTER INSIDE THE FEEDBACK LOOP"),
        ch ("engine", "Engine", { "Tape", "Digital" }, 0, "ENGINE - TAPE DRIFTS AND SATURATES, DIGITAL STAYS CLEAN"),
        ch ("style", "Style", { "Mono", "Ping" }, 1, "STYLE - MONO ECHO OR BOUNCING LEFT/RIGHT"),
        fl ("wobble", "Wobble", 0.f, 1.f, 0.25f, "", -1, "WOBBLE - PITCH DRIFT OF THE DELAY LINE"),
        fl ("duck", "Duck", 0.f, 1.f, 0.f, "", -1, "DUCK - ECHOES DIP WHILE YOU PLAY"),
        bo ("freeze", "Freeze", false, "FREEZE - LOOPS WHAT IS IN THE LINE"),
        fl ("mix", "Mix", 0.f, 1.f, 0.35f, "", -1, "MIX - DRY AGAINST ECHOES"),
    };
}

void EchoModule::prepare (const juce::dsp::ProcessSpec& spec)
{
    sr = spec.sampleRate;
    juce::dsp::ProcessSpec s2 = spec; s2.numChannels = 2;
    line.prepare (s2);
    line.setMaximumDelayInSamples ((int) (sr * 4.5));
    loopTone.prepare (s2);   loopTone.setType (juce::dsp::FirstOrderTPTFilterType::lowpass);
    loopLowCut.prepare (s2); loopLowCut.setType (juce::dsp::FirstOrderTPTFilterType::highpass);
    loopLowCut.setCutoffFrequency (90.f);
    delaySamples.reset (sr, 0.25);   // tape-like glide when the time changes
    mix.reset (sr, 0.02);
    fb.reset (sr, 0.05);
    reset();
}

void EchoModule::reset()
{
    line.reset(); loopTone.reset(); loopLowCut.reset();
    fbState[0] = fbState[1] = 0.f; duckEnv = 0.f;
}

void EchoModule::process (juce::AudioBuffer<float>& buffer, const TimeInfo& t)
{
    const int n = buffer.getNumSamples(), chans = buffer.getNumChannels();
    const double beats = echoBeats[juce::jlimit (0, 6, (int) p ("time"))];
    delaySamples.setTargetValue ((float) juce::jmin (sr * 4.0, beats * 60.0 / juce::jmax (20.0, t.bpm) * sr));
    const bool tape = (int) p ("engine") == 0, ping = (int) p ("style") == 1 && chans > 1;
    const bool freeze = p ("freeze") > 0.5f;
    fb.setTargetValue (freeze ? 1.f : p ("feedback"));
    mix.setTargetValue (p ("mix"));
    loopTone.setCutoffFrequency (p ("tone"));
    const float wob = p ("wobble"), duck = p ("duck");
    const float duckA = std::exp (-1.f / (0.005f * (float) sr)), duckR = std::exp (-1.f / (0.25f * (float) sr));
    const double wowInc = juce::MathConstants<double>::twoPi * (tape ? 0.6 : 0.25) / sr;
    const double flutInc = juce::MathConstants<double>::twoPi * 6.5 / sr;

    for (int i = 0; i < n; ++i)
    {
        // modulation of the read position: wow + flutter + slow random drift
        wowPhase += wowInc; flutterPhase += flutInc;
        if (wowPhase > juce::MathConstants<double>::twoPi) { wowPhase -= juce::MathConstants<double>::twoPi; driftTarget = rng.nextFloat() * 2.f - 1.f; }
        drift += (driftTarget - drift) * 0.00002f;
        const float mod = tape ? (float) (std::sin (wowPhase) * 0.004 + std::sin (flutterPhase) * 0.0004 + drift * 0.002)
                               : (float) (std::sin (wowPhase) * 0.0015);
        const float d = juce::jmax (4.f, delaySamples.getNextValue() + mod * wob * (float) sr);
        const float f = fb.getNextValue(), m = mix.getNextValue();

        float in[2], wet[2];
        for (int c = 0; c < 2; ++c) in[c] = buffer.getSample (juce::jmin (c, chans - 1), i);
        const float level = juce::jmax (std::abs (in[0]), std::abs (in[1]));
        duckEnv = level > duckEnv ? level + duckA * (duckEnv - level) : level + duckR * (duckEnv - level);
        const float duckGain = 1.f - duck * juce::jmin (1.f, duckEnv * 4.f);

        for (int c = 0; c < 2; ++c)
        {
            float y = line.popSample (c, d, true);
            if (! freeze) { y = loopTone.processSample (c, y); y = loopLowCut.processSample (c, y); }
            wet[c] = y;
        }
        float feed[2];
        if (ping) { feed[0] = (freeze ? 0.f : 0.5f * (in[0] + in[1])) + f * wet[1]; feed[1] = f * wet[0]; }
        else      { for (int c = 0; c < 2; ++c) feed[c] = (freeze ? 0.f : in[c]) + f * wet[c]; }
        for (int c = 0; c < 2; ++c)
        {
            float x = feed[c];
            if (tape) x = std::tanh (x * 1.2f) / 1.2f * 1.05f;
            else if (f > 0.98f) x = std::tanh (x);
            line.pushSample (c, x);
        }
        for (int c = 0; c < chans; ++c)
            buffer.setSample (c, i, in[c] * (1.f - m) + wet[juce::jmin (c, 1)] * m * duckGain);
    }
    updateMeter (buffer);
}

// =================================================================== PRESETS (Soundtoys-style: from subtle to wild)
// Drive character: 0 Tube 1 Tape 2 Fold 3 Density 4 Spiral 5 Purest 6 Mojo 7 DeRez
// Names are short so they read on the 7-segment display.
std::vector<Preset> DriveModule::presets() const
{
    return {
        { "EArtH", { { "drive", 3.f }, { "character", 0.f }, { "algoa", .45f }, { "algob", .2f }, { "lowcut", 30.f }, { "tone", .7f }, { "highcut", 12000.f }, { "output", -2.f } } },
        { "dUSt",  { { "drive", 6.2f }, { "character", 3.f }, { "algoa", .5f }, { "algob", .15f }, { "lowcut", 120.f }, { "tone", .55f }, { "highcut", 7000.f }, { "mix", 80.f }, { "output", -4.f }, { "raw", 1.f } } },
        { "rUSt",  { { "drive", 6.f }, { "character", 0.f }, { "algoa", .8f }, { "algob", .6f }, { "lowcut", 80.f }, { "tone", .8f }, { "highcut", 9000.f }, { "output", -8.f } } },
        { "HEAt",  { { "drive", 7.5f }, { "character", 6.f }, { "lowcut", 40.f }, { "highcut", 16000.f }, { "output", -10.f } } },
        { "SCrAP", { { "drive", 5.f }, { "character", 7.f }, { "algoa", .6f }, { "algob", .5f }, { "lowcut", 200.f }, { "tone", .9f }, { "highcut", 6000.f }, { "mix", 60.f }, { "output", -6.f }, { "supernova", 1.f }, { "raw", 1.f } } },
        { "SoFt",  { { "drive", 2.f }, { "character", 4.f }, { "tone", .85f }, { "highcut", 18000.f }, { "mix", 50.f } } },
        { "GLUE",  { { "drive", 2.5f }, { "character", 5.f }, { "algoa", .7f }, { "link", 1.f } } },
        { "tAPE",  { { "drive", 4.5f }, { "character", 1.f }, { "algoa", .3f }, { "tone", .75f }, { "highcut", 14000.f }, { "link", 1.f } } },
        { "bASS",  { { "drive", 5.f }, { "character", 0.f }, { "algoa", .3f }, { "algob", .5f }, { "highcut", 6000.f }, { "mix", 65.f }, { "output", -3.f } } },
        { "SMASH", { { "drive", 9.f }, { "character", 6.f }, { "mix", 35.f }, { "output", -2.f } } },
        { "FUZZ",  { { "drive", 8.f }, { "character", 2.f }, { "algoa", .35f }, { "supernova", 1.f }, { "lowcut", 90.f }, { "highcut", 8000.f }, { "output", -12.f } } },
        { "rAdIo", { { "drive", 4.f }, { "character", 7.f }, { "algoa", .45f }, { "algob", .35f }, { "lowcut", 320.f }, { "highcut", 4000.f }, { "output", 2.f } } },
        { "dEnSE", { { "drive", 4.f }, { "character", 3.f }, { "algoa", .75f }, { "algob", .1f }, { "link", 1.f } } },
        { "dELtA", { { "drive", 6.f }, { "character", 3.f }, { "algoa", .6f }, { "anti", 1.f }, { "output", 6.f } } },
    };
}

// Echo time: 0 1/16 1 1/8T 2 1/8 3 1/8D 4 1/4 5 1/4D 6 1/2   engine: 0 Tape 1 Digital   style: 0 Mono 1 Ping
std::vector<Preset> EchoModule::presets() const
{
    return {
        { "SLAPBACK",       { { "time", 0.f }, { "feedback", .1f }, { "tone", 5000.f }, { "engine", 0.f }, { "style", 0.f }, { "wobble", .15f }, { "mix", .3f } } },
        { "SHORT ROOM",     { { "time", 0.f }, { "feedback", .55f }, { "tone", 3500.f }, { "engine", 0.f }, { "style", 1.f }, { "wobble", .1f }, { "mix", .22f } } },
        { "PING 8THS",      { { "time", 2.f }, { "feedback", .45f }, { "tone", 8000.f }, { "engine", 1.f }, { "style", 1.f }, { "wobble", 0.f }, { "mix", .3f } } },
        { "DOTTED LEAD",    { { "time", 3.f }, { "feedback", .5f }, { "tone", 5000.f }, { "engine", 0.f }, { "style", 1.f }, { "wobble", .2f }, { "mix", .32f } } },
        { "TRIPLET BOUNCE", { { "time", 1.f }, { "feedback", .5f }, { "tone", 7000.f }, { "engine", 1.f }, { "style", 1.f }, { "mix", .3f } } },
        { "CLEAN QUARTER",  { { "time", 4.f }, { "feedback", .35f }, { "tone", 12000.f }, { "engine", 1.f }, { "style", 0.f }, { "mix", .3f } } },
        { "DUCKED VOCAL",   { { "time", 4.f }, { "feedback", .45f }, { "tone", 4500.f }, { "engine", 0.f }, { "style", 1.f }, { "duck", .85f }, { "mix", .45f } } },
        { "DUB SPACE",      { { "time", 5.f }, { "feedback", .75f }, { "tone", 1800.f }, { "engine", 0.f }, { "style", 1.f }, { "wobble", .4f }, { "mix", .4f } } },
        { "WARBLE TAPE",    { { "time", 4.f }, { "feedback", .55f }, { "tone", 2500.f }, { "engine", 0.f }, { "style", 0.f }, { "wobble", .95f }, { "mix", .38f } } },
        { "DARK HALLWAY",   { { "time", 6.f }, { "feedback", .7f }, { "tone", 900.f }, { "engine", 0.f }, { "style", 1.f }, { "wobble", .3f }, { "mix", .35f } } },
        { "RUNAWAY",        { { "time", 3.f }, { "feedback", 1.06f }, { "tone", 3000.f }, { "engine", 0.f }, { "style", 1.f }, { "wobble", .35f }, { "mix", .4f } } },
        { "BROKEN MACHINE", { { "time", 2.f }, { "feedback", .8f }, { "tone", 1400.f }, { "engine", 0.f }, { "style", 0.f }, { "wobble", 1.f }, { "duck", .4f }, { "mix", .5f } } },
    };
}

// Pan mode: 0 Auto 1 Trigger   rate: 0 1/1 1 1/2 2 1/4 3 1/8 4 1/16 5 1/4T 6 1/8T   shape: 0 Sine 1 Tri 2 Square 3 Ramp 4 Random
std::vector<Preset> PanModule::presets() const
{
    return {
        { "SUBTLE WIDTH", { { "depth", .25f }, { "rate", 0.f }, { "shape", 0.f }, { "smooth", .3f } } },
        { "SLOW SWAY",    { { "depth", .7f }, { "rate", 0.f }, { "shape", 0.f }, { "smooth", .2f } } },
        { "QUARTER SWING",{ { "depth", .8f }, { "rate", 2.f }, { "shape", 1.f }, { "smooth", .15f } } },
        { "8TH BOUNCE",   { { "depth", .85f }, { "rate", 3.f }, { "shape", 2.f }, { "smooth", .12f } } },
        { "TRIPLET SPIN", { { "depth", .8f }, { "rate", 6.f }, { "shape", 1.f }, { "smooth", .1f } } },
        { "ROTARY",       { { "depth", .5f }, { "rate", 4.f }, { "shape", 0.f }, { "smooth", .05f } } },
        { "RAMP SWEEP",   { { "depth", 1.f }, { "rate", 1.f }, { "shape", 3.f }, { "smooth", .35f } } },
        { "RANDOM DOTS",  { { "depth", .9f }, { "rate", 4.f }, { "shape", 4.f }, { "smooth", .04f } } },
        { "DRUNK",        { { "depth", .9f }, { "rate", 2.f }, { "shape", 4.f }, { "smooth", .85f } } },
        { "HIT PONG",     { { "depth", 1.f }, { "mode", 1.f }, { "shape", 2.f }, { "smooth", .08f }, { "thresh", -26.f } } },
        { "HIT DRIFT",    { { "depth", .8f }, { "mode", 1.f }, { "shape", 4.f }, { "smooth", .5f }, { "thresh", -26.f } } },
        { "LEFT LEAN",    { { "depth", .4f }, { "center", -.4f }, { "rate", 2.f }, { "shape", 1.f }, { "smooth", .2f } } },
    };
}
} // namespace detec
