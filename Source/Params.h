#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace vce
{
enum PageBase { A = 0, B = 128, C = 256 };           // SysEx 0x70 / 0x71 / 0x72. A+B together are one 256-byte Single.

enum class Fmt
{
    num, signed_, pan, oscShape, susTime, bpm, swing, onOff, plusOne,              // continuous / simple
    oscWave, osc3Mode, subShape, satCurve, distCurve, filt1Mode, filt2Mode, routing, lfoShape, lfoMode,
    keyMode, unison, delayMode, delayLfo, arpMode, arpClock, division, lfo3Dest, smooth, linExp, polarity,
    fmMode, follower, vocoder, modSrc, modDst, phaserStages, filterSelect, category, inputMode, inputSelect, softDest, softName, softMode, note
};

struct Def { int id; const char* name; Fmt fmt; int min, max, def; };

const std::vector<Def>& defs();
juce::String valueText (Fmt, int value);
juce::StringArray items (Fmt);                   // empty when the parameter is continuous
inline bool isBipolar (Fmt f) { return f == Fmt::signed_ || f == Fmt::pan || f == Fmt::oscShape || f == Fmt::susTime; }

struct Param : juce::AudioParameterInt
{
    explicit Param (const Def&);
    const Def& def;
    juce::String text() const { return valueText (def.fmt, get()); }
};

// Ids that code refers to by name
enum Id
{
    Porta = A+5, ChanVol = A+7, Pan = A+10,
    O1Shape = A+17, O1PW, O1Wave, O1Semi, O1Key, O2Shape, O2PW, O2Wave, O2Semi, O2Detune, O2FM, O2Sync, O2Env, FMEnv, O2Key,
    OscBal = A+33, SubVol, SubShape, OscVol, NoiseVol, RingVol, NoiseCol, Cut1, Cut2, Res1, Res2, Env1, Env2, Key1, Key2,
    FiltBal, SatCurve, F1Mode = A+51, F2Mode, Routing, FA, FD, FS, FST, FR, AA, AD, AS, AST, AR,
    L1Rate = A+67, L1Shape, L1Env, L1Mode, L1Sym, L1Key, L1Trig, L1Osc1, L1Osc2, L1PW, L1Res, L1Gain,
    L2Rate, L2Shape, L2Env, L2Mode, L2Sym, L2Key, L2Trig, L2ShapeAmt, L2FM, L2Cut1, L2Cut2, L2Pan, PatchVol,
    Transpose = A+93, KeyMode, UniMode = A+97, UniDet, UniPan, UniLfo, InMode, InSel,
    ChoMix = A+105, ChoRate, ChoDepth, ChoDelay, ChoFb, ChoShape,
    DlyMode = A+112, FxSend, DlyTime, DlyFb, DlyRate, DlyDepth, DlyShape, DlyCol,
    ArpMode = B+1, ArpPat, ArpOct, ArpHold, ArpLen, ArpSwing, L3Rate, L3Shape, L3Mode, L3Key, L3Dest, L3Amt, L3Fade,
    Tempo = B+16, ArpClk, L1Clk, L2Clk, DlyClk, L3Clk, Smooth = B+25, BendUp, BendDn, BendScale,
    F1Pol = B+30, F2Pol, CutLink, KeyBase, FMMode, InitPhase, Punch, Follow = B+38, Vocoder,
    O3Mode = B+41, O3Vol, O3Semi, O3Det, EqLoF, EqHiF, VO1Shape, VO2Shape, VPW, VFM, SK1Name, SK2Name,
    VEnv1 = B+54, VEnv2, VRes1, VRes2, SecBal, VAmp = B+60, VPan, SK1Dest, SK2Dest,
    M1Src = B+64, M1Dst, M1Amt, M2Src, M2Dst1, M2Amt1, M2Dst2, M2Amt2, M3Src, M3Dst1, M3Amt1, M3Dst2, M3Amt2, M3Dst3, M3Amt3,
    L1ADst, L1AAmt, L2ADst, L2AAmt,
    PhStages = B+84, PhMix, PhRate, PhDepth, PhFreq, PhFb, PhSpread, EqMidG = B+92, EqMidF, EqMidQ, EqLoG, EqHiG,
    BoostInt, BoostTune, RingIn, DistCurve, DistInt, M4Src = B+103, M4Dst, M4Amt, M5Src, M5Dst, M5Amt, M6Src, M6Dst, M6Amt,
    NameFirst = B+112, FiltSel = B+122, Cat1, Cat2,
    SK1Mode = C+110, SK2Mode, MasterVol = C+127
};
}
