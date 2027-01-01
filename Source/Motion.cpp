#include "Processor.h"
#include "Theme.h"

namespace vce
{
static constexpr int polyKey = 0, holdKey = 5;           // Fmt::keyMode; 1 and 2 restart the envelopes on every note, 3 and 4 do not

double Motion::seconds (float x) { return 0.003 * std::pow (5000.0, (double) x); }      // 3 ms to 15 s

float Motion::setting (int id) const
{
    const auto& p = proc.param (id);
    return juce::jlimit (0.0f, 1.0f, (float) p.get() / 127.0f + offset[(size_t) id]);
}

// ---------------------------------------------------------------------------------------------------- notes

void Motion::midi (const juce::uint8* d, size_t n)
{
    if (n < 2) return;
    const int type = d[0] & 0xf0, a = d[1] & 127, b = n > 2 ? d[2] & 127 : 0;
    if (type == 0x90 && b > 0) noteOn (a, b);
    else if (type == 0x90 || type == 0x80) noteOff (a, b);
    else if (type == 0xe0) bendValue = (float) ((b << 7 | a) - 8192) / 8192.0f;
    else if (type == 0xd0) pressure = (float) a / 127.0f;
    else if (type == 0xb0)
    {
        cc[(size_t) a] = (juce::uint8) b;
        if (a == 64 && b < 64) releaseUnheld();
        if (a == 123) { down.clear(); for (auto& v : voices) v.gate = false; }
        if (a == 120) { down.clear(); voices.clear(); }
    }
}

void Motion::start (Voice& v, bool envelopes)
{
    if (! envelopes) return;
    v.age = 0; v.rnd = rng.nextFloat() * 2 - 1; v.seed = rng.nextInt (1 << 20);
    v.filter.stage = v.amp.stage = Env::attack;
    const int trig[] { L1Trig, L2Trig, 0 }, mode[] { L1Mode, L2Mode, L3Mode }, once[] { L1Env, L2Env, 0 };
    for (int i = 0; i < 3; ++i)
    {
        const int t = trig[i] ? proc.param (trig[i]).get() : 0;
        const bool single = once[i] && proc.param (once[i]).get() != 0;
        v.phase[i] = t > 0 ? (t - 1) / 126.0 : single ? 0.0 : proc.param (mode[i]).get() ? freePhase[i] : rng.nextDouble();
    }
}

void Motion::noteOn (int note, int vel)
{
    const int mode = proc.param (KeyMode).get();
    const bool legato = ! down.empty();
    down.erase (std::remove (down.begin(), down.end(), note), down.end());
    if (mode == holdKey && down.empty()) for (auto& v : voices) v.gate = false;      // a new chord replaces the held one
    down.push_back (note);

    if (mode == polyKey || mode == holdKey)
    {
        voices.erase (std::remove_if (voices.begin(), voices.end(), [note] (const Voice& v) { return v.note == note; }), voices.end());
        if (voices.size() >= 32) voices.erase (voices.begin());
        voices.emplace_back();
        start (voices.back(), true);
    }
    else
    {
        const bool fresh = voices.empty();
        if (fresh) voices.emplace_back(); else voices.erase (voices.begin(), voices.end() - 1);
        start (voices.back(), fresh || ! legato || mode <= 2);
    }
    auto& v = voices.back();
    v.note = note; v.vel = (float) vel / 127.0f; v.gate = true;
}

void Motion::noteOff (int note, int vel)
{
    down.erase (std::remove (down.begin(), down.end(), note), down.end());
    const int mode = proc.param (KeyMode).get();
    for (auto& v : voices) if (v.note == note) v.offVel = (float) vel / 127.0f;
    if (mode != polyKey && mode != holdKey && ! down.empty() && ! voices.empty()) voices.back().note = down.back();   // back to the key that is still down
    releaseUnheld();
}

void Motion::releaseUnheld()
{
    if (cc[64] >= 64 || proc.param (KeyMode).get() == holdKey) return;
    for (auto& v : voices) if (std::find (down.begin(), down.end(), v.note) == down.end()) v.gate = false;
}

const Motion::Voice* Motion::shown() const
{
    for (auto i = voices.rbegin(); i != voices.rend(); ++i) if (i->gate) return &*i;
    return voices.empty() ? nullptr : &voices.back();
}

// ---------------------------------------------------------------------------------------------------- envelopes and LFOs

void Motion::step (Env& e, int first, bool gate, double dt) const
{
    // attack, decay, sustain, sustain time and release follow each other in the parameter list
    if (! gate && e.stage != Env::idle) e.stage = Env::release;
    const float sus = setting (first + 2);
    auto towards = [&e, dt] (float goal, double time) { e.v = goal + (e.v - goal) * (float) std::exp (-3.0 * dt / time); return std::abs (e.v - goal) < 0.004f; };
    switch (e.stage)
    {
        case Env::attack:  e.v += (float) (dt / seconds (setting (first))); if (e.v >= 1) { e.v = 1; e.stage = Env::decay; } break;
        case Env::decay:   if (towards (sus, seconds (setting (first + 1)))) e.stage = Env::sustain; break;
        case Env::sustain:
        {
            const float t = setting (first + 3) - 64.0f / 127.0f;                    // below the middle it falls, above it rises
            if (std::abs (t) < 0.004f) { towards (sus, 0.02); break; }
            const float d = (float) (dt / seconds (1.0f - juce::jmin (1.0f, 2 * std::abs (t))));
            e.v = juce::jlimit (0.0f, 1.0f, e.v + (t < 0 ? -d : d));
            break;
        }
        case Env::release: if (towards (0, seconds (setting (first + 4)))) { e.v = 0; e.stage = Env::idle; } break;
        case Env::idle: break;
    }
}

double Motion::lfoHz (int i, int note) const
{
    const int rate[] { L1Rate, L2Rate, L3Rate }, clock[] { L1Clk, L2Clk, L3Clk }, key[] { L1Key, L2Key, L3Key };
    if (const auto text = items (Fmt::division)[proc.param (clock[i]).get()]; text.contains ("/"))
    {
        const double wholeNotes = text.upToFirstOccurrenceOf ("/", false, false).getDoubleValue() / text.fromFirstOccurrenceOf ("/", false, false).getDoubleValue();
        return proc.tempo() / 240.0 / wholeNotes;
    }
    return 0.04 * std::pow (2.0, 10.0 * setting (rate[i]) + (note - 60) / 12.0 * setting (key[i]));      // 0.04 to 40 Hz
}

void Motion::advance (double dt)
{
    dt = juce::jlimit (0.0, 0.25, dt);
    // The screen cannot follow fast LFOs: above 7 Hz they are shown slower instead of flickering at random
    for (int i = 0; i < 3; ++i) freePhase[i] = std::fmod (freePhase[i] + dt * juce::jmin (7.0, lfoHz (i, 60)), 4096.0);
    for (auto& v : voices)
    {
        v.age += dt;
        step (v.filter, FA, v.gate, dt); step (v.amp, AA, v.gate, dt);
        for (int i = 0; i < 3; ++i) v.phase[i] += dt * juce::jmin (7.0, lfoHz (i, v.note));
    }
    voices.erase (std::remove_if (voices.begin(), voices.end(), [] (const Voice& v) { return ! v.gate && v.amp.stage == Env::idle; }), voices.end());
    if (voices.empty()) offset.fill (0);
}

float Motion::lfo (const Voice& v, int i) const
{
    const int shape = proc.param (i == 0 ? L1Shape : i == 1 ? L2Shape : L3Shape).get();
    const bool once = i < 2 && proc.param (i == 0 ? L1Env : L2Env).get() != 0;
    const double ph = v.phase[i];
    const float contour = i == 2 ? 0.0f : juce::jlimit (-1.0f, 1.0f, (setting (i == 0 ? L1Sym : L2Sym) * 127.0f - 64.0f) / 63.0f);
    auto step = [&v, i] (int n) { return juce::Random ((juce::int64) v.seed + i * 7919 + (juce::int64) n * 104729).nextFloat() * 2 - 1; };
    float y;
    if (shape == 4 || shape == 5)                        // sample & hold, sample & glide
    {
        const int n = once ? 0 : (int) ph;
        const float t = once ? (float) juce::jmin (1.0, ph) : (float) (ph - n);
        y = shape == 4 ? step (n) : juce::jmap (t * t * (3 - 2 * t), step (n), step (n + 1));
        return once ? (y + 1) / 2 : y;
    }
    if (once)                                            // one cycle per note, starting and ending at zero
    {
        if (ph >= 1) return 0;
        const float lowest = shape == 0 ? 0.75f : shape == 1 ? 1 - juce::jlimit (0.001f, 0.999f, 0.5f + 0.5f * contour) / 2 : 0.0f;
        return (theme::lfoWave (shape, (float) ph + lowest, contour) + 1) / 2;
    }
    y = theme::lfoWave (shape, (float) (ph - std::floor (ph)), contour);
    if (i == 2) if (const float fade = setting (L3Fade); fade > 0) y *= (float) juce::jmin (1.0, v.age / seconds (fade));
    return y;
}

float Motion::value (int s) const
{
    static constexpr int controller[] { 0, 0, 0, 1, 2, 3, 4, 6, 8, 9, 11, 12, 13, 14, 15, 16, 64, 65, 66 };       // Fmt::modSrc, from ModWheel to SostPed
    const auto* v = shown();
    if (v == nullptr) return 0;
    if (s == bend) return bendValue;
    if (s == 2) return pressure;
    if (s > 2 && s < ampEnv) return (float) cc[(size_t) controller[s]] / 127.0f;
    switch (s)
    {
        case ampEnv:          return v->amp.v;
        case filterEnv:       return v->filter.v;
        case lfo1: case lfo2: case lfo3: return juce::jlimit (-1.0f, 1.0f, lfo (*v, s - lfo1));
        case velocity:        return v->vel;
        case releaseVelocity: return v->offVel;
        case keyFollow:       return (float) (v->note - 60) / 64.0f;
        case random:          return v->rnd;
        default:              return 0;
    }
}
}
