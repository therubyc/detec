#include "DetecFx.h"

namespace detec
{
using PS = ParamSpec;
static PS fl (const char* k, const char* n, float lo, float hi, float def, const char* unit, float centre, const char* tip)
{
    PS s; s.key = k; s.name = n; s.lo = lo; s.hi = hi; s.def = def; s.unit = unit; s.centre = centre; s.tip = tip; return s;
}
static PS ch (const char* k, const char* n, juce::StringArray c, int def, const char* tip)
{
    PS s; s.key = k; s.name = n; s.kind = PS::Choice; s.choices = c; s.def = (float) def; s.hi = (float) (c.size() - 1); s.tip = tip; return s;
}
static PS bo (const char* k, const char* n, bool def, const char* tip)
{
    PS s; s.key = k; s.name = n; s.kind = PS::Bool; s.def = def ? 1.f : 0.f; s.tip = tip; return s;
}
static inline float onePoleCoef (double hz, double sr) { return (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * hz / sr)); }
static inline float softClip (float x) { return std::tanh (x); }
static float hann (double x) { return x <= 0.0 || x >= 1.0 ? 0.f : (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * x)); }

// ================================================================== PRISM
std::vector<ParamSpec> PrismModule::specs() const
{
    return {
        fl ("pitch", "Pitch", -12.f, 12.f, 12.f, "st", -1, "PITCH - HOW MUCH EACH SPLICE IS SHIFTED, IN SEMITONES. +12 = AN OCTAVE UP"),
        ch ("sync", "Delay", { "Free", "1/16", "1/8", "1/8D", "1/4", "1/4D", "1/2" }, 0, "DELAY - FREE USES THE TIME KNOB, OR LOCK THE ECHO TO THE BEAT"),
        fl ("time", "Time", 0.f, 2000.f, 250.f, "ms", 300.f, "TIME - GAP BEFORE THE CRYSTALS COME BACK (WHEN DELAY IS FREE)"),
        fl ("splice", "Splice", 20.f, 1000.f, 180.f, "ms", 150.f, "SPLICE - LENGTH OF EACH CUT PIECE. SHORT = GLITTER, LONG = PHRASES"),
        fl ("recycle", "Recycle", 0.f, 0.95f, 0.35f, "", -1, "RECYCLE - FEEDS THE SPLICES BACK IN: THEY CLIMB HIGHER AND HIGHER EACH ROUND"),
        bo ("reverse", "Reverse", true, "REVERSE - PLAYS EVERY SPLICE BACKWARDS"),
        fl ("fine", "Fine", -50.f, 50.f, 0.f, "ct", -1, "FINE - DETUNE IN CENTS FOR CHORUSY SHIMMER"),
        fl ("spread", "Spread", 0.f, 1.f, 0.5f, "", -1, "SPREAD - LEFT AND RIGHT GET DIFFERENT SPLICES: WIDER"),
        fl ("tone", "Tone", 500.f, 18000.f, 8000.f, "Hz", 3000.f, "TONE - DARKENS THE CRYSTALS (AND THEIR REPEATS)"),
        fl ("mix", "Mix", 0.f, 1.f, 0.4f, "", -1, "MIX - HOW MUCH CRYSTAL OVER THE DRY SOUND"),
    };
}

std::vector<Preset> PrismModule::presets() const
{
    return {
        { "OCTAVE GLASS",  { { "pitch", 12.f }, { "splice", 180.f }, { "recycle", .35f }, { "reverse", 1.f } } },
        { "REVERSE FIFTH", { { "pitch", 7.f }, { "splice", 300.f }, { "recycle", .4f }, { "reverse", 1.f }, { "sync", 4.f } } },
        { "SHIMMER CLIMB", { { "pitch", 12.f }, { "splice", 120.f }, { "recycle", .7f }, { "reverse", 0.f }, { "tone", 6000.f }, { "mix", .35f } } },
        { "DOWN UNDER",    { { "pitch", -12.f }, { "splice", 250.f }, { "recycle", .3f }, { "reverse", 1.f }, { "tone", 4000.f } } },
        { "GLITTER",       { { "pitch", 12.f }, { "splice", 35.f }, { "recycle", .5f }, { "reverse", 1.f }, { "sync", 1.f }, { "spread", 1.f } } },
        { "DETUNE WASH",   { { "pitch", 0.f }, { "fine", 18.f }, { "splice", 400.f }, { "recycle", .55f }, { "reverse", 0.f }, { "spread", .8f } } },
        { "BACKWARDS",     { { "pitch", 0.f }, { "splice", 600.f }, { "recycle", .2f }, { "reverse", 1.f }, { "sync", 6.f }, { "mix", .5f } } },
        { "CRYSTAL CAVE",  { { "pitch", 7.f }, { "splice", 220.f }, { "recycle", .8f }, { "reverse", 1.f }, { "tone", 3000.f }, { "mix", .45f } } },
    };
}

void PrismModule::prepare (const juce::dsp::ProcessSpec& s)
{
    sr = s.sampleRate;
    for (auto& b : buf) b.setSize ((int) (sr * 6.5));
    mix.reset (sr, 0.03);
    reset();
}

void PrismModule::reset()
{
    for (auto& b : buf) b.clear();
    for (int c = 0; c < 2; ++c)
        for (int v = 0; v < 2; ++v) voices[(size_t) c][(size_t) v] = { v * 0.5, 1.0, 0.0 };
    lp = {}; fb = {};
}

void PrismModule::process (juce::AudioBuffer<float>& b, const TimeInfo& t)
{
    const int n = b.getNumSamples(), chans = juce::jmin (2, b.getNumChannels());
    const double ratio = std::pow (2.0, (p ("pitch") + p ("fine") / 100.0) / 12.0);
    static const double beats[] = { 0, 0.25, 0.5, 0.75, 1.0, 1.5, 2.0 };
    const int sync = (int) p ("sync");
    const double delayMs = sync > 0 ? beats[juce::jlimit (1, 6, sync)] * 60000.0 / juce::jmax (30.0, t.bpm) : (double) p ("time");
    const double delay = juce::jlimit (1.0, sr * 2.2, delayMs * sr / 1000.0);
    const double splice = juce::jlimit (16.0, sr * 1.05, (double) p ("splice") * sr / 1000.0);
    const float recycle = p ("recycle"), spread = p ("spread");
    const bool reverse = p ("reverse") > 0.5f;
    const float toneA = onePoleCoef (p ("tone"), sr);
    mix.setTargetValue (p ("mix"));

    for (int i = 0; i < n; ++i)
    {
        const float m = mix.getNextValue();
        for (int c = 0; c < 2; ++c)
        {
            const float x = b.getSample (juce::jmin (c, chans - 1), i);
            auto& r = buf[(size_t) c];
            r.push (x + softClip (fb[(size_t) c] * recycle));
            const double len = splice * (c == 1 ? 1.0 + 0.23 * spread : 1.0);   // right side cuts differently -> width
            float wet = 0.f;
            for (auto& v : voices[(size_t) c])
            {
                if (v.t >= 1.0)
                {   // new splice: anchor = where the echo should come from right now
                    v.t -= 1.0;
                    v.len = len;
                    v.anchor = delay + (c == 1 ? spread * len * 0.37 : 0.0);
                }
                const double s = v.t * v.len;   // samples into this splice
                // forward: read from (anchor + len*ratio) back towards anchor; reverse: from anchor further into the past
                double ago = reverse ? v.anchor + s * ratio + s : v.anchor + v.len * ratio - s * ratio + s;
                ago = juce::jlimit (0.0, (double) r.d.size() - 4.0, ago);
                wet += r.read (ago) * hann (v.t);
                v.t += 1.0 / v.len;
            }
            lp[(size_t) c] += toneA * (wet - lp[(size_t) c]);
            fb[(size_t) c] = lp[(size_t) c];
            if (c < chans) b.setSample (c, i, x * (1.f - m) + lp[(size_t) c] * m);
        }
    }
    updateMeter (b);
}

// ================================================================== PHASE
std::vector<ParamSpec> PhaserModule::specs() const
{
    return {
        fl ("depth", "Depth", 0.f, 1.f, 0.7f, "", -1, "DEPTH - HOW FAR THE SWEEP TRAVELS"),
        ch ("source", "Source", { "LFO", "Env", "Steps" }, 0, "SOURCE - LFO = STEADY SWEEP, ENV = FOLLOWS HOW HARD YOU PLAY, STEPS = JUMPS ON THE GRID"),
        ch ("rate", "Rate", { "Free", "4/1", "2/1", "1/1", "1/2", "1/4", "1/8", "1/16" }, 3, "RATE - SPEED IN BARS/NOTES. FREE USES THE HZ KNOB"),
        fl ("hz", "Hz", 0.03f, 10.f, 0.4f, "Hz", 0.6f, "HZ - SWEEP SPEED WHEN RATE IS FREE"),
        ch ("stages", "Stages", { "4", "6", "8", "12", "16" }, 1, "STAGES - MORE STAGES = MORE NOTCHES = DEEPER, MORE JET-LIKE"),
        fl ("center", "Center", 100.f, 5000.f, 700.f, "Hz", 800.f, "CENTER - WHERE THE SWEEP SITS"),
        fl ("feedback", "Feedback", -0.95f, 0.95f, 0.5f, "", -1, "FEEDBACK - RESONANCE: MAKES THE SWEEP SING. NEGATIVE = DIFFERENT, HOLLOW NOTCHES"),
        ch ("color", "Color", { "Vintage", "Modern" }, 0, "COLOR - VINTAGE = SOFT AND WARM (SATURATES), MODERN = CLEAN AND DEEP"),
        fl ("spread", "Spread", 0.f, 1.f, 0.4f, "", -1, "SPREAD - LEFT AND RIGHT SWEEP OUT OF STEP: STEREO MOTION"),
        fl ("mix", "Mix", 0.f, 1.f, 0.5f, "", -1, "MIX - 0.5 = CLASSIC PHASER. MORE OR LESS = SUBTLER"),
    };
}

std::vector<Preset> PhaserModule::presets() const
{
    return {
        { "SLOW SWOOSH",  { { "rate", 3.f }, { "stages", 1.f }, { "feedback", .5f } } },
        { "JET",          { { "rate", 2.f }, { "stages", 4.f }, { "feedback", .85f }, { "depth", .9f }, { "color", 1.f } } },
        { "SUBTLE 4",     { { "rate", 4.f }, { "stages", 0.f }, { "feedback", .2f }, { "depth", .5f }, { "mix", .4f } } },
        { "FUNK QUACK",   { { "source", 1.f }, { "stages", 2.f }, { "feedback", .6f }, { "depth", .8f }, { "center", 500.f } } },
        { "STEP PHASE",   { { "source", 2.f }, { "rate", 7.f }, { "stages", 3.f }, { "feedback", .7f } } },
        { "HOLLOW",       { { "rate", 3.f }, { "stages", 2.f }, { "feedback", -.8f }, { "depth", .6f } } },
        { "WIDE DRIFT",   { { "rate", 0.f }, { "hz", .08f }, { "stages", 3.f }, { "feedback", .4f }, { "spread", 1.f } } },
        { "FAST WARBLE",  { { "rate", 0.f }, { "hz", 5.f }, { "stages", 1.f }, { "feedback", .3f }, { "depth", .4f } } },
    };
}

void PhaserModule::prepare (const juce::dsp::ProcessSpec& s) { sr = s.sampleRate; mix.reset (sr, 0.03); reset(); }
void PhaserModule::reset() { x1 = {}; y1 = {}; last = {}; env = 0.f; phase = 0.0; lastStep = -1; stepVal = stepTarget = 0.f; }

void PhaserModule::process (juce::AudioBuffer<float>& b, const TimeInfo& t)
{
    const int n = b.getNumSamples(), chans = juce::jmin (2, b.getNumChannels());
    static const int stageCount[] = { 4, 6, 8, 12, 16 };
    static const double rateBeats[] = { 0, 16, 8, 4, 2, 1, 0.5, 0.25 };
    const int stages = stageCount[juce::jlimit (0, 4, (int) p ("stages"))];
    const int rate = (int) p ("rate"), source = (int) p ("source");
    const double bpm = juce::jmax (30.0, t.bpm);
    const double hz = rate > 0 ? bpm / 60.0 / rateBeats[rate] : (double) p ("hz");
    const float depth = p ("depth"), fbk = p ("feedback"), spread = p ("spread");
    const double centre = p ("center");
    const bool vintage = (int) p ("color") == 0;
    mix.setTargetValue (p ("mix"));
    const float envA = onePoleCoef (30.0, sr), envR = onePoleCoef (4.0, sr);

    // steps: one new random value per 1/16 (or per rate division)
    const double stepBeats = rate > 0 ? juce::jmin (1.0, rateBeats[rate]) : 0.25;
    if (source == 2)
    {
        const long long s = (long long) std::floor (t.ppq / stepBeats);
        if (s != lastStep) { lastStep = s; stepTarget = rng.nextFloat() * 2.f - 1.f; }
    }
    for (int i = 0; i < n; ++i)
    {
        float in = 0.f;
        for (int c = 0; c < chans; ++c) in = juce::jmax (in, std::abs (b.getSample (c, i)));
        env += (in > env ? envA : envR) * (in - env);
        phase += hz / sr;
        if (phase >= 1.0) phase -= 1.0;
        stepVal += 0.002f * (stepTarget - stepVal);
        const float m = mix.getNextValue();
        for (int c = 0; c < chans; ++c)
        {
            float l;
            if (source == 1) l = juce::jlimit (0.f, 1.f, env * 4.f) * 2.f - 1.f;
            else if (source == 2) l = stepVal;
            else l = (float) std::sin (juce::MathConstants<double>::twoPi * (phase + (c == 1 ? spread * 0.5 : 0.0)));
            const double f = juce::jlimit (20.0, sr * 0.45, centre * std::pow (2.0, depth * 2.5 * l));
            const double tn = std::tan (juce::MathConstants<double>::pi * f / sr);
            const float a = (float) ((tn - 1.0) / (tn + 1.0));
            const float x = b.getSample (c, i);
            float y = x + fbk * (vintage ? softClip (last[(size_t) c] * 1.2f) / 1.2f : last[(size_t) c]);
            auto& X = x1[(size_t) c]; auto& Y = y1[(size_t) c];
            for (int s = 0; s < stages; ++s)
            {
                const float o = a * y + X[(size_t) s] - a * Y[(size_t) s];
                X[(size_t) s] = y; Y[(size_t) s] = o; y = o;
            }
            last[(size_t) c] = y;
            const float wet = vintage ? softClip (y * 0.9f) / 0.9f : y;
            b.setSample (c, i, x * (1.f - m) + wet * m);
        }
    }
    updateMeter (b);
}

// ================================================================== SHIFT
std::vector<ParamSpec> ShiftModule::specs() const
{
    return {
        fl ("detune", "Detune", 0.f, 1.f, 0.5f, "", -1, "DETUNE - HOW FAR THE TWO COPIES ARE DETUNED (UP TO 30 CENTS). MORE = WIDER AND MORE CHORUSY"),
        ch ("style", "Style", { "I", "II", "III" }, 0, "STYLE - I = STILL AND CLEAN, II = SLOWLY BREATHING, III = DEEPER MOVEMENT AND LONGER DELAYS"),
        fl ("delay", "Delay", 0.f, 1.f, 0.4f, "", -1, "DELAY - HOW LATE THE COPIES COME (2-30 MS). MORE = BIGGER, LESS = TIGHTER"),
        fl ("focus", "Focus", 0.f, 1.f, 0.4f, "", -1, "FOCUS - KEEPS THE LOWS OUT OF THE COPIES, SO THE BASS STAYS CENTRED AND TIGHT"),
        fl ("mix", "Mix", 0.f, 1.f, 0.5f, "", -1, "MIX - HOW LOUD THE WIDE COPIES ARE NEXT TO THE ORIGINAL"),
    };
}

std::vector<Preset> ShiftModule::presets() const
{
    return {
        { "CLASSIC WIDE",  { { "detune", .5f }, { "style", 0.f } } },
        { "SUBTLE",        { { "detune", .25f }, { "delay", .25f }, { "mix", .35f } } },
        { "BREATHING",     { { "detune", .55f }, { "style", 1.f }, { "delay", .5f } } },
        { "HUGE VOCAL",    { { "detune", .7f }, { "style", 2.f }, { "delay", .6f }, { "focus", .6f }, { "mix", .55f } } },
        { "TIGHT DOUBLE",  { { "detune", .35f }, { "delay", .1f }, { "focus", .7f } } },
        { "SEASICK",       { { "detune", 1.f }, { "style", 2.f }, { "delay", .9f }, { "mix", .7f } } },
    };
}

void ShiftModule::prepare (const juce::dsp::ProcessSpec& s) { sr = s.sampleRate; buf.setSize ((int) (sr * 0.25)); mix.reset (sr, 0.03); reset(); }
void ShiftModule::reset() { buf.clear(); ramp = { 0.0, 0.5 }; hp = {}; hpx = {}; lfo = 0.0; }

// doppler pitch shift: two taps whose delay ramps, crossfaded so the jump is never heard
float ShiftModule::shifted (int side, float ratio, double base)
{
    const double win = sr * 0.040;
    double& rp = ramp[(size_t) side];
    rp += (1.0 - ratio) / win;            // ratio < 1 -> delay grows -> lower
    rp -= std::floor (rp);
    float y = 0.f;
    for (int k = 0; k < 2; ++k)
    {
        const double ph = std::fmod (rp + 0.5 * k, 1.0);
        y += buf.read (base + ph * win) * (float) std::sin (juce::MathConstants<double>::pi * ph);
    }
    return y * 0.7071f;
}

void ShiftModule::process (juce::AudioBuffer<float>& b, const TimeInfo&)
{
    const int n = b.getNumSamples(), chans = b.getNumChannels();
    const int style = (int) p ("style");
    const float cents = p ("detune") * 30.f;
    const double baseMs = 2.0 + p ("delay") * (style == 2 ? 40.0 : 28.0);
    const float hpA = onePoleCoef (20.0 + std::pow (p ("focus"), 2.f) * 800.0, sr);
    mix.setTargetValue (p ("mix"));
    for (int i = 0; i < n; ++i)
    {
        const float mono = chans > 1 ? 0.5f * (b.getSample (0, i) + b.getSample (1, i)) : b.getSample (0, i);
        buf.push (mono);
        lfo += (style == 2 ? 0.37 : 0.13) / sr;
        if (lfo >= 1.0) lfo -= 1.0;
        const float wob = style == 0 ? 0.f : (float) std::sin (juce::MathConstants<double>::twoPi * lfo) * (style == 2 ? 0.6f : 0.3f);
        const float m = mix.getNextValue();
        for (int side = 0; side < 2; ++side)
        {
            const float c = cents * (side == 0 ? -1.f : 1.f) * (1.f + (side == 0 ? wob : -wob));
            const double d = baseMs * sr / 1000.0 * (side == 0 ? 1.0 : 1.31);
            float w = shifted (side, std::pow (2.f, c / 1200.f), d);
            hp[(size_t) side] += hpA * (w - hp[(size_t) side]);   // lowpass state; subtract = highpass
            w -= hp[(size_t) side];
            const int ch = juce::jmin (side, chans - 1);
            b.setSample (ch, i, b.getSample (ch, i) + w * m * (chans > 1 ? 1.f : 0.5f));
        }
    }
    updateMeter (b);
}

// ================================================================== PLATE
float PlateModule::AP::run (float x, double mod)
{
    const float d = mod != 0.0 ? r.read ((double) len - 1.0 + mod) : r.at (len - 1);
    const float v = x - g * d;   // standard lattice allpass
    r.push (v);
    return d + g * v;
}

std::vector<ParamSpec> PlateModule::specs() const
{
    return {
        fl ("decay", "Decay", 0.f, 1.f, 0.55f, "", -1, "DECAY - HOW LONG THE PLATE RINGS. HIGH = ENDLESS"),
        fl ("predelay", "Predelay", 0.f, 250.f, 10.f, "ms", 60.f, "PREDELAY - A GAP BEFORE THE REVERB STARTS, KEEPS VOCALS AND DRUMS CLEAR"),
        fl ("damping", "Damping", 0.f, 1.f, 0.3f, "", -1, "DAMPING - HOW FAST THE HIGHS DIE IN THE TAIL. MORE = DARKER"),
        fl ("tone", "Tone", 0.f, 1.f, 0.8f, "", -1, "TONE - BRIGHTNESS OF WHAT GOES INTO THE PLATE"),
        fl ("lowcut", "Low Cut", 20.f, 800.f, 120.f, "Hz", 150.f, "LOW CUT - TAKES MUD OUT OF THE REVERB"),
        fl ("mod", "Motion", 0.f, 1.f, 0.3f, "", -1, "MOTION - GENTLE MOVEMENT IN THE TAIL, LESS METALLIC"),
        fl ("mix", "Mix", 0.f, 1.f, 0.25f, "", -1, "MIX - HOW MUCH REVERB"),
    };
}

std::vector<Preset> PlateModule::presets() const
{
    return {
        { "VOCAL PLATE",  { { "decay", .55f }, { "predelay", 40.f }, { "damping", .35f }, { "mix", .22f } } },
        { "SNARE PLATE",  { { "decay", .45f }, { "predelay", 5.f }, { "damping", .2f }, { "tone", 1.f }, { "lowcut", 250.f }, { "mix", .3f } } },
        { "SHORT BRIGHT", { { "decay", .25f }, { "damping", .1f }, { "tone", 1.f }, { "mix", .2f } } },
        { "DARK LONG",    { { "decay", .85f }, { "damping", .7f }, { "tone", .5f }, { "predelay", 20.f }, { "mix", .3f } } },
        { "ENDLESS",      { { "decay", .98f }, { "damping", .4f }, { "mod", .6f }, { "mix", .4f } } },
        { "SMALL ROOMY",  { { "decay", .15f }, { "damping", .5f }, { "mix", .18f } } },
        { "RETURN 100 WET", { { "decay", .6f }, { "predelay", 25.f }, { "damping", .35f }, { "lowcut", 200.f }, { "mix", 1.f } } },
    };
}

void PlateModule::prepare (const juce::dsp::ProcessSpec& s)
{
    sr = s.sampleRate;
    pre.setSize ((int) (sr * 0.3));
    const double inLen[] = { 142, 107, 379, 277 };
    const float inG[] = { 0.75f, 0.75f, 0.625f, 0.625f };
    for (int i = 0; i < 4; ++i) { inAP[(size_t) i].len = sc (inLen[i]); inAP[(size_t) i].g = inG[i]; inAP[(size_t) i].r.setSize (inAP[(size_t) i].len + 4); }
    auto setAP = [this] (AP& a, double l, float g) { a.len = sc (l); a.g = g; a.r.setSize (a.len + sc (40) + 4); };
    auto setDL = [this] (DL& d, double l) { d.len = sc (l); d.r.setSize (d.len + 4); };
    setAP (apL1, 672, -0.7f); setDL (dlL1, 4453); setAP (apL2, 1800, 0.5f); setDL (dlL2, 3720);
    setAP (apR1, 908, -0.7f); setDL (dlR1, 4217); setAP (apR2, 2656, 0.5f); setDL (dlR2, 3163);
    mix.reset (sr, 0.03);
    reset();
}

void PlateModule::reset()
{
    pre.clear();
    for (auto& a : inAP) a.r.clear();
    for (auto* a : { &apL1, &apL2, &apR1, &apR2 }) a->r.clear();
    for (auto* d : { &dlL1, &dlL2, &dlR1, &dlR2 }) d->r.clear();
    bwState = dampL = dampR = tankL = tankR = 0.f;
    hpState = {}; hpIn = {};
}

void PlateModule::process (juce::AudioBuffer<float>& b, const TimeInfo&)
{
    const int n = b.getNumSamples(), chans = b.getNumChannels();
    const float decay = 0.2f + 0.78f * std::pow (p ("decay"), 0.7f);
    const float damp = 0.05f + 0.9f * p ("damping");
    const float bw = 0.15f + 0.84f * p ("tone");
    const double preS = juce::jlimit (0.0, sr * 0.28, (double) p ("predelay") * sr / 1000.0);
    const double exc = p ("mod") * 16.0 * sr / 29761.0;
    const float hpA = onePoleCoef (p ("lowcut"), sr);
    mix.setTargetValue (p ("mix"));
    for (int i = 0; i < n; ++i)
    {
        const float xl = b.getSample (0, i), xr = b.getSample (juce::jmin (1, chans - 1), i);
        pre.push (0.5f * (xl + xr));
        float x = pre.read (preS);
        bwState += bw * (x - bwState);
        x = bwState;
        for (auto& a : inAP) x = a.run (x);
        modPh += 1.0 / sr;
        if (modPh >= 1.0) modPh -= 1.0;
        const double mL = exc * std::sin (juce::MathConstants<double>::twoPi * modPh);
        const double mR = exc * std::cos (juce::MathConstants<double>::twoPi * modPh);
        // left half of the figure eight
        float l = apL1.run (x + decay * tankR, mL);
        l = dlL1.run (l);
        dampL += (1.f - damp) * (l - dampL);
        l = apL2.run (dampL * decay);
        tankL = dlL2.run (l);
        // right half
        float r = apR1.run (x + decay * tankL, mR);
        r = dlR1.run (r);
        dampR += (1.f - damp) * (r - dampR);
        r = apR2.run (dampR * decay);
        tankR = dlR2.run (r);
        // output taps (Dattorro)
        auto tap = [] (const Ring& rg, int at) { return rg.at (at); };
        float yl = tap (dlR1.r, sc (266)) + tap (dlR1.r, sc (2974)) - tap (apR2.r, sc (1913)) + tap (dlR2.r, sc (1996))
                 - tap (dlL1.r, sc (1990)) - tap (apL2.r, sc (187)) - tap (dlL2.r, sc (1066));
        float yr = tap (dlL1.r, sc (353)) + tap (dlL1.r, sc (3627)) - tap (apL2.r, sc (1228)) + tap (dlL2.r, sc (2673))
                 - tap (dlR1.r, sc (2111)) - tap (apR2.r, sc (335)) - tap (dlR2.r, sc (121));
        yl *= 0.6f; yr *= 0.6f;
        hpState[0] += hpA * (yl - hpState[0]); yl -= hpState[0];
        hpState[1] += hpA * (yr - hpState[1]); yr -= hpState[1];
        const float m = mix.getNextValue();
        b.setSample (0, i, xl * (1.f - m * 0.5f) + yl * m);
        if (chans > 1) b.setSample (1, i, xr * (1.f - m * 0.5f) + yr * m);
    }
    updateMeter (b);
}

// ================================================================== CRUSH
std::vector<ParamSpec> CrushModule::specs() const
{
    return {
        fl ("crush", "Crush", 0.f, 1.f, 0.4f, "", -1, "CRUSH - HOW HARD IT SMASHES. LOW = GLUE, HIGH = EVERYTHING PULLED UP AND DIRTY"),
        fl ("darkness", "Darkness", 0.f, 1.f, 0.2f, "", -1, "DARKNESS - ROLLS OFF THE TOP. SMASHED SOUNDS GET HARSH, THIS TAMES THEM"),
        fl ("release", "Release", 0.f, 1.f, 0.3f, "", -1, "RELEASE - HOW FAST IT LETS GO. FAST = PUMPING AND ROOMY, SLOW = STEADY"),
        ch ("character", "Character", { "Grind", "Punch" }, 0, "CHARACTER - GRIND = MAXIMUM SQUASH AND GRIT, PUNCH = LETS THE HITS THROUGH FIRST"),
        fl ("mix", "Mix", 0.f, 1.f, 1.f, "", -1, "MIX - BLEND WITH THE DRY SOUND (PARALLEL COMPRESSION: KEEPS THE HITS, ADDS THE ROOM)"),
        fl ("output", "Output", -24.f, 12.f, 0.f, "dB", -1, "OUTPUT - LEVEL AFTER THE CRUSH"),
    };
}

std::vector<Preset> CrushModule::presets() const
{
    return {
        { "ROOM SMASH", { { "crush", .75f }, { "release", .2f }, { "darkness", .3f }, { "output", -2.0f } } },
        { "DRUM GLUE", { { "crush", .35f }, { "release", .4f }, { "character", 1.f }, { "output", -5.5f } } },
        { "PARALLEL",     { { "crush", .9f }, { "release", .25f }, { "mix", .35f } } },
        { "LOFI CRUSHED", { { "crush", 1.f }, { "darkness", .7f }, { "release", .1f }, { "output", -1.0f } } },
        { "PUNCH", { { "crush", .5f }, { "character", 1.f }, { "release", .5f }, { "output", -4.5f } } },
        { "BASS LOCK", { { "crush", .55f }, { "release", .7f }, { "darkness", .4f }, { "output", -2.0f } } },
    };
}

void CrushModule::prepare (const juce::dsp::ProcessSpec& s) { sr = s.sampleRate; mix.reset (sr, 0.03); reset(); }

void CrushModule::process (juce::AudioBuffer<float>& b, const TimeInfo&)
{
    const int n = b.getNumSamples(), chans = juce::jmin (2, b.getNumChannels());
    const float crush = p ("crush");
    const float drive = juce::Decibels::decibelsToGain (crush * 30.f);
    const float thresh = juce::Decibels::decibelsToGain (-14.f);
    const bool punch = (int) p ("character") == 1;
    const float att = onePoleCoef (punch ? 120.0 : 3000.0, sr);
    const float rel = onePoleCoef (1.0 / (0.02 + p ("release") * 0.5), sr);
    const float lpA = onePoleCoef (18000.0 * std::pow (0.08, p ("darkness")), sr);
    const float makeup = juce::Decibels::decibelsToGain (p ("output") - crush * 6.f);
    mix.setTargetValue (p ("mix"));
    float maxRed = 0.f;
    for (int i = 0; i < n; ++i)
    {
        float lvl = 0.f;
        for (int c = 0; c < chans; ++c) lvl = juce::jmax (lvl, std::abs (b.getSample (c, i) * drive));
        env += (lvl > env ? att : rel) * (lvl - env);
        const float g = env > thresh ? thresh / env : 1.f;    // limiter-style: everything above the line comes down
        maxRed = juce::jmax (maxRed, -juce::Decibels::gainToDecibels (g, -60.f));
        const float m = mix.getNextValue();
        for (int c = 0; c < chans; ++c)
        {
            const float x = b.getSample (c, i);
            float y = softClip (x * drive * g * 1.6f) / 1.6f;
            lp[(size_t) c] += lpA * (y - lp[(size_t) c]);
            lp2[(size_t) c] += lpA * (lp[(size_t) c] - lp2[(size_t) c]);
            y = lp2[(size_t) c] * makeup * 2.f;
            b.setSample (c, i, x * (1.f - m) + y * m);
        }
    }
    reduction = maxRed;
    updateMeter (b);
}

// ================================================================== ALTER
std::vector<ParamSpec> AlterModule::specs() const
{
    return {
        fl ("pitch", "Pitch", -12.f, 12.f, 0.f, "st", -1, "PITCH - MOVES THE NOTE UP OR DOWN IN SEMITONES, THE VOICE CHARACTER STAYS"),
        fl ("formant", "Formant", -12.f, 12.f, 0.f, "st", -1, "FORMANT - CHANGES THE CHARACTER WITHOUT CHANGING THE NOTE: DOWN = BIGGER, DEEPER THROAT, UP = SMALLER, CHIPMUNK"),
        ch ("mode", "Mode", { "Transpose", "Robot" }, 0, "MODE - TRANSPOSE FOLLOWS THE SINGER, ROBOT HOLDS ONE FIXED NOTE (SET BY PITCH)"),
        fl ("drive", "Drive", 0.f, 1.f, 0.f, "", -1, "DRIVE - A LITTLE GRIT ON THE RESULT"),
        fl ("mix", "Mix", 0.f, 1.f, 1.f, "", -1, "MIX - BLEND WITH THE ORIGINAL (HALF-WAY = HARMONY WITH YOURSELF)"),
        fl ("output", "Output", -24.f, 12.f, 0.f, "dB", -1, "OUTPUT - LEVEL AFTER"),
    };
}

std::vector<Preset> AlterModule::presets() const
{
    return {
        { "OCTAVE DOWN", { { "pitch", -12.f }, { "output", -2.0f } } },
        { "MONSTER", { { "pitch", -5.f }, { "formant", -6.f }, { "drive", .3f }, { "output", -5.5f } } },
        { "CHIPMUNK", { { "pitch", 7.f }, { "formant", 6.f }, { "output", 3.5f } } },
        { "BIG THROAT",   { { "formant", -4.f } } },
        { "SMALL VOICE", { { "formant", 4.f }, { "output", 2.0f } } },
        { "ROBOT", { { "mode", 1.f }, { "pitch", 0.f }, { "drive", .2f }, { "output", -3.0f } } },
        { "FIFTH HARMONY", { { "pitch", 7.f }, { "mix", .5f }, { "output", 6.0f } } },
        { "OCTAVE STACK", { { "pitch", 12.f }, { "mix", .4f }, { "output", 5.0f } } },
    };
}

void AlterModule::prepare (const juce::dsp::ProcessSpec& s)
{
    sr = s.sampleRate;
    maxPeriod = (int) (sr / 75.0);
    minPeriod = (int) (sr / 900.0);
    delay = 5 * maxPeriod + 64;   // a grain (stretched by formant down) must be placed before its first sample is heard
    in.setSize (delay * 3 + maxPeriod * 4);
    dec.assign (1024, 0.f);
    int len = 1; while (len < delay * 4) len <<= 1;
    out.assign ((size_t) len, 0.f); outMask = len - 1;
    dryL.setSize (delay + 8); dryR.setSize (delay + 8);
    mix.reset (sr, 0.03);
    reset();
}

void AlterModule::reset()
{
    in.clear(); dryL.clear(); dryR.clear();
    std::fill (dec.begin(), dec.end(), 0.f);
    std::fill (out.begin(), out.end(), 0.f);
    decW = decCount = hop = 0; decAcc = 0.f;
    now = 0; nextMark = 0; lastAnalysis = 0; period = smoothPeriod = 0.0;
}

// pitch detection (YIN-style difference function) on a 4x decimated copy
void AlterModule::detect()
{
    const int D = 4, N = (int) dec.size();
    const int maxLag = maxPeriod / D + 2, minLag = juce::jmax (2, minPeriod / D);
    const int W = juce::jmin (N - maxLag - 1, 2 * maxLag);
    auto x = [this, N] (int ago) { return dec[(size_t) ((decW - 1 - ago + N * 4) % N)]; };
    float energy = 0.f;
    for (int j = 0; j < W; ++j) energy += x (j) * x (j);
    if (energy / (float) W < 1.0e-5f) { period = 0.0; detectedHz = 0.f; return; }   // silence
    std::vector<float> d ((size_t) maxLag + 1, 0.f);
    float run = 0.f;
    int best = -1;
    for (int tau = 1; tau <= maxLag; ++tau)
    {
        float s = 0.f;
        for (int j = 0; j < W; ++j) { const float df = x (j) - x (j + tau); s += df * df; }
        run += s;
        d[(size_t) tau] = s * (float) tau / juce::jmax (1.0e-9f, run);   // cumulative mean normalised
        if (tau >= minLag && best < 0 && d[(size_t) tau] < 0.18f) best = tau;
        if (best > 0 && tau == best + 1 && d[(size_t) tau] < d[(size_t) best]) best = tau;
    }
    if (best < 0) { period = 0.0; detectedHz = 0.f; return; }
    double tau = best;
    if (best > 1 && best < maxLag)
    {   // parabolic refinement
        const float a = d[(size_t) best - 1], bb = d[(size_t) best], c = d[(size_t) best + 1];
        const float den = a - 2.f * bb + c;
        if (std::abs (den) > 1.0e-9f) tau += 0.5 * (a - c) / den;
    }
    period = juce::jlimit ((double) minPeriod, (double) maxPeriod, tau * D);
    detectedHz = (float) (sr / period);
}

void AlterModule::placeGrain (double tsOut, double ta, double T, double f)
{
    // grain: 2T of input around ta, read with step f (formant), added to the output around tsOut
    const double half = T / f;
    const int h = (int) half;
    const long long centre = (long long) tsOut;
    for (int k = -h; k <= h; ++k)
    {
        const double src = ta + k * f;                  // absolute input time
        const double ago = (double) (now - 1) - src;
        if (ago < 0.0 || ago > (double) in.d.size() - 4.0) continue;
        const float w = hann (0.5 + (double) k / (2.0 * half));
        out[(size_t) ((centre + k + delay) & outMask)] += in.read (ago) * w;
    }
}

void AlterModule::process (juce::AudioBuffer<float>& b, const TimeInfo&)
{
    const int n = b.getNumSamples(), chans = b.getNumChannels();
    const double ratio = std::pow (2.0, p ("pitch") / 12.0);
    const double fmt = std::pow (2.0, p ("formant") / 12.0);
    const bool robot = (int) p ("mode") == 1;
    const float drive = p ("drive");
    const float outG = juce::Decibels::decibelsToGain (p ("output"));
    mix.setTargetValue (p ("mix"));
    for (int i = 0; i < n; ++i)
    {
        const float l = b.getSample (0, i), r = b.getSample (juce::jmin (1, chans - 1), i);
        const float mono = 0.5f * (l + r);
        in.push (mono);
        dryL.push (l); dryR.push (r);
        decAcc += mono;
        if (++decCount == 4) { dec[(size_t) decW] = decAcc * 0.25f; decW = (decW + 1) % (int) dec.size(); decAcc = 0.f; decCount = 0; }
        if (++hop >= 256) { hop = 0; detect(); smoothPeriod = period > 0.0 ? (smoothPeriod > 0.0 ? smoothPeriod * 0.6 + period * 0.4 : period) : 0.0; }
        ++now;

        // synthesis marks: a grain may be placed once its whole input lies in the past
        const double Tin = smoothPeriod > 0.0 ? smoothPeriod : sr * 0.008;   // unvoiced: small fixed grains
        double Tout = robot ? sr / (110.0 * ratio) : Tin / ratio;
        Tout = juce::jlimit ((double) minPeriod * 0.5, (double) maxPeriod * 2.0, Tout);
        while (nextMark + Tin / fmt + Tin + 2.0 < (double) now)
        {
            // analysis point: snap to a grid of input periods so successive grains stay in phase
            while (lastAnalysis + Tin <= nextMark) lastAnalysis += Tin;
            if (lastAnalysis < nextMark - 4.0 * Tin) lastAnalysis = nextMark;
            const double ta = (nextMark - lastAnalysis < 0.5 * Tin) ? lastAnalysis : lastAnalysis + Tin;
            placeGrain (nextMark, ta, Tin, fmt);   // input from ta, heard at the output mark
            // marks are Tout apart: closer than the input period = higher pitch
            nextMark += Tout;
        }

        const size_t idx = (size_t) (now & outMask);
        const float gain = (float) juce::jlimit (0.25, 2.0, Tout / Tin);
        float y = out[idx] * gain;
        out[idx] = 0.f;
        if (drive > 0.f) y = softClip (y * (1.f + drive * 6.f)) / (1.f + drive * 2.f);
        y *= outG;
        const float m = mix.getNextValue();
        const float dl = dryL.at (delay - 1), dr = dryR.at (delay - 1);
        b.setSample (0, i, dl * (1.f - m) + y * m);
        if (chans > 1) b.setSample (1, i, dr * (1.f - m) + y * m);
    }
    updateMeter (b);
}

std::unique_ptr<Module> makePrism()  { return std::make_unique<PrismModule>(); }
std::unique_ptr<Module> makePhaser() { return std::make_unique<PhaserModule>(); }
std::unique_ptr<Module> makeShift()  { return std::make_unique<ShiftModule>(); }
std::unique_ptr<Module> makePlate()  { return std::make_unique<PlateModule>(); }
std::unique_ptr<Module> makeCrush()  { return std::make_unique<CrushModule>(); }
std::unique_ptr<Module> makeAlter()  { return std::make_unique<AlterModule>(); }
} // namespace detec
