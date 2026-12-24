#include "ModEngine.h"

namespace detec
{
using namespace juce;

static const double rateBeats[] = { 16.0, 8.0, 4.0, 2.0, 1.0, 0.5, 0.25, 0.125, 2.0 / 3.0, 1.0 / 3.0, 1.0 / 6.0 };

const StringArray& ModEngine::sourceTypes() { static StringArray s { "LFO", "Follow", "Random", "Steps" }; return s; }
const StringArray& ModEngine::rates() { static StringArray s { "4/1", "2/1", "1/1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/4T", "1/8T", "1/16T" }; return s; }

void ModEngine::addParams (AudioProcessorValueTreeState::ParameterLayout& l)
{
    for (int m = 0; m < numMods; ++m)
    {
        const auto pre = "m" + String (m + 1) + "_";
        const auto nm = "Mod " + String (m + 1) + " ";
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { pre + "type", 1 }, nm + "Type", sourceTypes(), m == 1 ? 1 : (m == 2 ? 2 : (m == 3 ? 3 : 0))));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { pre + "rate", 1 }, nm + "Rate", rates(), 4));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { pre + "shape", 1 }, nm + "Shape", StringArray { "Sine", "Tri", "Saw", "Square" }, 0));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { pre + "smooth", 1 }, nm + "Smooth", NormalisableRange<float> (0.f, 1.f), 0.1f));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { pre + "uni", 1 }, nm + "Unipolar", false));
    }
    for (int r = 0; r < numRoutes; ++r)
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "r" + String (r + 1) + "_amt", 1 }, "Mod Cable " + String (r + 1) + " Amount",
                                                      NormalisableRange<float> (-1.f, 1.f), 0.5f));
}

float ModEngine::compute (int m, double ppq, float level, int n)
{
    const auto pre = "m" + String (m + 1) + "_";
    const int type = (int) state.getRawParameterValue (pre + "type")->load();
    const int shape = (int) state.getRawParameterValue (pre + "shape")->load();
    const double beats = rateBeats[jlimit (0, 10, (int) state.getRawParameterValue (pre + "rate")->load())];
    const double ph = ppq / beats, x = ph - std::floor (ph);
    float v = 0.f;
    switch (type)
    {
        case 1:
        {   // FOLLOW: how loud the input is right now (0..1)
            const float a = std::exp (-(float) n / (0.008f * (float) sr)), r = std::exp (-(float) n / (0.2f * (float) sr));
            const float in = jmin (1.f, level * 3.f);
            env[(size_t) m] = in > env[(size_t) m] ? in + a * (env[(size_t) m] - in) : in + r * (env[(size_t) m] - in);
            v = env[(size_t) m] * 2.f - 1.f;
            break;
        }
        case 2:
        {   // RANDOM: a new random value on every step of RATE
            const auto s = (long long) std::floor (ph);
            if (s != stepIdx[(size_t) m]) { stepIdx[(size_t) m] = s; target[(size_t) m] = rng.nextFloat() * 2.f - 1.f; }
            v = target[(size_t) m];
            break;
        }
        case 3:
        {   // STEPS: a fixed 8-step pattern per mod (seeded), one step per RATE
            static const float pat[4][8] = { { 1, -.5f, .3f, -1, .8f, -.2f, .5f, -.8f }, { -1, -.3f, .4f, 1, .2f, -.6f, .9f, -.1f },
                                             { .2f, .9f, -.4f, -.9f, .6f, -.7f, 1, -.3f }, { -.6f, .4f, 1, -.2f, -1, .7f, .1f, -.5f } };
            v = pat[m][(int) ((long long) std::floor (ph) % 8 + 8) % 8];
            break;
        }
        default:
        {   // LFO
            switch (shape)
            {
                case 0: v = (float) std::sin (x * MathConstants<double>::twoPi); break;
                case 1: v = (float) (x < .5 ? x * 4 - 1 : 3 - x * 4); break;
                case 2: v = (float) (1 - x * 2); break;
                default: v = x < .5 ? 1.f : -1.f; break;
            }
        }
    }
    if (state.getRawParameterValue (pre + "uni")->load() > 0.5f) v = 0.5f * (v + 1.f);   // 0..1 instead of -1..1
    // SMOOTH: glide (per block)
    const float sm = state.getRawParameterValue (pre + "smooth")->load();
    const float coef = sm <= 0.001f ? 1.f : 1.f - std::exp (-(float) n / (sm * sm * 0.5f * (float) sr + 1.f));
    smoothOut[(size_t) m] += (v - smoothOut[(size_t) m]) * coef;
    return smoothOut[(size_t) m];
}

void ModEngine::process (int n, const TimeInfo& t, float level)
{
    const double ppq = t.playing ? t.ppq : freePpq;
    if (! t.playing) freePpq += t.bpm / 60.0 / sr * n;
    float mv[numMods];
    for (int m = 0; m < numMods; ++m) { mv[m] = compute (m, ppq, level, n); value[(size_t) m] = mv[m]; }
    for (int r = 0; r < numRoutes; ++r)
    {
        const auto& rt = routes[(size_t) r];
        const int src = rt.src.load();
        if (src < 0) continue;
        if (auto* mod = lookup (rt.slot.load(), rt.type.load()))
            mod->addMod (rt.key.load(), mv[src] * state.getRawParameterValue ("r" + String (r + 1) + "_amt")->load() * 0.5f);
    }
}

int ModEngine::addRoute (int src, const String& paramId)
{
    const auto tgt = resolve (paramId);
    if (tgt.slot < 0 || tgt.key < 0) return -1;
    for (int r = 0; r < numRoutes; ++r)   // same source onto same knob: reuse the cable
        if (routes[(size_t) r].src.load() == src && ids[(size_t) r] == paramId) return r;
    for (int r = 0; r < numRoutes; ++r)
        if (routes[(size_t) r].src.load() < 0)
        {
            auto& rt = routes[(size_t) r];
            rt.slot = tgt.slot; rt.type = tgt.type; rt.key = tgt.key;
            ids[(size_t) r] = paramId;
            rt.src = src;
            return r;
        }
    return -1;
}

void ModEngine::removeRoute (int r) { routes[(size_t) r].src = -1; ids[(size_t) r].clear(); }
void ModEngine::clearRoutes() { for (int r = 0; r < numRoutes; ++r) removeRoute (r); }

void ModEngine::renameRoutes (const std::function<String (const String&)>& rename)
{
    for (int r = 0; r < numRoutes; ++r)
    {
        if (! routeActive (r)) continue;
        const auto id = rename (ids[(size_t) r]);
        if (id.isEmpty() || id == ids[(size_t) r]) continue;
        const auto tgt = resolve (id);
        if (tgt.slot < 0) continue;
        auto& rt = routes[(size_t) r];
        const int src = rt.src.load();
        rt.src = -1;                     // audio thread skips it while we rewrite
        rt.slot = tgt.slot; rt.type = tgt.type; rt.key = tgt.key;
        ids[(size_t) r] = id;
        rt.src = src;
    }
}

String ModEngine::routeLabel (int r) const
{
    if (! routeActive (r)) return {};
    // "n3_filter_cutoff" -> "M1 > N3 FILTER CUTOFF"
    // "n3_galactic_b" -> "M1 > N3 GALACTIC BRIGHTNESS" (readable name from the parameter itself)
    const auto& id = ids[(size_t) r];
    String what = id.fromFirstOccurrenceOf ("_", false, false).replace ("_", " ");
    if (auto* prm = (names != nullptr ? names : &state)->getParameter (id)) what = prm->getName (64).fromFirstOccurrenceOf (" ", false, false);
    return "M" + String (routeSource (r) + 1) + " > " + id.upToFirstOccurrenceOf ("_", false, false).toUpperCase() + " " + what.toUpperCase();
}

float ModEngine::liveOffset (const String& pid) const
{
    float sum = 0.f; bool any = false;
    for (int r = 0; r < numRoutes; ++r)
        if (routeActive (r) && ids[(size_t) r] == pid)
        {
            any = true;
            sum += value[(size_t) routeSource (r)].load() * state.getRawParameterValue ("r" + String (r + 1) + "_amt")->load() * 0.5f;
        }
    return any ? sum : std::numeric_limits<float>::quiet_NaN();
}

void ModEngine::save (ValueTree& parent) const
{
    ValueTree mt ("mods");
    for (int r = 0; r < numRoutes; ++r)
        if (routeActive (r))
        {
            ValueTree rv ("cable");
            rv.setProperty ("slot", r, nullptr);
            rv.setProperty ("src", routeSource (r), nullptr);
            rv.setProperty ("param", ids[(size_t) r], nullptr);
            mt.appendChild (rv, nullptr);
        }
    parent.removeChild (parent.getChildWithName ("mods"), nullptr);
    parent.appendChild (mt, nullptr);
}

void ModEngine::load (const ValueTree& parent)
{
    clearRoutes();
    auto mt = parent.getChildWithName ("mods");
    for (const auto& rv : mt)
    {
        const int want = rv.getProperty ("slot");
        const auto tgt = resolve (rv.getProperty ("param").toString());
        if (want < 0 || want >= numRoutes || tgt.key < 0) continue;
        auto& rt = routes[(size_t) want];
        rt.slot = tgt.slot; rt.type = tgt.type; rt.key = tgt.key;
        ids[(size_t) want] = rv.getProperty ("param").toString();
        rt.src = (int) rv.getProperty ("src");
    }
}
} // namespace detec
