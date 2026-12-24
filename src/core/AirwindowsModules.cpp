#include "AirwindowsModules.h"

namespace detec
{
using namespace awfx;

// each engine names its parameters A, B, C ... in order
template <> void AwModule<AwCapacitor2>::apply() { engine->A = p ("a"); engine->B = p ("b"); engine->C = p ("c"); engine->D = p ("d"); }
template <> void AwModule<AwPressure4>::apply()  { engine->A = p ("a"); engine->B = p ("b"); engine->C = p ("c"); engine->D = p ("d"); }
template <> void AwModule<AwPoint>::apply()      { engine->A = p ("a"); engine->B = p ("b"); engine->C = p ("c"); }
template <> void AwModule<AwGalactic>::apply()   { engine->A = p ("a"); engine->B = p ("b"); engine->C = p ("c"); engine->D = p ("d"); engine->E = p ("e"); }
template <> void AwModule<AwToTape6>::apply()    { engine->A = p ("a"); engine->B = p ("b"); engine->C = p ("c"); engine->D = p ("d"); engine->E = p ("e"); engine->F = p ("f"); }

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
            { "WARM TOP",   { { "a", .6f }, { "b", 0.f }, { "c", .3f }, { "trim", 2.0f } } },
            { "TELEPHONE",  { { "a", .55f }, { "b", .18f }, { "c", .5f }, { "trim", 11.0f } } },
            { "THIN OUT",   { { "a", 1.f }, { "b", .15f }, { "trim", 8.0f } } },
            { "MUFFLED",    { { "a", .3f }, { "b", 0.f }, { "c", .6f }, { "trim", 2.0f } } },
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
            { "GENTLE GLUE",  { { "a", .2f }, { "b", .15f }, { "c", .5f }, { "trim", -1.5f } } },
            { "DRUM SMASH",   { { "a", .7f }, { "b", .6f }, { "c", 1.f }, { "d", .8f }, { "trim", -2.0f } } },
            { "PUMP",         { { "a", .6f }, { "b", .9f }, { "c", 1.f }, { "d", .85f }, { "trim", -3.0f } } },
            { "VOCAL LEVEL",  { { "a", .35f }, { "b", .25f }, { "c", .3f }, { "trim", -2.5f } } },
            { "SQUASHED",     { { "a", 1.f }, { "b", .4f }, { "c", .7f }, { "d", .7f }, { "trim", 2.5f } } } });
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
            { "CLICK",        { { "b", .9f }, { "c", .2f }, { "a", .45f }, { "trim", -1.5f } } },
            { "SUSTAIN",      { { "b", .1f }, { "c", .7f }, { "a", .55f }, { "trim", -1.0f } } } });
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
            { "SPACE PAD",    { { "d", 1.f }, { "a", .3f }, { "b", .4f }, { "c", .6f }, { "e", .45f }, { "trim", 9.5f } } },
            { "DARK ROOM",    { { "d", .35f }, { "a", .7f }, { "b", .25f }, { "c", .3f }, { "e", .25f }, { "trim", 6.0f } } },
            { "ENDLESS",      { { "d", 1.f }, { "a", .05f }, { "b", .5f }, { "c", .8f }, { "e", .8f }, { "trim", 12.0f } } },
            { "BRIGHT HALL",  { { "d", .8f }, { "a", .5f }, { "b", .85f }, { "c", .4f }, { "e", .3f }, { "trim", 6.0f } } },
            { "FULL WET",     { { "d", 1.f }, { "a", .4f }, { "b", .5f }, { "c", .5f }, { "e", 1.f }, { "trim", 7.5f } } } });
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
            { "CLEAN TAPE",   { { "a", .5f }, { "b", .3f }, { "c", .3f }, { "d", .2f }, { "trim", -5.0f } } },
            { "HOT TAPE",     { { "a", .75f }, { "b", .5f }, { "c", .5f }, { "d", .3f }, { "e", .4f }, { "trim", -9.0f } } },
            { "WORN MACHINE", { { "a", .6f }, { "b", .8f }, { "c", .6f }, { "d", .9f }, { "e", .45f }, { "trim", -7.5f } } },
            { "BASS BUMP",    { { "a", .55f }, { "b", .4f }, { "c", 1.f }, { "d", .2f }, { "e", .45f }, { "trim", -8.5f } } } });
}
} // namespace detec
