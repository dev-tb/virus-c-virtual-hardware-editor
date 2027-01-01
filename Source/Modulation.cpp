#include "Modulation.h"

namespace vce
{
// Same order as Fmt::modDst
static const int targets[] {
    0, PatchVol, ChanVol, Pan, Transpose, Porta, O1Shape, O1PW, O1Wave, O1Semi, O1Key, O2Shape, O2PW, O2Wave, O2Semi, O2Detune, O2FM, O2Env, FMEnv, O2Key,
    OscBal, SubVol, OscVol, NoiseVol, Cut1, Cut2, Res1, Res2, Env1, Env2, Key1, Key2, FiltBal, FA, FD, FS, FST, FR, AA, AD, AS, AST, AR,
    L1Rate, L1Sym, L1Osc1, L1Osc2, L1PW, L1Res, L1Gain, L2Rate, L2Sym, L2ShapeAmt, L2FM, L2Cut1, L2Cut2, L2Pan, L3Rate, L3Amt,
    UniDet, UniPan, UniLfo, ChoMix, ChoRate, ChoDepth, ChoDelay, ChoFb, FxSend, DlyTime, DlyFb, DlyRate, DlyDepth,
    VO1Shape, VO2Shape, VPW, VFM, VEnv1, VEnv2, VRes1, VRes2, VAmp, VPan, M1Amt, M2Amt1, M2Amt2, M3Amt1, M3Amt2, M3Amt3,
    InitPhase, Punch, RingVol, NoiseCol, DlyCol, BoostInt, BoostTune, DistInt, RingIn, O3Vol, O3Semi, O3Det, L1AAmt, L2AAmt,
    PhMix, PhRate, PhDepth, PhFreq, PhFb, PhSpread, DlyRate, DlyShape, DlyCol, DlyTime, DlyFb, SecBal, ArpLen, ArpSwing, ArpPat, EqMidG, EqMidF, EqMidQ, M4Amt, M5Amt, M6Amt };

// Same order as Fmt::softDest
static const int softTargets[] {
    0, -1, -2, -3, -4, -6, -8, -9, -11, -12, -13, -14, -15, -16, PatchVol, ChanVol, Pan, Transpose, Porta, UniDet, UniPan, UniLfo, ChoMix, ChoRate,
    ChoDepth, ChoDelay, ChoFb, FxSend, DlyTime, DlyFb, DlyRate, DlyDepth, O1Wave, O1PW, O1Semi, O1Key, O2Wave, O2PW, O2Env, FMEnv,
    O2Key, NoiseVol, Res1, Res2, Env1, Env2, Key1, Key2, L1Sym, L1Osc1, L1Osc2, L1PW, L1Res, L1Gain, L2Sym, L2ShapeAmt,
    L2FM, L2Cut1, L2Cut2, L2Pan, L3Rate, L3Amt, VO1Shape, VO2Shape, VPW, VFM, VEnv1, VEnv2, VRes1, VRes2, VAmp, VPan,
    M1Amt, M2Amt1, M2Amt2, M3Amt1, M3Amt2, M3Amt3, Tempo, 0 /* input thru: a global setting, not part of the sound */, InitPhase, Punch, RingVol, NoiseCol, DlyCol, BoostInt, BoostTune, DistInt,
    RingIn, O3Vol, O3Semi, O3Det, L1AAmt, L2AAmt, PhMix, PhRate, PhDepth, PhFreq, PhFb, PhSpread, DlyRate, DlyShape, DlyCol, DlyFb,
    SecBal, ArpMode, ArpPat, ArpClk, ArpLen, ArpSwing, ArpOct, ArpHold, EqMidG, EqMidF, EqMidQ, M4Amt, M5Amt, M6Amt };
int softTarget (int d) { return juce::isPositiveAndBelow (d, (int) std::size (softTargets)) ? softTargets[d] : 0; }

int modTarget (int d) { return juce::isPositiveAndBelow (d, numModTargets()) ? targets[d] : 0; }
int numModTargets() { return (int) std::size (targets); }

static juce::String sourceName (int src)
{
    static const auto names = items (Fmt::modSrc);
    return src == Motion::velocity ? "Velocity" : src == Motion::filterEnv ? "Filter Env" : names[src];
}

juce::String sourceLabel (int src) { return sourceName (src); }

// ---------------------------------------------------------------------------------------------------- routes

// Connections the synth has of its own, besides the free ones
struct Fixed { int src, amount, target, second = 0; };
static constexpr Fixed fixedRoutes[] {
    { Motion::lfo1, L1Osc1, O1Semi }, { Motion::lfo1, L1Osc2, O2Semi }, { Motion::lfo1, L1PW, O1PW, O2PW }, { Motion::lfo1, L1Res, Res1, Res2 }, { Motion::lfo1, L1Gain, OscVol },
    { Motion::lfo2, L2ShapeAmt, O1Shape, O2Shape }, { Motion::lfo2, L2FM, O2FM }, { Motion::lfo2, L2Cut1, Cut1 }, { Motion::lfo2, L2Cut2, Cut2 }, { Motion::lfo2, L2Pan, Pan },
    { Motion::velocity, VO1Shape, O1Shape }, { Motion::velocity, VO2Shape, O2Shape }, { Motion::velocity, VPW, O1PW, O2PW }, { Motion::velocity, VFM, O2FM }, { Motion::velocity, VEnv1, Env1 }, { Motion::velocity, VEnv2, Env2 },
    { Motion::velocity, VRes1, Res1 }, { Motion::velocity, VRes2, Res2 }, { Motion::velocity, VAmp, PatchVol }, { Motion::velocity, VPan, Pan },
    { Motion::filterEnv, O2Env, O2Semi }, { Motion::filterEnv, FMEnv, O2FM } };

struct Slot { int src; std::array<std::pair<int, int>, 3> out; };      // destination and amount; 0 where a slot has fewer
static constexpr Slot matrix[] {
    { M3Src, { { { M3Dst1, M3Amt1 }, { M3Dst2, M3Amt2 }, { M3Dst3, M3Amt3 } } } }, { M2Src, { { { M2Dst1, M2Amt1 }, { M2Dst2, M2Amt2 }, { 0, 0 } } } },
    { M1Src, { { { M1Dst, M1Amt }, { 0, 0 }, { 0, 0 } } } }, { M4Src, { { { M4Dst, M4Amt }, { 0, 0 }, { 0, 0 } } } },
    { M5Src, { { { M5Dst, M5Amt }, { 0, 0 }, { 0, 0 } } } }, { M6Src, { { { M6Dst, M6Amt }, { 0, 0 }, { 0, 0 } } } } };

static void put (const Processor& p, int id, int v, bool gesture = true)
{
    auto& q = p.param (id);
    v = juce::jlimit (q.def.min, q.def.max, v);
    if (q.get() == v) return;
    if (gesture) q.beginChangeGesture();
    q.setValueNotifyingHost (q.convertTo0to1 ((float) v));
    if (gesture) q.endChangeGesture();
}

int Route::value (const Processor& p) const
{
    const int v = p.param (amountId).get();
    return kind == centred ? v - 64 : kind == polar && p.param (polarityId).get() == 0 ? -v : v;
}

static void change (const Route& r, const Processor& p, int v, bool gesture)
{
    v = juce::jlimit (r.lowest(), r.highest(), v);
    if (r.kind == Route::polar && v != 0) put (p, r.polarityId, v > 0 ? 1 : 0);
    put (p, r.amountId, r.kind == Route::centred ? v + 64 : std::abs (v), gesture);
}
void Route::set (const Processor& p, int v) const  { change (*this, p, v, true); }
void Route::move (const Processor& p, int v) const { change (*this, p, v, false); }

void Route::remove (const Processor& p) const
{
    set (p, 0);
    if (kind == lfo3) put (p, L3Dest, 0);
    if (destinationId != 0) put (p, destinationId, 0);
    for (auto& m : matrix)
        if (m.src == sourceId && std::all_of (m.out.begin(), m.out.end(), [&p] (auto o) { return o.first == 0 || p.param (o.first).get() == 0; })) put (p, m.src, 0);
}

bool Route::valid (const Processor& p) const
{
    return (destinationId == 0 || modTarget (p.param (destinationId).get()) == target) && (sourceId == 0 || p.param (sourceId).get() == src);
}

/** In Env Mode an LFO runs once per note, and only to one side. */
static bool isTwoSided (const Processor& p, int s)
{
    if ((s == Motion::lfo1 && p.param (L1Env).get() != 0) || (s == Motion::lfo2 && p.param (L2Env).get() != 0)) return false;
    return s == Motion::bend || (s >= Motion::lfo1 && s <= Motion::lfo3) || s >= Motion::keyFollow;
}

std::vector<Route> allRoutes (const Processor& p)
{
    std::vector<Route> r;
    auto get = [&p] (int id) { return p.param (id).get(); };
    for (auto& f : fixedRoutes) r.push_back ({ f.src, f.amount, f.target, f.second });
    for (bool one : { true, false })
        if (const int t = modTarget (get (one ? L1ADst : L2ADst)); t > 0) r.push_back ({ one ? Motion::lfo1 : Motion::lfo2, one ? L1AAmt : L2AAmt, t, 0, Route::centred, one ? L1ADst : L2ADst });

    static constexpr int dest3[][2] { { O1Semi, 0 }, { O1Semi, O2Semi }, { O2Semi, 0 }, { O1PW, 0 }, { O1PW, O2PW }, { O2PW, 0 } };
    r.push_back ({ Motion::lfo3, L3Amt, dest3[get (L3Dest)][0], dest3[get (L3Dest)][1], Route::lfo3 });
    for (bool one : { true, false }) r.push_back ({ Motion::filterEnv, one ? Env1 : Env2, one ? Cut1 : Cut2, 0, Route::polar, 0, 0, one ? F1Pol : F2Pol });

    for (auto& m : matrix)
        if (const int s = get (m.src); s > 0)
            for (auto [d, a] : m.out) if (d != 0) if (const int t = modTarget (get (d)); t > 0) r.push_back ({ s, a, t, 0, Route::centred, d, m.src });
    return r;
}

std::vector<Route> routesTo (const Processor& p, int target)
{
    auto r = allRoutes (p);
    r.erase (std::remove_if (r.begin(), r.end(), [&] (const Route& x) { return (x.target != target && x.second != target) || (x.destinationId == 0 && x.value (p) == 0); }), r.end());
    return r;
}

int modDestination (const Processor& p, int id)
{
    // Delay and reverb share parameters but have their own entries in the list; the reverb ones come last
    const int mode = p.param (DlyMode).get();
    const bool reverb = mode >= 2 && mode <= 4;
    int found = 0;
    for (int i = 1; i < numModTargets(); ++i) if (targets[i] == id) { found = i; if (! reverb) break; }
    return id == DlyShape && ! reverb ? 0 : found;
}

std::optional<Route> assign (const Processor& p, int src, int target)
{
    const int d = modDestination (p, target);
    if (src <= 0 || d == 0) return {};
    for (auto& r : routesTo (p, target)) if (r.src == src) { if (r.value (p) == 0) r.set (p, r.initial()); return r; }

    auto get = [&p] (int id) { return p.param (id).get(); };
    auto start = [&p] (Route r) { r.set (p, r.initial()); return r; };
    for (auto& r : allRoutes (p))                        // a connection of its own
        if (r.src == src && r.target == target && r.second == 0 && r.destinationId == 0 && r.kind != Route::lfo3) return start (r);

    for (bool one : { true, false })                     // the free destination of LFO 1 and 2
        if (src == (one ? Motion::lfo1 : Motion::lfo2) && get (one ? L1ADst : L2ADst) == 0)
        { put (p, one ? L1ADst : L2ADst, d); return start ({ src, one ? L1AAmt : L2AAmt, target, 0, Route::centred, one ? L1ADst : L2ADst }); }

    if (src == Motion::lfo3 && get (L3Amt) == 0)
        if (const int v = target == O1Semi ? 0 : target == O2Semi ? 2 : target == O1PW ? 3 : target == O2PW ? 5 : -1; v >= 0)
        { put (p, L3Dest, v); return start ({ src, L3Amt, target, 0, Route::lfo3 }); }

    for (bool sameSource : { true, false })              // the matrix: first a slot that already has this source
        for (auto& m : matrix)
        {
            const bool empty = get (m.src) == 0 || std::all_of (m.out.begin(), m.out.end(), [&] (auto o) { return o.first == 0 || get (o.first) == 0; });
            if (sameSource ? get (m.src) != src : ! empty) continue;
            for (auto [dst, amount] : m.out)
                if (dst != 0 && (empty || get (dst) == 0))
                {
                    if (empty) for (auto [other, unused] : m.out) if (other != 0) { put (p, other, 0); put (p, unused, 64); }
                    put (p, m.src, src); put (p, dst, d);
                    return start ({ src, amount, target, 0, Route::centred, dst, m.src });
                }
        }

    for (auto& r : allRoutes (p))                        // last resort: a connection that moves both oscillators or filters
        if (r.src == src && r.second != 0 && r.destinationId == 0 && r.kind == Route::centred && (r.target == target || r.second == target)) return start (r);
    return {};
}

ModMap modulation (const Processor& p)
{
    ModMap map;
    const bool playing = p.motion.playing();
    for (auto& r : allRoutes (p))
    {
        const int v = r.value (p);
        const float full = r.kind == Route::centred ? 64.0f : 127.0f, amount = (float) v / full;
        // the amount can be modulated as well: velocity on an envelope amount, the mod wheel on an LFO depth
        const float sign = r.kind == Route::polar && p.param (r.polarityId).get() == 0 ? -1.0f : 1.0f;
        const float moved = juce::jlimit (-1.0f, 1.0f, amount + sign * 127.0f / (full < 100 ? 63.5f : 127.0f) * p.motion.offset[(size_t) r.amountId]);
        for (int id : { r.target, r.second })
        {
            if (id <= 0) continue;
            auto& m = map[(size_t) id];
            if (playing) m.now += moved * p.motion.value (r.src);
            if (v == 0) continue;
            // a two-sided source (an LFO) swings both ways, a one-sided source (velocity, envelope) only one
            if (isTwoSided (p, r.src)) { m.lo -= std::abs (amount); m.hi += std::abs (amount); } else (amount < 0 ? m.lo : m.hi) += amount;
            m.sources << (m.sources.isEmpty() ? "" : ", ") << sourceName (r.src) << (v > 0 ? " +" : " ") << v;
        }
    }
    for (auto& m : map)
    {
        m.now = juce::jlimit (-1.0f, 1.0f, std::round (m.now * 512) / 512);      // small steps do not need a repaint
        m.live = playing && (m.active() || ! juce::exactlyEqual (m.now, 0.0f));
    }
    return map;
}
}
