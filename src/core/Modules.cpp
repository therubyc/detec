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
std::vector<ParamSpec> DriveModule::specs() const
{
    return {
        fl ("drive", "Drive", 0.f, 24.f, 6.f, "dB", -1, "DRIVE - HOW HARD THE STAGE IS PUSHED"),
        ch ("character", "Character", { "Smooth", "Tube", "Tape", "Fold", "Hard" }, 0, "CHARACTER - THE SHAPE OF THE CLIPPING"),
        fl ("bias", "Bias", 0.f, 1.f, 0.3f, "", -1, "BIAS - ASYMMETRY, ADDS EVEN HARMONICS"),
        bo ("supernova", "Supernova", false, "SUPERNOVA - +20 DB MORE DRIVE"),
        bo ("link", "Link", false, "LINK - OUTPUT FOLLOWS DRIVE, LOUDNESS STAYS ROUGHLY EVEN"),
        fl ("input", "Input", -24.f, 24.f, 0.f, "dB", -1, "INPUT - TRIM BEFORE EVERYTHING"),
        fl ("lowcut", "Low Cut", 20.f, 1000.f, 20.f, "Hz", 140.f, "LOW CUT - KEEPS LOWS OUT OF THE DRIVE"),
        fl ("tone", "Tone", 0.f, 1.f, 1.f, "", -1, "TONE - DARKENS WHAT HITS THE DRIVE"),
        fl ("highcut", "High Cut", 1000.f, 20000.f, 20000.f, "Hz", 4500.f, "HIGH CUT - TAMES FIZZ AFTER THE DRIVE"),
        fl ("mix", "Mix", 0.f, 100.f, 100.f, "%", -1, "MIX - PARALLEL BLEND WITH THE CLEAN SIGNAL"),
        fl ("output", "Output", -24.f, 12.f, 0.f, "dB", -1, "OUTPUT - FINAL LEVEL"),
    };
}

void DriveModule::prepare (const juce::dsp::ProcessSpec& spec)
{
    sr = spec.sampleRate;
    lowCut.prepare (spec);  lowCut.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    highCut.prepare (spec); highCut.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    tone.prepare (spec);    tone.setType (juce::dsp::FirstOrderTPTFilterType::lowpass);
    oversampling.initProcessing ((size_t) spec.maximumBlockSize);
    mixer.prepare (spec);
    mixer.setWetLatency ((float) oversampling.getLatencyInSamples());
    for (auto* s : { &inGain, &drive, &outGain, &bias })
        s->reset (sr, 0.02);
    reset();
}

void DriveModule::reset()
{
    lowCut.reset(); highCut.reset(); tone.reset(); oversampling.reset(); mixer.reset();
}

void DriveModule::process (juce::AudioBuffer<float>& buffer, const TimeInfo&)
{
    const auto n = buffer.getNumSamples();
    const auto chans = buffer.getNumChannels();
    const float driveDb = p ("drive") + (p ("supernova") > 0.5f ? 20.f : 0.f);

    inGain.setTargetValue (juce::Decibels::decibelsToGain (p ("input")));
    drive.setTargetValue (juce::Decibels::decibelsToGain (driveDb));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (p ("output") - (p ("link") > 0.5f ? driveDb * 0.5f : 0.f)));
    bias.setTargetValue (p ("bias") * 0.6f);
    lowCut.setCutoffFrequency (p ("lowcut"));
    highCut.setCutoffFrequency (juce::jmin (p ("highcut"), (float) sr * 0.45f));
    tone.setCutoffFrequency (800.f * std::pow (25.f, p ("tone")));
    mixer.setWetMixProportion (p ("mix") / 100.f);
    const auto character = (Character) (int) p ("character");

    for (int i = 0; i < n; ++i)
    {
        const auto g = inGain.getNextValue();
        for (int c = 0; c < chans; ++c) buffer.getWritePointer (c)[i] *= g;
    }

    juce::dsp::AudioBlock<float> block (buffer);
    mixer.pushDrySamples (block);
    juce::dsp::ProcessContextReplacing<float> ctx (block);
    lowCut.process (ctx);
    tone.process (ctx);

    auto up = oversampling.processSamplesUp (block);
    const auto upN = (int) up.getNumSamples();
    const int factor = juce::jmax (1, upN / juce::jmax (1, n));
    for (int i = 0; i < upN; ++i)
    {
        const bool advance = (i % factor) == 0;
        const auto d = advance ? drive.getNextValue() : drive.getCurrentValue();
        const auto b = advance ? bias.getNextValue() : bias.getCurrentValue();
        for (size_t c = 0; c < up.getNumChannels(); ++c)
        {
            auto* s = up.getChannelPointer (c);
            s[i] = saturate (character, s[i] * d, b);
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
    updateMeter (buffer);
}

// =================================================================== GATE
const float GateModule::patterns[4][numSteps] = {
    { 1, 0, .6f, 0, 1, 0, .6f, 1, 1, 0, .6f, 0, 1, .4f, .6f, 0 },
    { 1, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, .5f, 0, 1, 0 },
    { 1, 0, 0, 0, .7f, 0, 0, 0, 1, 0, 0, .5f, .7f, 0, .5f, 0 },
    { 1, .25f, .5f, .75f, 1, .25f, .5f, .75f, 1, .25f, .5f, .75f, 1, .75f, .5f, .25f },
};

std::vector<ParamSpec> GateModule::specs() const
{
    std::vector<ParamSpec> v {
        fl ("depth", "Depth", 0.f, 1.f, 1.f, "", -1, "DEPTH - HOW HARD THE PATTERN CUTS"),
        ch ("mode", "Mode", { "Gate", "Trem", "Pan" }, 0, "MODE - VOLUME STEPS, SMOOTH TREMOLO OR PAN JUMPS"),
        ch ("rate", "Rate", { "1/8", "1/16", "1/32" }, 1, "RATE - LENGTH OF ONE STEP"),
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
    const double stepPpq = std::array<double, 3> { 0.5, 0.25, 0.125 } [(size_t) (int) p ("rate")];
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
} // namespace detec
