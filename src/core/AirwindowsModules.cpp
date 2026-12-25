#include "AirwindowsModules.h"

namespace detec
{
using namespace awfx;

// each engine names its parameters A, B, C ... in order
#define AW1(T) template <> void AwModule<T>::apply() { engine->A = v ("a"); }
#define AW2(T) template <> void AwModule<T>::apply() { engine->A = v ("a"); engine->B = v ("b"); }
#define AW3(T) template <> void AwModule<T>::apply() { engine->A = v ("a"); engine->B = v ("b"); engine->C = v ("c"); }
#define AW4(T) template <> void AwModule<T>::apply() { engine->A = v ("a"); engine->B = v ("b"); engine->C = v ("c"); engine->D = v ("d"); }
#define AW5(T) template <> void AwModule<T>::apply() { engine->A = v ("a"); engine->B = v ("b"); engine->C = v ("c"); engine->D = v ("d"); engine->E = v ("e"); }
#define AW6(T) template <> void AwModule<T>::apply() { engine->A = v ("a"); engine->B = v ("b"); engine->C = v ("c"); engine->D = v ("d"); engine->E = v ("e"); engine->F = v ("f"); }
#define AW7(T) template <> void AwModule<T>::apply() { engine->A = v ("a"); engine->B = v ("b"); engine->C = v ("c"); engine->D = v ("d"); engine->E = v ("e"); engine->F = v ("f"); engine->G = v ("g"); }
AW1 (AwConsole7Channel) AW1 (AwConsole7Buss) AW3 (AwChannel9) AW4 (AwBussColors4)
AW2 (AwTube2) AW2 (AwMackity) AW4 (AwDistortion) AW6 (AwCabs)
AW3 (AwChorusEnsemble) AW5 (AwVibrato) AW4 (AwMelt) AW7 (AwMatrixVerb) AW6 (AwTapeDelay2) AW6 (AwAir)
#define AW0(T) template <> void AwModule<T>::apply() {}
AW1 (AwRighteous4) AW6 (AwDesk4) AW3 (AwCoils2) AW0 (AwInterstage) AW2 (AwHuge) AW0 (AwGringer)
AW5 (AwChamber) AW4 (AwVerbity) AW3 (AwDeEss) AW1 (AwFlutter) AW2 (AwStereoChorus) AW5 (AwPurestEcho)
template <> void AwModule<AwCapacitor2>::apply() { engine->A = v ("a"); engine->B = v ("b"); engine->C = v ("c"); engine->D = v ("d"); }
template <> void AwModule<AwPressure4>::apply()  { engine->A = v ("a"); engine->B = v ("b"); engine->C = v ("c"); engine->D = v ("d"); }
template <> void AwModule<AwPoint>::apply()      { engine->A = v ("a"); engine->B = v ("b"); engine->C = v ("c"); }
template <> void AwModule<AwGalactic>::apply()   { engine->A = v ("a"); engine->B = v ("b"); engine->C = v ("c"); engine->D = v ("d"); engine->E = v ("e"); }
template <> void AwModule<AwToTape6>::apply()    { engine->A = v ("a"); engine->B = v ("b"); engine->C = v ("c"); engine->D = v ("d"); engine->E = v ("e"); engine->F = v ("f"); }

std::unique_ptr<Module> makeCapacitor()
{
    return std::make_unique<AwModule<AwCapacitor2>> ("Capacitor",
        "AIRWINDOWS CAPACITOR2 - SOFT LOW AND HIGH PASS THAT REACTS TO LOUDNESS LIKE OLD CAPACITORS",
        std::vector<AwParam> {
            { "a", "Lowpass", 1.f, "LOWPASS - CLOSES THE TOP. 1 = OPEN, LOWER = DARKER" },
            { "b", "Highpass", 0.f, "HIGHPASS - TRIMS THE LOWS. 0 = OPEN, HIGHER = THINNER" },
            { "c", "NonLin", 0.f, "NONLIN - LOUD PARTS SHIFT THE FILTER, LIKE REAL CAPACITORS. 0 = CLEAN" },
            { "d", "Dry/Wet", 1.f, "DRY/WET - BLEND WITH THE UNFILTERED SIGNAL" } },
        std::vector<Preset> {
            { "WARM TOP", { { "a", .6f }, { "b", 0.f }, { "c", .3f }, { "trim", 2.0f } } },
            { "TELEPHONE", { { "a", .55f }, { "b", .18f }, { "c", .5f }, { "trim", 11.0f } } },
            { "THIN OUT", { { "a", 1.f }, { "b", .15f }, { "trim", 8.0f } } },
            { "MUFFLED", { { "a", .3f }, { "b", 0.f }, { "c", .6f }, { "trim", 2.0f } } },
            { "BREATHING",  { { "a", .5f }, { "b", .1f }, { "c", 1.f } } } });
}

std::unique_ptr<Module> makePressure()
{
    return std::make_unique<AwModule<AwPressure4>> ("Pressure",
        "AIRWINDOWS PRESSURE4 - COMPRESSOR WITH A VARI-MU FEEL. TURN UP PRESSURE, THEN SHAPE THE MOVEMENT",
        std::vector<AwParam> {
            { "a", "Pressure", 0.f, "PRESSURE - HOW HARD IT COMPRESSES (ALSO LOWERS THE THRESHOLD, WITH MAKEUP GAIN)" },
            { "b", "Speed", 0.2f, "SPEED - HOW FAST IT LETS GO AGAIN. HIGH = PUMPY, LOW = SMOOTH" },
            { "c", "Mewiness", 1.f, "MEWINESS - CURVE OF THE GAIN CHANGE: 1 = SNAPPY, 0 = SOFT AND TUBE-LIKE" },
            { "d", "Output", 1.f, "OUTPUT - LEVEL AFTER COMPRESSION (A SOFT CLIPPER FOLLOWS)" } },
        std::vector<Preset> {
            { "GENTLE GLUE", { { "a", .2f }, { "b", .15f }, { "c", .5f }, { "trim", -1.5f } } },
            { "DRUM SMASH", { { "a", .7f }, { "b", .6f }, { "c", 1.f }, { "d", .8f }, { "trim", -2.0f } } },
            { "PUMP", { { "a", .6f }, { "b", .9f }, { "c", 1.f }, { "d", .85f }, { "trim", -3.0f } } },
            { "VOCAL LEVEL", { { "a", .35f }, { "b", .25f }, { "c", .3f }, { "trim", -2.5f } } },
            { "SQUASHED", { { "a", 1.f }, { "b", .4f }, { "c", .7f }, { "d", .7f }, { "trim", 2.5f } } } });
}

std::unique_ptr<Module> makePoint()
{
    return std::make_unique<AwModule<AwPoint>> ("Point",
        "AIRWINDOWS POINT - TRANSIENT SHAPER: MORE OR LESS ATTACK ON EVERY HIT",
        std::vector<AwParam> {
            { "b", "Point", 0.5f, "POINT - ABOVE THE MIDDLE = SHARPER ATTACK, BELOW = SOFTER, MORE SUSTAIN" },
            { "a", "Input Trim", 0.5f, "INPUT TRIM - LEVEL INTO POINT, -12 TO +12 DB (MIDDLE = 0 DB)" },
            { "c", "Reaction", 0.5f, "REACTION SPEED - HOW SHORT A HIT COUNTS AS A TRANSIENT" } },
        std::vector<Preset> {
            { "SNAPPY DRUMS", { { "b", .75f }, { "c", .5f }, { "trim", 1.0f } } },
            { "SOFT HITS",    { { "b", .25f }, { "c", .5f } } },
            { "CLICK", { { "b", .9f }, { "c", .2f }, { "a", .45f }, { "trim", -1.5f } } },
            { "SUSTAIN", { { "b", .1f }, { "c", .7f }, { "a", .55f }, { "trim", -1.0f } } } });
}

std::unique_ptr<Module> makeGalactic()
{
    return std::make_unique<AwModule<AwGalactic>> ("Galactic",
        "AIRWINDOWS GALACTIC - HUGE, DARK, SLOWLY MOVING REVERB",
        std::vector<AwParam> {
            { "d", "Bigness", 1.f, "BIGNESS - SIZE OF THE SPACE, FROM ROOM TO CATHEDRAL" },
            { "a", "Replace", 0.5f, "REPLACE - HOW FAST NEW SOUND REPLACES THE TAIL. LOW = ENDLESS, HIGH = SHORT" },
            { "b", "Brightness", 0.5f, "BRIGHTNESS - TONE OF THE TAIL" },
            { "c", "Detune", 0.5f, "DETUNE - SLOW PITCH WANDER INSIDE THE TAIL, LIKE A CHORUS" },
            { "e", "Dry/Wet", 0.35f, "DRY/WET - BLEND OF DRY SIGNAL AND REVERB" } },
        std::vector<Preset> {
            { "SPACE PAD", { { "d", 1.f }, { "a", .3f }, { "b", .4f }, { "c", .6f }, { "e", .45f }, { "trim", 9.5f } } },
            { "DARK ROOM", { { "d", .35f }, { "a", .7f }, { "b", .25f }, { "c", .3f }, { "e", .25f }, { "trim", 6.0f } } },
            { "ENDLESS", { { "d", 1.f }, { "a", .05f }, { "b", .5f }, { "c", .8f }, { "e", .8f }, { "trim", 12.0f } } },
            { "BRIGHT HALL", { { "d", .8f }, { "a", .5f }, { "b", .85f }, { "c", .4f }, { "e", .3f }, { "trim", 6.0f } } },
            { "FULL WET", { { "d", 1.f }, { "a", .4f }, { "b", .5f }, { "c", .5f }, { "e", 1.f }, { "trim", 7.5f } } } });
}

std::unique_ptr<Module> makeToTape()
{
    return std::make_unique<AwModule<AwToTape6>> ("ToTape",
        "AIRWINDOWS TOTAPE6 - A WHOLE TAPE MACHINE: SATURATION, HEAD BUMP, FLUTTER",
        std::vector<AwParam> {
            { "a", "Input", 0.5f, "INPUT - HOW HARD YOU HIT THE TAPE, -12 TO +12 DB (MIDDLE = 0 DB)" },
            { "b", "Soften", 0.5f, "SOFTEN - ROUNDS OFF THE HIGHS LIKE TAPE DOES" },
            { "c", "Head B", 0.5f, "HEAD B - HEAD BUMP: THE LOW-END BOOST OF A TAPE PLAYBACK HEAD" },
            { "d", "Flutter", 0.5f, "FLUTTER - FAST PITCH WOBBLE OF THE TAPE TRANSPORT" },
            { "e", "Output", 0.5f, "OUTPUT - LEVEL AFTER THE TAPE, -12 TO +12 DB" },
            { "f", "Dry/Wet", 1.f, "DRY/WET - BLEND OF CLEAN AND TAPE" } },
        std::vector<Preset> {
            { "CLEAN TAPE", { { "a", .5f }, { "b", .3f }, { "c", .3f }, { "d", .2f }, { "trim", -5.0f } } },
            { "HOT TAPE", { { "a", .75f }, { "b", .5f }, { "c", .5f }, { "d", .3f }, { "e", .4f }, { "trim", -9.0f } } },
            { "WORN MACHINE", { { "a", .6f }, { "b", .8f }, { "c", .6f }, { "d", .9f }, { "e", .45f }, { "trim", -7.5f } } },
            { "BASS BUMP", { { "a", .55f }, { "b", .4f }, { "c", 1.f }, { "d", .2f }, { "e", .45f }, { "trim", -8.5f } } } });
}

// ============================================================ CONSOLES
// Airwindows Console: put CHANNEL on every track instead of the fader and BUSS on the master.
// Channel "encodes", Buss "decodes": together the tracks add up like on an analog desk.
std::unique_ptr<Module> makeConsoleChannel()
{
    auto m = std::make_unique<AwModule<AwConsole7Channel>> ("Console Ch",
        "AIRWINDOWS CONSOLE7 CHANNEL - LAST ON EVERY TRACK. NOTHING MAY CHANGE THE LEVEL AFTER IT: KEEP THE DAW FADER AT 0 DB AND MIX WITH THIS FADER. CONSOLE BUSS GOES ON THE MASTER",
        std::vector<AwParam> {
            { "a", "Fader", 0.772f, "FADER - YOUR TRACK FADER NOW. 0.772 = UNITY. THIS IS THE LAST PLACE WHERE YOU CHANGE THE LEVEL" } },
        std::vector<Preset> {
            { "UNITY",     { { "a", .772f } } },
            { "PUSHED",    { { "a", .9f } } },
            { "HOT",       { { "a", 1.f } } },
            { "TUCKED IN", { { "a", .6f } } } });
    m->withTrim = false;
    return m;
}

std::unique_ptr<Module> makeConsoleBuss()
{
    auto m = std::make_unique<AwModule<AwConsole7Buss>> ("Console Buss",
        "AIRWINDOWS CONSOLE7 BUSS - FIRST ON THE MASTER (OR A GROUP). NOTHING MAY CHANGE THE LEVEL BEFORE IT. EVERY TRACK GOING IN NEEDS CONSOLE CH AS ITS LAST DEVICE",
        std::vector<AwParam> {
            { "a", "Master", 1.f, "MASTER - MASTER FADER OF THE CONSOLE, 1 = UNITY. TURN DOWN HERE IF THE MIX IS TOO HOT, NOT BEFORE IT" } },
        std::vector<Preset> {
            { "UNITY",       { { "a", 1.f } } },
            { "LITTLE LESS", { { "a", .85f } } },
            { "QUIET MIX",   { { "a", .7f } } } });
    m->withTrim = false;
    return m;
}

std::unique_ptr<Module> makeChannel9()
{
    return std::make_unique<AwModule<AwChannel9>> ("Channel9",
        "AIRWINDOWS CHANNEL9 - THE SOUND OF A DESK CHANNEL: PICK A CONSOLE, THEN PUSH THE DRIVE",
        std::vector<AwParam> {
            { "b", "Drive", 0.f, "DRIVE - HOW HARD YOU HIT THE CHANNEL. 0 = CLEAN, UP = MORE CONSOLE GRIT (0-200 %)" },
            { "a", "Console", 0.f, "CONSOLE - WHICH DESK: NEVE = WARM, API = PUNCHY, SSL = TIGHT, TEAC = LOFI, MACKIE = BRIGHT", "NEVE|API|SSL|TEAC|MACKIE" },
            { "c", "Output", 1.f, "OUTPUT - LEVEL AFTER THE CHANNEL" } },
        std::vector<Preset> {
            { "NEVE WARMTH", { { "a", 0.f }, { "b", .5f }, { "trim", -1.5f } } },
            { "API PUNCH", { { "a", 1.f }, { "b", .6f }, { "trim", -2.0f } } },
            { "SSL TIGHT", { { "a", 2.f }, { "b", .45f }, { "trim", -1.5f } } },
            { "TEAC HOME", { { "a", 3.f }, { "b", .8f }, { "trim", -3.0f } } },
            { "MACKIE BRIGHT", { { "a", 4.f }, { "b", .6f }, { "trim", -2.0f } } } });
}

std::unique_ptr<Module> makeBussColors()
{
    return std::make_unique<AwModule<AwBussColors4>> ("Buss Colors",
        "AIRWINDOWS BUSSCOLORS4 - THE COLOUR OF A SUMMING BUSS. FOR GROUPS AND THE MASTER",
        std::vector<AwParam> {
            { "b", "Input Trim", 0.5f, "INPUT TRIM - HOW HARD INTO THE BUSS, -18 TO +18 DB (MIDDLE = 0 DB). MORE = MORE COLOUR" },
            { "a", "Color", 0.f, "COLOR - WHICH BUSS: DARK, ROCK, LUSH, VIBE, HOLO, PUNCH, STEEL, TUBE", "DARK|ROCK|LUSH|VIBE|HOLO|PUNCH|STEEL|TUBE" },
            { "c", "Output Trim", 0.5f, "OUTPUT TRIM - LEVEL AFTER THE BUSS, -18 TO +18 DB" },
            { "d", "Dry/Wet", 1.f, "DRY/WET - BLEND WITH THE UNCOLOURED SIGNAL" } },
        std::vector<Preset> {
            { "DARK GLUE", { { "a", 0.f }, { "b", .6f }, { "trim", -3.5f } } },
            { "LUSH BUSS", { { "a", 2.f }, { "b", .6f }, { "trim", -5.5f } } },
            { "PUNCH BUSS", { { "a", 5.f }, { "b", .65f }, { "trim", -6.0f } } },
            { "STEEL EDGE", { { "a", 6.f }, { "b", .6f }, { "trim", -1.0f } } },
            { "TUBE BUSS", { { "a", 7.f }, { "b", .7f }, { "trim", -7.0f } } } });
}

// ============================================================ DISTORTION
std::unique_ptr<Module> makeTube2()
{
    return std::make_unique<AwModule<AwTube2>> ("Tube2",
        "AIRWINDOWS TUBE2 - A TUBE STAGE: ROUND, EVEN SATURATION THAT STAYS MUSICAL",
        std::vector<AwParam> {
            { "b", "Tube", 0.5f, "TUBE - HOW MUCH TUBE CHARACTER. LOW = SUBTLE WARMTH, HIGH = THICK AND COMPRESSED" },
            { "a", "Input", 0.5f, "INPUT - LEVEL INTO THE TUBE. MORE = MORE SATURATION" } },
        std::vector<Preset> {
            { "WARM",       { { "b", .3f } } },
            { "THICK", { { "b", .7f }, { "a", .6f }, { "trim", -3.5f } } },
            { "COOKED", { { "b", 1.f }, { "a", .8f }, { "trim", -7.0f } } },
            { "CLEAN BOOST", { { "b", .1f }, { "a", .7f }, { "trim", -3.0f } } } });
}

std::unique_ptr<Module> makeMackity()
{
    return std::make_unique<AwModule<AwMackity>> ("Mackity",
        "AIRWINDOWS MACKITY - THE OVERDRIVE OF A CHEAP MIXER CHANNEL PUSHED TOO HARD",
        std::vector<AwParam> {
            { "a", "In Trim", 0.1f, "IN TRIM - HOW HARD YOU PUSH THE MIXER. LOW = BITE, HIGH = GRITTY OVERDRIVE" },
            { "b", "Out Pad", 1.f, "OUT PAD - TURNS THE LEVEL BACK DOWN AFTER THE DIRT" } },
        std::vector<Preset> {
            { "EDGE", { { "a", .15f }, { "trim", -6.5f } } },
            { "GRIT", { { "a", .35f }, { "b", .8f }, { "trim", -12.0f } } },
            { "SCREAMER", { { "a", .7f }, { "b", .6f }, { "trim", -12.0f } } },
            { "BLOWN", { { "a", 1.f }, { "b", .5f }, { "trim", -12.0f } } } });
}

std::unique_ptr<Module> makeDistortion()
{
    return std::make_unique<AwModule<AwDistortion>> ("Distortion",
        "AIRWINDOWS DISTORTION - FIVE KINDS OF CLIPPING IN ONE. PICK A MODE, THEN DIAL THE INPUT",
        std::vector<AwParam> {
            { "a", "Input", 0.5f, "INPUT - GAIN INTO THE CLIPPER, -12 TO +12 DB. THIS IS YOUR DRIVE KNOB" },
            { "b", "Mode", 0.f, "MODE - DENSITY = FAT, DRIVE = CLASSIC, SPIRAL = SMOOTH, MOJO = LOUD AND ROUND, DYNO = BRIGHT AND SPIKY", "DENSITY|DRIVE|SPIRAL|MOJO|DYNO" },
            { "c", "Output", 0.5f, "OUTPUT - LEVEL AFTER, -12 TO +12 DB" },
            { "d", "Dry/Wet", 1.f, "DRY/WET - BLEND WITH THE CLEAN SIGNAL (PARALLEL DISTORTION)" } },
        std::vector<Preset> {
            { "FAT", { { "b", 0.f }, { "a", .75f }, { "trim", -5.5f } } },
            { "CLASSIC", { { "b", 1.f }, { "a", .8f }, { "trim", -9.5f } } },
            { "SMOOTH", { { "b", 2.f }, { "a", .8f }, { "trim", -7.0f } } },
            { "MOJO", { { "b", 3.f }, { "a", .7f }, { "trim", -7.5f } } },
            { "SPIKY", { { "b", 4.f }, { "a", .75f }, { "trim", -6.5f } } },
            { "PARALLEL", { { "b", 1.f }, { "a", 1.f }, { "d", .4f }, { "trim", -8.0f } } } });
}

std::unique_ptr<Module> makeCabs()
{
    return std::make_unique<AwModule<AwCabs>> ("Cabs",
        "AIRWINDOWS CABS - GUITAR AND BASS SPEAKER CABINETS. PUT IT AFTER A DISTORTION",
        std::vector<AwParam> {
            { "b", "Intense", 0.66f, "INTENSE - HOW STRONGLY THE CABINET SHAPES THE SOUND" },
            { "a", "Cab Type", 0.f, "CAB TYPE - HP STACK, VINTAGE, BOUTIQUE, LARGE COMBO, SMALL COMBO, BASS AMP", "HP STACK|VINTAGE|BOUTIQUE|LARGE C|SMALL C|BASS AMP" },
            { "c", "Room Loud", 0.33f, "ROOM LOUD - HOW LOUD THE AMP IS PLAYED: MORE = SPEAKER BREAKUP" },
            { "d", "Cab Size", 0.66f, "CAB SIZE - SMALLER = BOXIER, BIGGER = DEEPER" },
            { "e", "Off Axis", 0.33f, "OFF AXIS - MIC POSITION: 0 = STRAIGHT ON (BRIGHT), UP = FROM THE SIDE (DARKER)" },
            { "f", "Output", 0.5f, "OUTPUT - LEVEL AFTER THE CABINET" } },
        std::vector<Preset> {
            { "STACK", { { "a", 0.f }, { "trim", 12.0f } } },
            { "VINTAGE", { { "a", 1.f }, { "trim", 11.0f } } },
            { "BOUTIQUE", { { "a", 2.f }, { "e", .2f }, { "trim", 12.0f } } },
            { "SMALL BOX", { { "a", 4.f }, { "d", .4f }, { "trim", 11.0f } } },
            { "BASS CAB", { { "a", 5.f }, { "d", .8f }, { "trim", 9.0f } } } });
}

// ============================================================ FX
std::unique_ptr<Module> makeChorusEnsemble()
{
    return std::make_unique<AwModule<AwChorusEnsemble>> ("Ensemble",
        "AIRWINDOWS CHORUSENSEMBLE - SEVERAL CHORUS VOICES AT ONCE, LIKE A STRING MACHINE",
        std::vector<AwParam> {
            { "b", "Range", 0.5f, "RANGE - HOW FAR THE VOICES DRIFT APART. MORE = WIDER AND MORE SEASICK" },
            { "a", "Speed", 0.5f, "SPEED - HOW FAST THE VOICES MOVE" },
            { "c", "Dry/Wet", 0.8f, "DRY/WET - BLEND OF ORIGINAL AND ENSEMBLE" } },
        std::vector<Preset> {
            { "STRING MACHINE", { { "a", .4f }, { "b", .5f }, { "trim", 7.5f } } },
            { "SUBTLE", { { "a", .3f }, { "b", .2f }, { "c", .5f }, { "trim", 1.5f } } },
            { "WIDE", { { "a", .5f }, { "b", .8f }, { "trim", 7.0f } } },
            { "SEASICK", { { "a", .8f }, { "b", 1.f }, { "trim", 7.0f } } } });
}

std::unique_ptr<Module> makeVibrato()
{
    return std::make_unique<AwModule<AwVibrato>> ("Vibrato",
        "AIRWINDOWS VIBRATO - PITCH WOBBLE, WITH A SECOND LFO THAT MODULATES THE FIRST",
        std::vector<AwParam> {
            { "b", "Depth", 0.f, "DEPTH - HOW FAR THE PITCH BENDS. START HERE, 0 = NOTHING" },
            { "a", "Speed", 0.3f, "SPEED - VIBRATO RATE" },
            { "d", "FM Depth", 0.f, "FM DEPTH - HOW MUCH THE SECOND LFO WOBBLES THE SPEED (MAKES IT IRREGULAR)" },
            { "c", "FM Speed", 0.4f, "FM SPEED - RATE OF THAT SECOND LFO" },
            { "e", "Inv/Wet", 1.f, "INV/WET - 1 = VIBRATO, 0.5 = DRY, 0 = INVERTED: MIXED WITH DRY THAT GIVES CHORUS AND FLANGE" } },
        std::vector<Preset> {
            { "SINGER",     { { "a", .35f }, { "b", .15f } } },
            { "TAPE WARP",  { { "a", .15f }, { "b", .25f }, { "d", .3f }, { "c", .2f } } },
            { "CHORUS",     { { "a", .3f }, { "b", .2f }, { "e", .75f } } },
            { "SEASICK",    { { "a", .5f }, { "b", .45f }, { "d", .6f }, { "c", .6f } } } });
}

std::unique_ptr<Module> makeMelt()
{
    return std::make_unique<AwModule<AwMelt>> ("Melt",
        "AIRWINDOWS MELT - A WOBBLY, SMEARED DELAY CLOUD. LOFI AMBIENCE",
        std::vector<AwParam> {
            { "a", "Depth", 0.25f, "DEPTH - HOW MUCH THE SOUND SMEARS AND MELTS" },
            { "b", "Range", 0.75f, "RANGE - HOW LONG THE CLOUD STRETCHES" },
            { "c", "Output", 1.f, "OUTPUT - LEVEL OF THE EFFECT" },
            { "d", "Dry/Wet", 1.f, "DRY/WET - BLEND WITH THE CLEAN SIGNAL" } },
        std::vector<Preset> {
            { "SOFT MELT", { { "a", .25f }, { "d", .5f }, { "trim", 2.0f } } },
            { "PUDDLE", { { "a", .6f }, { "b", .9f }, { "d", .7f }, { "trim", 1.5f } } },
            { "SHORT SMEAR", { { "a", .4f }, { "b", .3f }, { "d", .5f }, { "trim", 2.5f } } },
            { "FULL MELT", { { "a", .8f }, { "b", 1.f } } } });
}

std::unique_ptr<Module> makeMatrixVerb()
{
    return std::make_unique<AwModule<AwMatrixVerb>> ("MatrixVerb",
        "AIRWINDOWS MATRIXVERB - A CLASSIC DIGITAL HALL WITH SIZE, FLAVOUR AND SHIMMERING VIBRATO",
        std::vector<AwParam> {
            { "e", "Room Size", 0.5f, "ROOM SIZE - FROM SMALL ROOM TO HUGE HALL" },
            { "a", "Filter", 1.f, "FILTER - TONE OF THE INPUT INTO THE REVERB. LOWER = DARKER" },
            { "b", "Damping", 0.f, "DAMPING - HOW FAST THE HIGHS DIE OUT IN THE TAIL" },
            { "c", "Speed", 0.f, "SPEED - SPEED OF THE MOVEMENT IN THE TAIL" },
            { "d", "Vibrato", 0.f, "VIBRATO - AMOUNT OF PITCH MOVEMENT IN THE TAIL (CHORUSY)" },
            { "f", "Flavor", 0.5f, "FLAVOR - CHARACTER OF THE REFLECTIONS, FROM SMOOTH TO METALLIC" },
            { "g", "Dry/Wet", 0.35f, "DRY/WET - BLEND OF DRY AND REVERB" } },
        std::vector<Preset> {
            { "ROOM", { { "e", .2f }, { "b", .4f }, { "g", .25f }, { "trim", 1.5f } } },
            { "HALL",       { { "e", .6f }, { "b", .2f }, { "g", .35f } } },
            { "DARK PLATE", { { "e", .45f }, { "a", .5f }, { "b", .6f }, { "g", .3f }, { "trim", 2.0f } } },
            { "SHIMMER",    { { "e", .8f }, { "c", .4f }, { "d", .5f }, { "g", .45f } } },
            { "WASH", { { "e", 1.f }, { "c", .2f }, { "d", .3f }, { "g", .8f }, { "trim", -2.5f } } } });
}

std::unique_ptr<Module> makeTapeDelay2()
{
    return std::make_unique<AwModule<AwTapeDelay2>> ("TapeDelay",
        "AIRWINDOWS TAPEDELAY2 - A TAPE ECHO WITH A RESONANT FILTER IN THE FEEDBACK",
        std::vector<AwParam> {
            { "a", "Time", 1.f, "TIME - DELAY TIME (FREE, NOT SYNCED). LOWER = SHORTER" },
            { "b", "Regen", 0.f, "REGEN - FEEDBACK: HOW MANY REPEATS. HIGH = RUNS AWAY" },
            { "c", "Freq", 0.5f, "FREQ - FILTER IN THE REPEATS. LOW = DARK DUB ECHO, HIGH = BRIGHT" },
            { "d", "Reso", 0.f, "RESO - RESONANCE OF THAT FILTER: MAKES THE REPEATS SING" },
            { "e", "Flutter", 0.f, "FLUTTER - TAPE WOBBLE ON THE REPEATS" },
            { "f", "Dry/Wet", 1.f, "DRY/WET - BLEND OF DRY AND ECHO" } },
        std::vector<Preset> {
            { "SLAP", { { "a", .25f }, { "b", .1f }, { "f", .35f }, { "trim", -1.5f } } },
            { "DUB", { { "a", .7f }, { "b", .6f }, { "c", .3f }, { "d", .3f }, { "f", .4f }, { "trim", -1.5f } } },
            { "WARBLE", { { "a", .5f }, { "b", .45f }, { "e", .6f }, { "f", .4f }, { "trim", -1.5f } } },
            { "SINGING",    { { "a", .6f }, { "b", .55f }, { "c", .6f }, { "d", .8f }, { "f", .35f } } },
            { "RUNAWAY", { { "a", .8f }, { "b", .85f }, { "c", .4f }, { "f", .45f }, { "trim", -3.5f } } } });
}

std::unique_ptr<Module> makeAir()
{
    return std::make_unique<AwModule<AwAir>> ("Air",
        "AIRWINDOWS AIR - TOP-END EQ AT 22K, 15K AND 11K. ADDS OR REMOVES SPARKLE WITHOUT HARSHNESS",
        std::vector<AwParam> {
            { "a", "22K", 0.5f, "22K - THE VERY TOP (AIR). MIDDLE = 0, UP = MORE, DOWN = LESS" },
            { "b", "15K", 0.5f, "15K - SHIMMER. MIDDLE = 0" },
            { "c", "11K", 0.5f, "11K - PRESENCE AND SIBILANCE. MIDDLE = 0" },
            { "d", "Q", 0.f, "Q - HOW NARROW THE BANDS ARE" },
            { "e", "Output", 1.f, "OUTPUT - LEVEL AFTER THE EQ" },
            { "f", "Dry/Wet", 1.f, "DRY/WET - BLEND WITH THE ORIGINAL" } },
        std::vector<Preset> {
            { "OPEN UP",   { { "a", .7f }, { "b", .6f } } },
            { "SPARKLE",   { { "a", .8f }, { "b", .75f }, { "c", .6f } } },
            { "TAME TOP",  { { "a", .35f }, { "b", .35f }, { "c", .3f } } },
            { "DE-HARSH",  { { "c", .2f }, { "d", .5f } } } });
}

// ============================================================ ROUND 3 (v0.13)
std::unique_ptr<Module> makeRighteous()
{
    return std::make_unique<AwModule<AwRighteous4>> ("Righteous",
        "AIRWINDOWS RIGHTEOUS4 - MIX-BUS SATURATION THAT ALSO LEVELS YOUR MIX TOWARDS A TARGET LOUDNESS",
        std::vector<AwParam> {
            { "a", "Target", 0.f, "TARGET - HOW LOUD IT PUSHES THE MIX, -28 TO -4 DB. HIGHER = LOUDER AND DENSER" } },
        std::vector<Preset> {
            { "GENTLE",  { { "a", .2f } } },
            { "MEDIUM",  { { "a", .5f } } },
            { "HOT",     { { "a", .8f } } },
            { "SLAMMED", { { "a", 1.f } } } });
}

std::unique_ptr<Module> makeDesk()
{
    return std::make_unique<AwModule<AwDesk4>> ("Desk",
        "AIRWINDOWS DESK4 - AN OLD MIXING DESK DRIVEN HARD: THICK MIDS, TIRED HIGHS, SAGGING POWER",
        std::vector<AwParam> {
            { "a", "Overdrive", 0.27f, "OVERDRIVE - HOW HARD THE DESK IS PUSHED" },
            { "b", "Hi Choke", 0.18f, "HI CHOKE - HOW MUCH THE HIGHS GET SQUEEZED WHEN IT IS LOUD" },
            { "c", "Power Sag", 0.26f, "POWER SAG - THE SUPPLY SAGS ON LOUD PARTS: SOFTER, BREATHING" },
            { "d", "Frequency", 0.54f, "FREQUENCY - WHERE THE CHOKE STARTS" },
            { "e", "Output", 0.84f, "OUTPUT - LEVEL AFTER" },
            { "f", "Dry/Wet", 1.f, "DRY/WET - BLEND WITH THE CLEAN SIGNAL" } },
        std::vector<Preset> {
            { "WARM DESK",  { { "a", .27f } } },
            { "PUSHED", { { "a", .5f }, { "c", .4f }, { "trim", -1.5f } } },
            { "CHOKED", { { "a", .6f }, { "b", .6f }, { "trim", -8.0f } } },
            { "TIRED TAPE", { { "a", .4f }, { "b", .4f }, { "c", .6f }, { "d", .35f }, { "trim", -1.5f } } } });
}

std::unique_ptr<Module> makeCoils()
{
    return std::make_unique<AwModule<AwCoils2>> ("Coils",
        "AIRWINDOWS COILS2 - A TRANSFORMER: IRON THAT THICKENS THE LOWS AND ROUNDS THE EDGES",
        std::vector<AwParam> {
            { "a", "Saturate", 0.f, "SATURATE - HOW HARD THE IRON SATURATES" },
            { "b", "Cheapness", 0.f, "CHEAPNESS - A SMALLER, CHEAPER TRANSFORMER: LESS BASS, MORE MID GRIT" },
            { "c", "Dry/Wet", 1.f, "DRY/WET - BLEND WITH THE CLEAN SIGNAL" } },
        std::vector<Preset> {
            { "IRON",       { { "a", .4f } } },
            { "THICK",      { { "a", .7f } } },
            { "CHEAP BOX",  { { "a", .5f }, { "b", .6f } } },
            { "TINY",       { { "a", .3f }, { "b", 1.f } } } });
}

std::unique_ptr<Module> makeInterstage()
{
    return std::make_unique<AwModule<AwInterstage>> ("Interstage",
        "AIRWINDOWS INTERSTAGE - THE SOUND OF SIGNAL PASSING BETWEEN ANALOG STAGES. NO KNOBS: JUST PUT IT ON",
        std::vector<AwParam> {},
        std::vector<Preset> { { "ON", {} } });
}

std::unique_ptr<Module> makeHuge()
{
    return std::make_unique<AwModule<AwHuge>> ("Huge",
        "AIRWINDOWS HUGE - BIG, LOUD SATURATION THAT STACKS HARMONICS. NASTY ADDS THE UGLY ONES",
        std::vector<AwParam> {
            { "a", "Huge", 0.2f, "HUGE - HOW MUCH. FROM FATTER TO ENORMOUS" },
            { "b", "Nasty", 0.2f, "NASTY - ADDS ODD, AGGRESSIVE HARMONICS" } },
        std::vector<Preset> {
            { "FAT", { { "a", .3f }, { "b", 0.f }, { "trim", -6.5f } } },
            { "BIG", { { "a", .6f }, { "b", .2f }, { "trim", -11.0f } } },
            { "NASTY", { { "a", .5f }, { "b", .8f }, { "trim", -10.5f } } },
            { "ENORMOUS", { { "a", 1.f }, { "b", .4f }, { "trim", -12.0f } } } });
}

std::unique_ptr<Module> makeGringer()
{
    return std::make_unique<AwModule<AwGringer>> ("Gringer",
        "AIRWINDOWS GRINGER - FULL-WAVE RECTIFIER: ADDS AN OCTAVE-UP FUZZ. NO KNOBS, USE TRIM AND A DRY BLEND ELSEWHERE",
        std::vector<AwParam> {},
        std::vector<Preset> { { "OCTAVE FUZZ", {} } });
}

std::unique_ptr<Module> makeChamber()
{
    return std::make_unique<AwModule<AwChamber>> ("Chamber",
        "AIRWINDOWS CHAMBER - A REVERB CHAMBER: A REAL ROOM WITH HARD WALLS, DENSE AND NATURAL",
        std::vector<AwParam> {
            { "b", "Longness", 0.35f, "LONGNESS - HOW LONG IT RINGS" },
            { "a", "Bigness", 0.35f, "BIGNESS - HOW BIG THE ROOM IS" },
            { "c", "Liteness", 0.35f, "LITENESS - HOW EARLY AND LIGHT THE FIRST REFLECTIONS ARE" },
            { "d", "Darkness", 0.35f, "DARKNESS - HOW MUCH THE WALLS SOAK UP THE HIGHS" },
            { "e", "Wetness", 0.35f, "WETNESS - HOW MUCH REVERB" } },
        std::vector<Preset> {
            { "STUDIO ROOM", { { "a", .3f }, { "b", .3f }, { "e", .25f } } },
            { "STONE ROOM", { { "a", .5f }, { "b", .55f }, { "d", .2f }, { "e", .3f }, { "trim", -3.5f } } },
            { "DARK CHAMBER", { { "a", .6f }, { "b", .6f }, { "d", .7f }, { "e", .35f }, { "trim", -4.0f } } },
            { "BIG HALL", { { "a", .9f }, { "b", .8f }, { "e", .4f }, { "trim", -4.0f } } } });
}

std::unique_ptr<Module> makeVerbity()
{
    return std::make_unique<AwModule<AwVerbity>> ("Verbity",
        "AIRWINDOWS VERBITY - A SMOOTH, MUSICAL ALL-ROUND REVERB. GOOD FIRST CHOICE",
        std::vector<AwParam> {
            { "a", "Bigness", 0.25f, "BIGNESS - SIZE OF THE SPACE" },
            { "b", "Longness", 0.f, "LONGNESS - HOW LONG IT RINGS" },
            { "c", "Darkness", 0.25f, "DARKNESS - HOW DARK THE TAIL IS" },
            { "d", "Wetness", 0.25f, "WETNESS - HOW MUCH REVERB" } },
        std::vector<Preset> {
            { "SMALL", { { "a", .2f }, { "b", .1f }, { "d", .2f }, { "trim", -1.0f } } },
            { "MEDIUM", { { "a", .5f }, { "b", .4f }, { "d", .3f }, { "trim", -2.0f } } },
            { "LARGE", { { "a", .8f }, { "b", .7f }, { "d", .35f }, { "trim", -3.0f } } },
            { "DARK", { { "a", .6f }, { "b", .6f }, { "c", .7f }, { "d", .35f }, { "trim", -2.5f } } },
            { "RETURN 100 WET", { { "a", .6f }, { "b", .5f }, { "c", .3f }, { "d", 1.f } } } });
}

std::unique_ptr<Module> makeDeEss()
{
    return std::make_unique<AwModule<AwDeEss>> ("DeEss",
        "AIRWINDOWS DEESS - TAKES THE SHARP S AND T SOUNDS OUT OF A VOICE WITHOUT DULLING IT",
        std::vector<AwParam> {
            { "a", "Intense", 0.f, "INTENSE - HOW STRONGLY IT GRABS THE ESSES. START AROUND THE MIDDLE" },
            { "b", "Max DS", 0.5f, "MAX DS - THE MOST IT MAY TURN AN S DOWN, -48 TO 0 DB" },
            { "c", "Freq", 0.5f, "FREQ - WHERE THE ESSES ARE. LOWER FOR DEEP VOICES" } },
        std::vector<Preset> {
            { "LIGHT",     { { "a", .3f } } },
            { "VOCAL",     { { "a", .5f } } },
            { "STRONG",    { { "a", .8f }, { "b", .3f } } },
            { "DEEP VOICE",{ { "a", .5f }, { "c", .3f } } } });
}

std::unique_ptr<Module> makeFlutter()
{
    return std::make_unique<AwModule<AwFlutter>> ("Flutter",
        "AIRWINDOWS FLUTTER - THE FAST WOBBLE OF A TAPE MACHINE. ONE KNOB",
        std::vector<AwParam> {
            { "a", "Flutter", 0.f, "FLUTTER - HOW MUCH THE PITCH WOBBLES. A LITTLE = OLD TAPE, A LOT = BROKEN" } },
        std::vector<Preset> {
            { "OLD TAPE", { { "a", .3f } } },
            { "WORN",     { { "a", .6f } } },
            { "BROKEN",   { { "a", 1.f } } } });
}

std::unique_ptr<Module> makeStereoChorus()
{
    return std::make_unique<AwModule<AwStereoChorus>> ("Chorus",
        "AIRWINDOWS STEREOCHORUS - A CLEAN, WIDE STEREO CHORUS",
        std::vector<AwParam> {
            { "b", "Depth", 0.f, "DEPTH - HOW STRONG THE CHORUS IS. START HERE" },
            { "a", "Speed", 0.f, "SPEED - HOW FAST IT MOVES" } },
        std::vector<Preset> {
            { "SOFT",   { { "a", .2f }, { "b", .3f } } },
            { "LUSH",   { { "a", .35f }, { "b", .6f } } },
            { "FAST",   { { "a", .8f }, { "b", .3f } } },
            { "DEEP",   { { "a", .15f }, { "b", 1.f } } } });
}

std::unique_ptr<Module> makePurestEcho()
{
    return std::make_unique<AwModule<AwPurestEcho>> ("Taps",
        "AIRWINDOWS PURESTECHO - FOUR CLEAN ECHO TAPS WITHOUT FEEDBACK. TAPS 1-4 SET HOW LOUD EACH ONE IS",
        std::vector<AwParam> {
            { "a", "Time", 1.f, "TIME - LENGTH OF THE WHOLE ECHO PATTERN. TAPS SIT AT 1/4, 2/4, 3/4 AND 4/4 OF IT" },
            { "b", "Tap 1", 1.f, "TAP 1 - LEVEL OF THE FIRST ECHO" },
            { "c", "Tap 2", 0.f, "TAP 2 - LEVEL OF THE SECOND ECHO" },
            { "d", "Tap 3", 0.f, "TAP 3 - LEVEL OF THE THIRD ECHO" },
            { "e", "Tap 4", 0.f, "TAP 4 - LEVEL OF THE FOURTH ECHO" } },
        std::vector<Preset> {
            { "SLAP", { { "a", .2f }, { "b", .5f }, { "trim", 3.5f } } },
            { "FADING 4", { { "a", .7f }, { "b", .5f }, { "c", .35f }, { "d", .22f }, { "e", .12f }, { "trim", 5.5f } } },
            { "OFFBEAT", { { "a", .6f }, { "b", 0.f }, { "c", .5f }, { "e", .3f }, { "trim", 3.5f } } },
            { "LONG LAST", { { "a", 1.f }, { "b", 0.f }, { "e", .5f }, { "trim", 2.5f } } } });
}
} // namespace detec
