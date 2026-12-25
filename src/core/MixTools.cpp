#include "MixTools.h"
#include <complex>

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

void Biquad::set (Type t, double sr, double f, double q, double g)
{
    f = juce::jlimit (10.0, sr * 0.49, f);
    const double A = std::pow (10.0, g / 40.0), w = juce::MathConstants<double>::twoPi * f / sr;
    const double cw = std::cos (w), sw = std::sin (w), al = sw / (2.0 * juce::jmax (0.05, q));
    double B0, B1, B2, A0, A1, A2;
    switch (t)
    {
        case Bell:      B0 = 1 + al * A; B1 = -2 * cw; B2 = 1 - al * A; A0 = 1 + al / A; A1 = -2 * cw; A2 = 1 - al / A; break;
        case LowShelf:  { const double s = 2 * std::sqrt (A) * al;
                          B0 = A * ((A + 1) - (A - 1) * cw + s); B1 = 2 * A * ((A - 1) - (A + 1) * cw); B2 = A * ((A + 1) - (A - 1) * cw - s);
                          A0 = (A + 1) + (A - 1) * cw + s; A1 = -2 * ((A - 1) + (A + 1) * cw); A2 = (A + 1) + (A - 1) * cw - s; break; }
        case HighShelf: { const double s = 2 * std::sqrt (A) * al;
                          B0 = A * ((A + 1) + (A - 1) * cw + s); B1 = -2 * A * ((A - 1) + (A + 1) * cw); B2 = A * ((A + 1) + (A - 1) * cw - s);
                          A0 = (A + 1) - (A - 1) * cw + s; A1 = 2 * ((A - 1) - (A + 1) * cw); A2 = (A + 1) - (A - 1) * cw - s; break; }
        case HighPass:  B0 = (1 + cw) / 2; B1 = -(1 + cw); B2 = (1 + cw) / 2; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; break;
        default:        B0 = (1 - cw) / 2; B1 = 1 - cw; B2 = (1 - cw) / 2; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; break;
    }
    b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
}

// ================================================================== EQ
std::vector<ParamSpec> EqModule::specs() const
{
    return {
        fl ("hp", "Low Cut", 20.f, 600.f, 20.f, "Hz", 100.f, "LOW CUT - REMOVES EVERYTHING BELOW. 20 = OFF. 80-120 ON VOCALS AND GUITARS CLEANS UP RUMBLE"),
        fl ("lsg", "Low", -12.f, 12.f, 0.f, "dB", -1, "LOW - LOW SHELF BOOST OR CUT: WEIGHT AND BOOM"),
        fl ("lsf", "Low Freq", 30.f, 300.f, 80.f, "Hz", 100.f, "LOW FREQ - WHERE THE LOW SHELF STARTS"),
        fl ("lmg", "Low Mid", -12.f, 12.f, 0.f, "dB", -1, "LOW MID - BELL. CUT AROUND 200-500 HZ FOR LESS MUD AND BOXINESS"),
        fl ("lmf", "LM Freq", 80.f, 2000.f, 350.f, "Hz", 400.f, "LM FREQ - CENTRE OF THE LOW MID BELL"),
        fl ("lmq", "LM Q", 0.3f, 6.f, 1.f, "", 1.2f, "LM Q - WIDTH: LOW = BROAD AND MUSICAL, HIGH = NARROW, SURGICAL"),
        fl ("hmg", "High Mid", -12.f, 12.f, 0.f, "dB", -1, "HIGH MID - BELL. 2-5 KHZ = PRESENCE AND BITE, CUT IF HARSH"),
        fl ("hmf", "HM Freq", 500.f, 10000.f, 3000.f, "Hz", 2500.f, "HM FREQ - CENTRE OF THE HIGH MID BELL"),
        fl ("hmq", "HM Q", 0.3f, 6.f, 1.f, "", 1.2f, "HM Q - WIDTH OF THE HIGH MID BELL"),
        fl ("hsg", "High", -12.f, 12.f, 0.f, "dB", -1, "HIGH - HIGH SHELF: SHINE AND AIR, OR LESS HISS"),
        fl ("hsf", "High Freq", 1500.f, 18000.f, 10000.f, "Hz", 6000.f, "HIGH FREQ - WHERE THE HIGH SHELF STARTS"),
        fl ("lp", "High Cut", 1000.f, 22000.f, 22000.f, "Hz", 8000.f, "HIGH CUT - REMOVES EVERYTHING ABOVE. 22K = OFF. TAKE BACKGROUND PARTS OUT OF THE WAY"),
        ch ("character", "Character", { "Clean", "British", "American", "Tube" }, 0,
            "CHARACTER - CLEAN = TRANSPARENT, BRITISH = SMOOTH AND WARM, AMERICAN = PUNCHY, BANDS GET NARROWER THE MORE YOU BOOST, TUBE = BROAD SHELVES AND TUBE WARMTH"),
        fl ("output", "Output", -12.f, 12.f, 0.f, "dB", -1, "OUTPUT - LEVEL AFTER THE EQ. MATCH IT SO BOOSTS DON'T FOOL YOUR EARS"),
    };
}

std::vector<Preset> EqModule::presets() const
{
    return {
        // vocals
        { "VOCAL CLEAN UP",  { { "hp", 100.f }, { "lmg", -3.f }, { "lmf", 300.f }, { "lmq", 1.4f }, { "hsg", 2.5f }, { "hsf", 10000.f }, { "character", 1.f } } },
        { "VOCAL PRESENCE",  { { "hp", 90.f }, { "lmg", -2.f }, { "lmf", 250.f }, { "hmg", 3.f }, { "hmf", 3500.f }, { "hmq", .9f }, { "hsg", 1.5f } } },
        { "VOCAL AIR",       { { "hp", 100.f }, { "lmg", -2.f }, { "lmf", 400.f }, { "hsg", 4.f }, { "hsf", 12000.f }, { "character", 1.f } } },
        { "VOCAL WARM",      { { "hp", 70.f }, { "lsg", 1.5f }, { "lsf", 150.f }, { "hmg", -1.5f }, { "hmf", 3000.f }, { "hsg", 1.f }, { "character", 3.f } } },
        { "RAP VOCAL",       { { "hp", 110.f }, { "lsg", 2.f }, { "lsf", 180.f }, { "lmg", -4.f }, { "lmf", 450.f }, { "lmq", 1.5f }, { "hmg", 3.5f }, { "hmf", 4000.f }, { "character", 2.f } } },
        { "BACKING VOX",     { { "hp", 180.f }, { "lmg", -4.f }, { "lmf", 350.f }, { "hmg", -2.f }, { "hmf", 2500.f }, { "hsg", 2.f }, { "hsf", 12000.f } } },
        { "DEEP VOICE",      { { "hp", 60.f }, { "lmg", -3.f }, { "lmf", 220.f }, { "hmg", 2.f }, { "hmf", 2500.f }, { "hsg", 2.f }, { "character", 1.f } } },
        // drums
        { "KICK PUNCH",      { { "hp", 30.f }, { "lsg", 4.f }, { "lsf", 60.f }, { "lmg", -5.f }, { "lmf", 350.f }, { "lmq", 2.f }, { "hmg", 3.f }, { "hmf", 3500.f }, { "character", 2.f } } },
        { "KICK SUB",        { { "lsg", 6.f }, { "lsf", 50.f }, { "lmg", -4.f }, { "lmf", 300.f }, { "lmq", 1.5f }, { "lp", 8000.f }, { "character", 3.f } } },
        { "SNARE CRACK",     { { "hp", 80.f }, { "lsg", 2.f }, { "lsf", 200.f }, { "lmg", -3.f }, { "lmf", 600.f }, { "hmg", 4.f }, { "hmf", 5000.f }, { "character", 2.f } } },
        { "SNARE FAT",       { { "hp", 70.f }, { "lsg", 3.f }, { "lsf", 180.f }, { "hmg", 2.f }, { "hmf", 3000.f }, { "hsg", -1.f }, { "character", 1.f } } },
        { "HATS CRISP",      { { "hp", 300.f }, { "lmg", -3.f }, { "lmf", 800.f }, { "hsg", 3.f }, { "hsf", 9000.f } } },
        { "HATS SOFT",       { { "hp", 250.f }, { "hmg", -3.f }, { "hmf", 6000.f }, { "hmq", 1.5f }, { "lp", 14000.f } } },
        { "OVERHEADS",       { { "hp", 120.f }, { "lmg", -2.f }, { "lmf", 400.f }, { "hsg", 2.5f }, { "hsf", 12000.f }, { "character", 1.f } } },
        { "ROOM DARK",       { { "hp", 60.f }, { "lmg", -2.f }, { "lmf", 500.f }, { "hsg", -4.f }, { "hsf", 6000.f } } },
        { "DRUM BUS EQ",     { { "lsg", 2.f }, { "lsf", 70.f }, { "lmg", -1.5f }, { "lmf", 400.f }, { "hmg", 1.5f }, { "hmf", 4000.f }, { "hsg", 1.5f }, { "character", 2.f } } },
        // bass
        { "BASS DEFINITION", { { "hp", 30.f }, { "lsg", 3.f }, { "lsf", 80.f }, { "lmg", -3.f }, { "lmf", 250.f }, { "hmg", 3.f }, { "hmf", 1000.f }, { "character", 2.f } } },
        { "BASS WARM",       { { "hp", 30.f }, { "lsg", 4.f }, { "lsf", 90.f }, { "hmg", -2.f }, { "hmf", 2500.f }, { "lp", 9000.f }, { "character", 3.f } } },
        { "SUB ONLY",        { { "hp", 25.f }, { "lsg", 3.f }, { "lsf", 60.f }, { "lp", 2000.f } } },
        { "808 CLEAN",       { { "hp", 25.f }, { "lmg", -4.f }, { "lmf", 300.f }, { "lmq", 1.5f }, { "hmg", 2.f }, { "hmf", 1200.f } } },
        // guitars
        { "ACOUSTIC SPARKLE",{ { "hp", 90.f }, { "lmg", -3.f }, { "lmf", 250.f }, { "hsg", 3.f }, { "hsf", 10000.f }, { "character", 1.f } } },
        { "ELECTRIC BITE",   { { "hp", 90.f }, { "lmg", -2.f }, { "lmf", 400.f }, { "hmg", 3.f }, { "hmf", 2500.f }, { "lp", 9000.f }, { "character", 2.f } } },
        { "GUITAR MUD CUT",  { { "hp", 100.f }, { "lmg", -4.f }, { "lmf", 300.f }, { "lmq", 1.2f } } },
        // keys and synths
        { "PIANO OPEN",      { { "hp", 50.f }, { "lmg", -2.f }, { "lmf", 300.f }, { "hsg", 2.5f }, { "hsf", 9000.f }, { "character", 1.f } } },
        { "PAD SCOOP",       { { "hp", 150.f }, { "lmg", -4.f }, { "lmf", 500.f }, { "lmq", .7f }, { "hmg", -2.f }, { "hmf", 3000.f } } },
        { "SYNTH LEAD CUT",  { { "hp", 150.f }, { "lmg", -2.f }, { "lmf", 350.f }, { "hmg", 2.5f }, { "hmf", 2000.f }, { "character", 2.f } } },
        { "KEYS WARM",       { { "hp", 40.f }, { "lsg", 2.f }, { "lsf", 120.f }, { "hsg", -1.5f }, { "hsf", 8000.f }, { "character", 3.f } } },
        // mix and master
        { "MIX SMILE",       { { "lsg", 2.f }, { "lsf", 60.f }, { "hsg", 2.f }, { "hsf", 12000.f }, { "character", 1.f } } },
        { "MIX WARM",        { { "lsg", 1.5f }, { "lsf", 100.f }, { "hsg", -1.f }, { "hsf", 9000.f }, { "character", 3.f } } },
        { "MASTER POLISH",   { { "hp", 25.f }, { "lsg", 1.f }, { "lsf", 50.f }, { "lmg", -1.f }, { "lmf", 300.f }, { "lmq", .8f }, { "hsg", 1.5f }, { "hsf", 14000.f }, { "character", 1.f } } },
        { "TUBE LOW TRICK",  { { "lsg", 4.f }, { "lsf", 60.f }, { "lmg", -2.f }, { "lmf", 200.f }, { "lmq", .8f }, { "character", 3.f } } },
        { "REVERB RETURN",   { { "hp", 300.f }, { "lmg", -2.f }, { "lmf", 600.f }, { "lp", 9000.f } } },
        { "HIGH PASS 80",    { { "hp", 80.f } } },
        { "HIGH PASS 150",   { { "hp", 150.f } } },
    };
}

void EqModule::prepare (const juce::dsp::ProcessSpec& s) { sr = s.sampleRate; out.reset (sr, 0.03); reset(); }

void EqModule::configure (std::array<Biquad, 7>& bd, double rate, bool& useHp, bool& useLp) const
{
    const int character = (int) p ("character");
    // British / American: bells get narrower the more you boost or cut (proportional Q)
    const double propQ = character == 1 ? 0.35 : (character == 2 ? 0.8 : 0.0);
    auto qFor = [propQ] (double q, double g) { return q * (1.0 + propQ * std::abs (g) / 6.0); };
    const double shelfQ = character == 3 ? 0.5 : 0.707;
    const double hpf = p ("hp"), lpf = p ("lp");
    bd[0].set (Biquad::HighPass, rate, hpf, 0.54, 0); bd[1].set (Biquad::HighPass, rate, hpf, 1.31, 0);   // 24 dB/oct
    bd[2].set (Biquad::LowShelf, rate, p ("lsf"), shelfQ, p ("lsg"));
    bd[3].set (Biquad::Bell, rate, p ("lmf"), qFor (p ("lmq"), p ("lmg")), p ("lmg"));
    bd[4].set (Biquad::Bell, rate, p ("hmf"), qFor (p ("hmq"), p ("hmg")), p ("hmg"));
    bd[5].set (Biquad::HighShelf, rate, p ("hsf"), shelfQ, p ("hsg"));
    bd[6].set (Biquad::LowPass, rate, lpf, 0.707, 0);
    useHp = hpf > 21.0; useLp = lpf < 21500.0;
}

double EqModule::responseDb (double hz) const
{
    std::array<Biquad, 7> bd;
    bool useHp, useLp;
    configure (bd, 48000.0, useHp, useLp);
    const double w = juce::MathConstants<double>::twoPi * hz / 48000.0;
    const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
    double db = p ("output");
    for (int k = 0; k < 7; ++k)
    {
        if ((k <= 1 && ! useHp) || (k == 6 && ! useLp)) continue;
        const auto& q = bd[(size_t) k];
        const auto h = (q.b0 + q.b1 * z1 + q.b2 * z2) / (1.0 + q.a1 * z1 + q.a2 * z2);
        db += 20.0 * std::log10 (std::max (1.0e-9, std::abs (h)));
    }
    return db;
}

void EqModule::process (juce::AudioBuffer<float>& b, const TimeInfo&)
{
    const int n = b.getNumSamples(), chans = juce::jmin (2, b.getNumChannels());
    const int character = (int) p ("character");
    bool useHp, useLp;
    configure (bands, sr, useHp, useLp);
    const float drive = character == 0 ? 0.f : (character == 3 ? 0.35f : 0.15f);
    out.setTargetValue (juce::Decibels::decibelsToGain (p ("output")));
    for (int i = 0; i < n; ++i)
    {
        const float g = out.getNextValue();
        for (int c = 0; c < chans; ++c)
        {
            float x = b.getSample (c, i);
            if (useHp) x = bands[1].run (c, bands[0].run (c, x));
            for (int k = 2; k <= 5; ++k) x = bands[(size_t) k].run (c, x);
            if (useLp) x = bands[6].run (c, x);
            if (drive > 0.f) x = std::tanh (x * (1.f + drive)) / (1.f + drive * 0.8f);   // a little desk/tube weight
            b.setSample (c, i, x * g);
        }
    }
    updateMeter (b);
}

// ================================================================== COMP
std::vector<ParamSpec> CompModule::specs() const
{
    return {
        fl ("thresh", "Threshold", -48.f, 0.f, -18.f, "dB", -1, "THRESHOLD - LEVEL WHERE IT STARTS TO WORK. LOWER = MORE COMPRESSION. WATCH THE METER"),
        ch ("style", "Style", { "VCA", "FET", "Opto", "Vari-Mu" }, 0,
            "STYLE - VCA = CLEAN, PUNCHY (BUSSES, DRUMS). FET = FAST, AGGRESSIVE, ADDS EXCITEMENT (VOCALS, ROOMS). OPTO = SMOOTH, SLOW, MUSICAL (VOCALS, BASS). VARI-MU = SOFT, WARM GLUE (MIX BUS)"),
        fl ("ratio", "Ratio", 1.f, 20.f, 4.f, ":1", 4.f, "RATIO - HOW HARD IT PUSHES DOWN ABOVE THE THRESHOLD. 2 = GENTLE, 4 = CLEAR, 10+ = LIMITING"),
        fl ("attack", "Attack", 0.05f, 100.f, 10.f, "ms", 10.f, "ATTACK - HOW FAST IT GRABS. SLOW (20-30 MS) LETS THE HIT THROUGH = PUNCH, FAST = SMOOTHER, LESS PUNCH"),
        fl ("release", "Release", 10.f, 1500.f, 150.f, "ms", 150.f, "RELEASE - HOW FAST IT LETS GO. FAST = MORE ENERGY AND PUMP, SLOW = EVEN AND CALM"),
        fl ("makeup", "Makeup", 0.f, 24.f, 0.f, "dB", -1, "MAKEUP - TURNS THE LEVEL BACK UP AFTER COMPRESSION, SO YOU COMPARE FAIRLY"),
        fl ("knee", "Knee", 0.f, 12.f, 6.f, "dB", -1, "KNEE - SOFT (HIGH) = EASES IN GENTLY, HARD (0) = CLEAR EDGE"),
        fl ("schp", "SC Low Cut", 20.f, 500.f, 20.f, "Hz", 100.f, "SC LOW CUT - IGNORES THE LOW END WHEN DECIDING HOW MUCH TO COMPRESS. STOPS THE KICK FROM PUMPING THE WHOLE MIX"),
        fl ("mix", "Mix", 0.f, 1.f, 1.f, "", -1, "MIX - BLEND WITH THE UNCOMPRESSED SIGNAL (PARALLEL / NEW YORK COMPRESSION)"),
    };
}

std::vector<Preset> CompModule::presets() const
{
    auto P = [] (const char* name, float style, float thresh, float ratio, float atk, float rel, float makeup,
                 float knee = 6.f, float schp = 20.f, float mix = 1.f) {
        return Preset { name, { { "style", style }, { "thresh", thresh }, { "ratio", ratio }, { "attack", atk }, { "release", rel },
                                { "makeup", makeup }, { "knee", knee }, { "schp", schp }, { "mix", mix } } };
    };
    return {
        // vocals
        P ("VOCAL LEVELER",   2, -24, 3,   10,  300, 5),
        P ("VOCAL FET GRAB",  1, -26, 4,   1,   80,  6, 3, 100),
        P ("RAP VOCAL",       1, -28, 6,   0.5, 60,  8, 2, 120),
        P ("BACKING VOX GLUE",0, -24, 3,   15,  200, 4, 6, 150),
        P ("GENTLE OPTO",     2, -18, 2,   10,  400, 2),
        // drums
        P ("KICK PUNCH",      0, -20, 4,   25,  80,  4, 3),
        P ("SNARE SNAP",      1, -22, 5,   8,   60,  5, 2, 80),
        P ("SNARE FAT",       0, -26, 6,   1,   120, 6, 3, 60, 0.6f),
        P ("HATS TAME",       2, -20, 3,   5,   100, 2, 6, 300),
        P ("DRUM BUS GLUE",   0, -16, 2,   30,  100, 2.5f, 6, 90),
        P ("DRUM SMASH",      1, -34, 20,  0.1f,50,  12, 0, 60, 0.35f),
        P ("ROOM SQUASH",     1, -36, 20,  0.2f,40,  14, 0),
        // bass
        P ("BASS STEADY",     2, -22, 4,   10,  200, 4),
        P ("BASS FET",        1, -24, 4,   3,   100, 5, 3),
        P ("808 CONTROL",     0, -18, 3,   10,  60,  3, 4),
        // instruments
        P ("ACOUSTIC SMOOTH", 2, -22, 2.5f,10,  250, 3, 6, 100),
        P ("ELECTRIC EVEN",   1, -22, 4,   4,   120, 4, 4, 100),
        P ("PIANO GENTLE",    2, -20, 2,   15,  300, 2),
        P ("SYNTH TAME",      0, -20, 3,   5,   100, 3),
        P ("PAD BREATHE",     3, -24, 2,   30,  600, 3, 12),
        // busses
        P ("MIX BUS GLUE",    0, -12, 2,   30,  300, 1.5f, 6, 60),
        P ("MIX BUS VARI",    3, -14, 1.5f,25,  500, 2, 12, 40),
        P ("MASTER SAFETY",   0, -6,  4,   0.5f,100, 0, 3),
        P ("PARALLEL CRUSH",  1, -34, 20,  0.1f,60,  12, 0, 40, 0.3f),
        P ("FAST FET",        1, -24, 8,   0.2f,50,  6, 2),
        P ("SLOW VARI",       3, -20, 2,   60,  800, 3, 12),
    };
}

void CompModule::prepare (const juce::dsp::ProcessSpec& s) { sr = s.sampleRate; mix.reset (sr, 0.03); reset(); }

void CompModule::process (juce::AudioBuffer<float>& b, const TimeInfo&)
{
    const int n = b.getNumSamples(), chans = juce::jmin (2, b.getNumChannels());
    const int style = (int) p ("style");
    const float thresh = p ("thresh"), knee = juce::jmax (style >= 2 ? 6.f : 0.f, p ("knee"));
    float ratio = p ("ratio");
    const float atkMs = style == 2 ? juce::jmax (10.f, p ("attack")) : (style == 3 ? juce::jmax (5.f, p ("attack")) : p ("attack"));
    const float relMs = p ("release");
    const float makeup = juce::Decibels::decibelsToGain (p ("makeup"));
    const float scA = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * p ("schp") / sr));
    const float aAtk = (float) std::exp (-1.0 / (atkMs * 0.001 * sr));
    const float rmsA = (float) std::exp (-1.0 / (0.010 * sr));
    mix.setTargetValue (p ("mix"));
    float maxGr = 0.f;
    for (int i = 0; i < n; ++i)
    {
        // detector: high-passed sidechain, peak (FET) or rms (others)
        float lvl = 0.f;
        for (int c = 0; c < chans; ++c)
        {
            const float x = b.getSample (c, i);
            scHp[(size_t) c] += scA * (x - scHp[(size_t) c]);
            lvl = juce::jmax (lvl, std::abs (x - scHp[(size_t) c]));
        }
        float det;
        if (style == 1) det = lvl;
        else { rms = rmsA * rms + (1.f - rmsA) * lvl * lvl; det = std::sqrt (rms) * 1.414f; }
        const float inDb = juce::Decibels::gainToDecibels (det, -100.f);
        // vari-mu: ratio grows with how far over the threshold you are
        float r = style == 3 ? 1.f + (ratio - 1.f) * juce::jlimit (0.f, 1.f, (inDb - thresh) / 18.f) : ratio;
        const float over = inDb - thresh;
        float target;   // gain reduction in dB (positive)
        if (over <= -knee * 0.5f) target = 0.f;
        else if (over < knee * 0.5f && knee > 0.f) { const float t = over + knee * 0.5f; target = (1.f - 1.f / r) * t * t / (2.f * knee); }
        else target = (1.f - 1.f / r) * over;
        // release: opto lets go slowly after heavy reduction (program dependent)
        double relS = relMs * 0.001;
        if (style == 2) { optoMem = juce::jmax (target, optoMem * 0.99995f); relS *= 1.0 + optoMem / 6.0; }
        const float aRel = (float) std::exp (-1.0 / (relS * sr));
        grDb = target > grDb ? aAtk * grDb + (1.f - aAtk) * target : aRel * grDb + (1.f - aRel) * target;
        maxGr = juce::jmax (maxGr, grDb);
        const float g = juce::Decibels::decibelsToGain (-grDb) * makeup;
        const float m = mix.getNextValue();
        for (int c = 0; c < chans; ++c)
        {
            const float x = b.getSample (c, i);
            float y = x * g;
            if (style == 1) y = std::tanh (y * 1.15f) / 1.15f;                    // FET: a bit of edge
            else if (style == 3) y = std::tanh (y * 1.3f) / 1.3f;                  // vari-mu: tube warmth
            b.setSample (c, i, x * (1.f - m) + y * m);
        }
    }
    reduction = maxGr;
    updateMeter (b);
}

std::unique_ptr<Module> makeEq()   { return std::make_unique<EqModule>(); }
std::unique_ptr<Module> makeComp() { return std::make_unique<CompModule>(); }
} // namespace detec
