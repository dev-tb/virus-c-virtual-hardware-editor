#include "Params.h"

namespace vce
{
const std::vector<Def>& defs()
{
    using F = Fmt;
    constexpr auto S = F::signed_;
    static const std::vector<Def> d {
        { Porta, "Portamento Time", F::num, 0,127,0 }, { ChanVol, "Channel Volume", F::num, 0,127,100 }, { Pan, "Panorama", F::pan, 0,127,64 },
        { O1Shape, "Osc1 Shape", F::oscShape, 0,127,64 }, { O1PW, "Osc1 Pulse Width", F::num, 0,127,0 }, { O1Wave, "Osc1 Wave Select", F::oscWave, 0,63,0 },
        { O1Semi, "Osc1 Semitone", S, 16,112,64 }, { O1Key, "Osc1 Key Follow", S, 0,127,96 },
        { O2Shape, "Osc2 Shape", F::oscShape, 0,127,64 }, { O2PW, "Osc2 Pulse Width", F::num, 0,127,0 }, { O2Wave, "Osc2 Wave Select", F::oscWave, 0,63,0 },
        { O2Semi, "Osc2 Semitone", S, 16,112,64 }, { O2Detune, "Osc2 Detune", F::num, 0,127,32 }, { O2FM, "Osc2 FM Amount", F::num, 0,127,0 },
        { O2Sync, "Osc2 Sync", F::onOff, 0,1,0 }, { O2Env, "Filter Env > Osc2 Pitch", S, 0,127,64 }, { FMEnv, "Filter Env > FM", S, 0,127,64 }, { O2Key, "Osc2 Key Follow", S, 0,127,96 },
        { OscBal, "Osc Balance", S, 0,127,64 }, { SubVol, "Sub Osc Volume", F::num, 0,127,0 }, { SubShape, "Sub Osc Shape", F::subShape, 0,1,0 },
        { OscVol, "Osc Volume / Saturation", S, 0,127,64 }, { NoiseVol, "Noise Volume", F::num, 0,127,0 }, { RingVol, "Ring Modulator Volume", F::num, 0,127,0 }, { NoiseCol, "Noise Color", S, 0,127,64 },
        { Cut1, "Filter1 Cutoff", F::num, 0,127,127 }, { Cut2, "Filter2 Cutoff", S, 0,127,64 }, { Res1, "Filter1 Resonance", F::num, 0,127,0 }, { Res2, "Filter2 Resonance", F::num, 0,127,0 },
        { Env1, "Filter1 Env Amount", F::num, 0,127,0 }, { Env2, "Filter2 Env Amount", F::num, 0,127,0 }, { Key1, "Filter1 Key Follow", S, 0,127,64 }, { Key2, "Filter2 Key Follow", S, 0,127,64 },
        { FiltBal, "Filter Balance", S, 0,127,64 }, { SatCurve, "Saturation Curve", F::satCurve, 0,14,0 }, { F1Mode, "Filter1 Mode", F::filt1Mode, 0,7,0 }, { F2Mode, "Filter2 Mode", F::filt2Mode, 0,3,0 }, { Routing, "Filter Routing", F::routing, 0,3,0 },
        { FA, "Filter Env Attack", F::num, 0,127,0 }, { FD, "Filter Env Decay", F::num, 0,127,64 }, { FS, "Filter Env Sustain", F::num, 0,127,64 }, { FST, "Filter Env Sustain Time", F::susTime, 0,127,64 }, { FR, "Filter Env Release", F::num, 0,127,10 },
        { AA, "Amp Env Attack", F::num, 0,127,0 }, { AD, "Amp Env Decay", F::num, 0,127,64 }, { AS, "Amp Env Sustain", F::num, 0,127,127 }, { AST, "Amp Env Sustain Time", F::susTime, 0,127,64 }, { AR, "Amp Env Release", F::num, 0,127,10 },
        { L1Rate, "LFO1 Rate", F::num, 0,127,64 }, { L1Shape, "LFO1 Shape", F::lfoShape, 0,67,0 }, { L1Env, "LFO1 Env Mode", F::onOff, 0,1,0 }, { L1Mode, "LFO1 Mode", F::lfoMode, 0,1,0 }, { L1Sym, "LFO1 Symmetry", S, 0,127,64 }, { L1Key, "LFO1 Key Follow", F::num, 0,127,0 }, { L1Trig, "LFO1 Key Trigger", F::num, 0,127,0 },
        { L1Osc1, "LFO1 > Osc1", S, 0,127,64 }, { L1Osc2, "LFO1 > Osc2", S, 0,127,64 }, { L1PW, "LFO1 > Pulse Width", S, 0,127,64 }, { L1Res, "LFO1 > Resonance", S, 0,127,64 }, { L1Gain, "LFO1 > Filter Gain", S, 0,127,64 },
        { L2Rate, "LFO2 Rate", F::num, 0,127,64 }, { L2Shape, "LFO2 Shape", F::lfoShape, 0,67,0 }, { L2Env, "LFO2 Env Mode", F::onOff, 0,1,0 }, { L2Mode, "LFO2 Mode", F::lfoMode, 0,1,0 }, { L2Sym, "LFO2 Symmetry", S, 0,127,64 }, { L2Key, "LFO2 Key Follow", F::num, 0,127,0 }, { L2Trig, "LFO2 Key Trigger", F::num, 0,127,0 },
        { L2ShapeAmt, "LFO2 > Shape", S, 0,127,64 }, { L2FM, "LFO2 > FM", S, 0,127,64 }, { L2Cut1, "LFO2 > Cutoff1", S, 0,127,64 }, { L2Cut2, "LFO2 > Cutoff2", S, 0,127,64 }, { L2Pan, "LFO2 > Panorama", S, 0,127,64 },
        { PatchVol, "Patch Volume", F::num, 0,127,100 }, { Transpose, "Transpose", S, 0,127,64 }, { KeyMode, "Key Mode", F::keyMode, 0,5,0 },
        { UniMode, "Unison Mode", F::unison, 0,15,0 }, { UniDet, "Unison Detune", F::num, 0,127,0 }, { UniPan, "Unison Pan Spread", F::num, 0,127,0 }, { UniLfo, "Unison LFO Phase", S, 0,127,64 },
        { InMode, "Input Mode", F::inputMode, 0,3,0 }, { InSel, "Input Select", F::inputSelect, 0,8,1 },
        { ChoMix, "Chorus Mix", F::num, 0,127,0 }, { ChoRate, "Chorus Rate", F::num, 0,127,20 }, { ChoDepth, "Chorus Depth", F::num, 0,127,40 }, { ChoDelay, "Chorus Delay", F::num, 0,127,64 }, { ChoFb, "Chorus Feedback", S, 0,127,64 }, { ChoShape, "Chorus LFO Shape", F::lfoShape, 0,67,0 },
        { DlyMode, "Delay/Reverb Mode", F::delayMode, 0,26,0 }, { FxSend, "Effect Send", F::num, 0,127,0 }, { DlyTime, "Delay Time / Predelay", F::num, 0,127,64 }, { DlyFb, "Delay Feedback", F::num, 0,127,32 },
        { DlyRate, "Delay Rate / Reverb Decay", F::num, 0,127,40 }, { DlyDepth, "Delay Depth / Reverb Size", F::num, 0,127,0 }, { DlyShape, "Delay LFO Shape / Reverb Damping", F::num, 0,127,0 }, { DlyCol, "Delay/Reverb Color", S, 0,127,64 },
        { ArpMode, "Arp Mode", F::arpMode, 0,6,0 }, { ArpPat, "Arp Pattern", F::plusOne, 0,63,0 }, { ArpOct, "Arp Octave Range", F::plusOne, 0,3,0 }, { ArpHold, "Arp Hold", F::onOff, 0,1,0 }, { ArpLen, "Arp Note Length", S, 0,127,64 }, { ArpSwing, "Arp Swing", F::swing, 0,127,0 },
        { L3Rate, "LFO3 Rate", F::num, 0,127,64 }, { L3Shape, "LFO3 Shape", F::lfoShape, 0,67,0 }, { L3Mode, "LFO3 Mode", F::lfoMode, 0,1,0 }, { L3Key, "LFO3 Key Follow", F::num, 0,127,0 }, { L3Dest, "LFO3 Destination", F::lfo3Dest, 0,5,0 }, { L3Amt, "LFO3 Osc Amount", F::num, 0,127,0 }, { L3Fade, "LFO3 Fade-In", F::num, 0,127,0 },
        { Tempo, "Clock Tempo", F::bpm, 0,127,57 }, { ArpClk, "Arp Clock", F::arpClock, 1,17,4 }, { L1Clk, "LFO1 Clock", F::division, 0,21,0 }, { L2Clk, "LFO2 Clock", F::division, 0,21,0 }, { DlyClk, "Delay Clock", F::division, 0,16,0 }, { L3Clk, "LFO3 Clock", F::division, 0,21,0 },
        { Smooth, "Control Smooth Mode", F::smooth, 0,3,1 }, { BendUp, "Bender Range Up", S, 0,127,66 }, { BendDn, "Bender Range Down", S, 0,127,62 }, { BendScale, "Bender Scale", F::linExp, 0,1,0 },
        { F1Pol, "Filter1 Env Polarity", F::polarity, 0,1,1 }, { F2Pol, "Filter2 Env Polarity", F::polarity, 0,1,1 }, { CutLink, "Filter2 Cutoff Link", F::onOff, 0,1,1 }, { KeyBase, "Filter Keytrack Base", F::note, 0,127,36 },
        { FMMode, "Osc FM Mode", F::fmMode, 0,12,0 }, { InitPhase, "Osc Init Phase", F::num, 0,127,0 }, { Punch, "Punch Intensity", F::num, 0,127,0 }, { Follow, "Input Follower", F::follower, 0,9,0 }, { Vocoder, "Vocoder Mode", F::vocoder, 0,12,0 },
        { O3Mode, "Osc3 Mode", F::osc3Mode, 0,67,0 }, { O3Vol, "Osc3 Volume", F::num, 0,127,0 }, { O3Semi, "Osc3 Semitone", S, 16,112,64 }, { O3Det, "Osc3 Detune", F::num, 0,127,32 },
        { EqLoF, "EQ Low Frequency", F::num, 0,127,32 }, { EqHiF, "EQ High Frequency", F::num, 0,127,96 },
        { VO1Shape, "Velocity > Osc1 Shape", S, 0,127,64 }, { VO2Shape, "Velocity > Osc2 Shape", S, 0,127,64 }, { VPW, "Velocity > Pulse Width", S, 0,127,64 }, { VFM, "Velocity > FM", S, 0,127,64 },
        { SK1Name, "Soft Knob 1 Name", F::softName, 0,71,0 }, { SK2Name, "Soft Knob 2 Name", F::softName, 0,71,0 },
        { VEnv1, "Velocity > Filter1 Env", S, 0,127,64 }, { VEnv2, "Velocity > Filter2 Env", S, 0,127,64 }, { VRes1, "Velocity > Resonance1", S, 0,127,64 }, { VRes2, "Velocity > Resonance2", S, 0,127,64 }, { SecBal, "Second Output Balance", F::num, 0,127,0 },
        { VAmp, "Velocity > Volume", S, 0,127,64 }, { VPan, "Velocity > Panorama", S, 0,127,64 }, { SK1Dest, "Soft Knob 1 Destination", F::softDest, 0,117,0 }, { SK2Dest, "Soft Knob 2 Destination", F::softDest, 0,117,0 },
        { M1Src, "Assign1 Source", F::modSrc, 0,27,0 }, { M1Dst, "Assign1 Destination", F::modDst, 0,122,0 }, { M1Amt, "Assign1 Amount", S, 0,127,64 },
        { M2Src, "Assign2 Source", F::modSrc, 0,27,0 }, { M2Dst1, "Assign2 Destination 1", F::modDst, 0,122,0 }, { M2Amt1, "Assign2 Amount 1", S, 0,127,64 }, { M2Dst2, "Assign2 Destination 2", F::modDst, 0,122,0 }, { M2Amt2, "Assign2 Amount 2", S, 0,127,64 },
        { M3Src, "Assign3 Source", F::modSrc, 0,27,0 }, { M3Dst1, "Assign3 Destination 1", F::modDst, 0,122,0 }, { M3Amt1, "Assign3 Amount 1", S, 0,127,64 }, { M3Dst2, "Assign3 Destination 2", F::modDst, 0,122,0 }, { M3Amt2, "Assign3 Amount 2", S, 0,127,64 }, { M3Dst3, "Assign3 Destination 3", F::modDst, 0,122,0 }, { M3Amt3, "Assign3 Amount 3", S, 0,127,64 },
        { L1ADst, "LFO1 Assign Destination", F::modDst, 0,122,0 }, { L1AAmt, "LFO1 Assign Amount", S, 0,127,64 }, { L2ADst, "LFO2 Assign Destination", F::modDst, 0,122,0 }, { L2AAmt, "LFO2 Assign Amount", S, 0,127,64 },
        { PhStages, "Phaser Stages", F::phaserStages, 0,5,3 }, { PhMix, "Phaser Mix", F::num, 0,127,0 }, { PhRate, "Phaser Rate", F::num, 0,127,20 }, { PhDepth, "Phaser Depth", F::num, 0,127,64 }, { PhFreq, "Phaser Frequency", F::num, 0,127,64 }, { PhFb, "Phaser Feedback", S, 0,127,64 }, { PhSpread, "Phaser Spread", F::num, 0,127,64 },
        { EqMidG, "EQ Mid Gain", S, 0,127,64 }, { EqMidF, "EQ Mid Frequency", F::num, 0,127,64 }, { EqMidQ, "EQ Mid Q", F::num, 0,127,32 }, { EqLoG, "EQ Low Gain", S, 0,127,64 }, { EqHiG, "EQ High Gain", S, 0,127,64 },
        { BoostInt, "Analog Boost Intensity", F::num, 0,127,0 }, { BoostTune, "Analog Boost Tune", F::num, 0,127,64 }, { RingIn, "Input Ring Modulator", F::num, 0,127,0 }, { DistCurve, "Distortion Curve", F::distCurve, 0,11,0 }, { DistInt, "Distortion Intensity", F::num, 0,127,0 },
        { M4Src, "Assign4 Source", F::modSrc, 0,27,0 }, { M4Dst, "Assign4 Destination", F::modDst, 0,122,0 }, { M4Amt, "Assign4 Amount", S, 0,127,64 },
        { M5Src, "Assign5 Source", F::modSrc, 0,27,0 }, { M5Dst, "Assign5 Destination", F::modDst, 0,122,0 }, { M5Amt, "Assign5 Amount", S, 0,127,64 },
        { M6Src, "Assign6 Source", F::modSrc, 0,27,0 }, { M6Dst, "Assign6 Destination", F::modDst, 0,122,0 }, { M6Amt, "Assign6 Amount", S, 0,127,64 },
        { FiltSel, "Filter Select", F::filterSelect, 0,2,2 }, { Cat1, "Category 1", F::category, 0,16,0 }, { Cat2, "Category 2", F::category, 0,16,0 },
        { SK1Mode, "Soft Knob 1 Mode", F::softMode, 0,2,0 }, { SK2Mode, "Soft Knob 2 Mode", F::softMode, 0,2,0 },
        { MasterVol, "Master Volume", F::num, 0,127,100 },
    };
    return d;
}

static juce::StringArray split (const char* s) { return juce::StringArray::fromTokens (s, "|", ""); }

static juce::StringArray withWaves (const char* head)
{
    auto l = split (head);
    for (int i = 3; i <= 64; ++i) l.add ("Wave " + juce::String (i));
    return l;
}

static juce::StringArray makeItems (Fmt f)
{
    static const char* follow = "Off|In L|In L+R|In R|Aux1 L|Aux1 L+R|Aux1 R|Aux2 L|Aux2 L+R|Aux2 R";
    switch (f)
    {
        case Fmt::onOff:        return split ("Off|On");
        case Fmt::plusOne:      { juce::StringArray l; for (int i = 1; i <= 64; ++i) l.add (juce::String (i)); return l; }
        case Fmt::oscWave:      return withWaves ("Sine|Triangle");
        case Fmt::osc3Mode:     return withWaves ("Off|Slave|Saw|Pulse|Sine|Triangle");
        case Fmt::lfoShape:     return withWaves ("Sine|Triangle|Saw|Square|S&H|S&G");
        case Fmt::subShape:     return split ("Square|Triangle");
        case Fmt::satCurve:     return split ("Off|Light|Soft|Middle|Hard|Digital|Shaper|Rectifier|BitReducer|RateReducer|Rate+Flw|LowPass|Low+Flw|HighPass|High+Flw");
        case Fmt::distCurve:    return split ("Off|Light|Soft|Middle|Hard|Digital|Shaper|Rectifier|BitReducer|RateReducer|LowPass|HighPass");
        case Fmt::filt1Mode:    return split ("LowPass|HighPass|BandPass|BandStop|Analog 1P|Analog 2P|Analog 3P|Analog 4P");
        case Fmt::filt2Mode:    return split ("LowPass|HighPass|BandPass|BandStop");
        case Fmt::routing:      return split ("Serial 4|Serial 6|Parallel 4|Split");
        case Fmt::lfoMode:      return split ("Poly|Mono");
        case Fmt::keyMode:      return split ("Poly|Mono 1|Mono 2|Mono 3|Mono 4|Hold");
        case Fmt::unison:       return split ("Off|Twin|3|4|5|6|7|8|9|10|11|12|13|14|15|16");
        case Fmt::delayMode:    return split ("Off|Delay|Reverb|Rev+Fdbk 1|Rev+Fdbk 2|Delay 2:1|Delay 4:3|Delay 4:1|Delay 8:7|Pattern 1+1|Pattern 2+1|Pattern 3+1|Pattern 4+1|Pattern 5+1|Pattern 2+3|Pattern 2+5|Pattern 3+2|Pattern 3+3|Pattern 3+4|Pattern 3+5|Pattern 4+3|Pattern 4+5|Pattern 5+2|Pattern 5+3|Pattern 5+4|Pattern 5+5|Pattern X+Y");
        case Fmt::delayLfo:     return split ("Sine|Triangle|Saw|Square|S&H|S&G");
        case Fmt::arpMode:      return split ("Off|Up|Down|Up&Down|As Played|Random|Chord");
        case Fmt::arpClock:     return split ("--|1/128|1/64|1/32|1/16|1/8|1/4|3/128|3/64|3/32|3/16|1/48|1/24|1/12|1/6|1/3|3/8|1/2");
        case Fmt::division:     return split ("Off|1/64|1/32|1/16|1/8|1/4|1/2|3/64|3/32|3/16|3/8|1/24|1/12|1/6|1/3|2/3|3/4|1/1|2/1|4/1|8/1|16/1");
        case Fmt::lfo3Dest:     return split ("Osc1|Osc1+2|Osc2|PW1|PW1+2|PW2");
        case Fmt::smooth:       return split ("Off|On|Auto|Note");
        case Fmt::linExp:       return split ("Linear|Exponential");
        case Fmt::polarity:     return split ("Negative|Positive");
        case Fmt::fmMode:       return split ("Pos-Tri|Tri|Wave|Noise|In L|In L+R|In R|Aux1 L|Aux1 L+R|Aux1 R|Aux2 L|Aux2 L+R|Aux2 R");
        case Fmt::follower:     return split (follow);
        case Fmt::vocoder:      return split ("Off|Oscillator|Osc Hold|Noise|In L|In L+R|In R|Aux1 L|Aux1 L+R|Aux1 R|Aux2 L|Aux2 L+R|Aux2 R");
        case Fmt::inputMode:    return split ("Off|Dynamic|Static|To Effects");
        case Fmt::inputSelect:  return split ("In L|In L+R|In R|Aux1 L|Aux1 L+R|Aux1 R|Aux2 L|Aux2 L+R|Aux2 R");
        case Fmt::phaserStages: return split ("1 Stage|2 Stages|3 Stages|4 Stages|5 Stages|6 Stages");
        case Fmt::filterSelect: return split ("1|2|1+2");
        case Fmt::category:     return split ("--|Lead|Bass|Pad|Decay|Pluck|Acid|Classic|Arpeggiator|Effects|Drums|Percussion|Input|Vocoder|Favourite 1|Favourite 2|Favourite 3");
        case Fmt::softDest:     return split ("Off|ModWheel|Breath|Contr3|Foot|Data|Balance|Contr9|Expression|Contr12|Contr13|Contr14|Contr15|Contr16|PatchVolume|ChannelVolume|Panorama|Transpose|Portamento|UnisonDetune|UnisonPanSprd|UnisonLfoPhase|ChorusMix|ChorusRate|ChorusDepth|ChorusDelay|ChorusFeedback|EffectSend|DelayTime(ms)|DelayFeedback|DelayRate|DelayDepth|Osc1WavSelect|Osc1PulseWidth|Osc1Semitone|Osc1Keyfollow|Osc2WavSelect|Osc2PulseWidth|Osc2EnvAmount|FmEnvAmount|Osc2Keyfollow|NoiseVolume|Filt1Resonance|Filt2Resonance|Filt1EnvAmount|Filt2EnvAmount|Filt1Keyfollow|Filt2Keyfollow|Lfo1Symmetry|Lfo1>Osc1|Lfo1>Osc2|Lfo1>PulsWidth|Lfo1>Resonance|Lfo1>FiltGain|Lfo2Symmetry|Lfo2>Shape|Lfo2>FmAmount|Lfo2>Cutoff1|Lfo2>Cutoff2|Lfo2>Panorama|Lfo3Rate|Lfo3OscAmount|Osc1ShapeVel|Osc2ShapeVel|PulsWidthVel|FmAmountVel|Filt1EnvVel|Filt2EnvVel|Resonance1Vel|Resonance2Vel|AmplifierVel|PanoramaVel|Assign1Amt1|Assign2Amt1|Assign2Amt2|Assign3Amt1|Assign3Amt2|Assign3Amt3|ClockTempo|InputThru|OscInitPhase|PunchIntensity|Ringmodulator|NoiseColor|DelayColor|AnalogBoostInt|AnalogBstTune|DistortionInt|RingModMix|Osc3Volume|Osc3Semitone|Osc3Detune|Lfo1AssignAmt|Lfo2AssignAmt|PhaserMix|PhaserRate|PhaserDepth|PhaserFrequency|PhaserFeedback|PhaserSpread|RevDecayTime|ReverbDamping|ReverbColor|ReverbFeedback|SecondBalance|ArpMode|ArpPattern|ArpClock|ArpNoteLength|ArpSwing|ArpOctaves|ArpHold|EqMidGain|EqMidFreq|EqMidQFactor|Assign4Amt|Assign5Amt|Assign6Amt");
        case Fmt::softName:     return split ("Parameter|+3rds|+4ths|+5ths|+7ths|+Octave|Access|ArpMode|ArpOct|Attack|Balance|Chorus|Cutoff|Decay|Delay|Depth|Destroy|Detune|Disolve|Distort|Dive|Effects|Elevate|Energy|EqHigh|EqLow|EqMid|Fast|Fear|Filter|FM|Glide|Hold|Hype|Infect|Length|Mix|Morph|Mutate|Noise|Open|Orbit|Pan|Phaser|Phatter|Pitch|Pulsate|Push|PWM|Rate|Release|Reso|Reverb|Scream|Shape|Sharpen|Slow|Soften|Speed|SubOsc|Sustain|Sweep|Swing|Tempo|Thinner|Tone|Tremolo|Vibrato|WahWah|Warmth|Warp|Width");
        case Fmt::softMode:     return split ("Single|Global|MIDI");
        case Fmt::modSrc:       return split ("Off|PitchBnd|ChanPres|ModWheel|Breath|Contr 3|Foot|Data|Balance|Contr 9|Express|Contr 12|Contr 13|Contr 14|Contr 15|Contr 16|HoldPed|PortaSw|SostPed|AmpEnv|FiltEnv|Lfo 1|Lfo 2|Lfo 3|VeloOn|VeloOff|KeyFlw|Random");
        case Fmt::modDst:       return split ("Off|PatchVol|ChannelVol|Panorama|Transpose|Portamento|Osc1Shape|Osc1PlsWdh|Osc1WavSel|Osc1Pitch|Osc1Keyflw|Osc2Shape|Osc2PlsWdh|Osc2WavSel|Osc2Pitch|Osc2Detune|Osc2FmAmt|Osc2EnvAmt|FmEnvAmt|Osc2Keyflw|OscBalance|SubOscVol|OscMainVol|NoiseVol|Cutoff|Cutoff2|Filt1Reso|Filt2Reso|Flt1EnvAmt|Flt2EnvAmt|Flt1Keyflw|Flt2Keyflw|FltBalance|FltAttack|FltDecay|FltSustain|FltSusTime|FltRelease|AmpAttack|AmpDecay|AmpSustain|AmpSusTime|AmpRelease|Lfo1Rate|Lfo1Cont|Lfo1>Osc1|Lfo1>Osc2|Lfo1>PlsWd|Lfo1>Reso|Lfo1>FltGn|Lfo2Rate|Lfo2Cont|Lfo2>Shape|Lfo2>Fm|Lfo2>Cut1|Lfo2>Cut2|Lfo2>Pan|Lfo3Rate|Lfo3OscAmt|UniDetune|UniSpread|UniLfoPhs|ChorusMix|ChorusRate|ChorusDpth|ChorusDly|ChorusFeed|EffectSend|DelayTime|DelayFeed|DelayRate|DelayDepth|Osc1ShpVel|Osc2ShpVel|PlsWdhVel|FmAmtVel|Flt1EnvVel|Flt2EnvVel|Reso1Vel|Reso2Vel|AmpVel|PanVel|Ass1Amt1|Ass2Amt1|Ass2Amt2|Ass3Amt1|Ass3Amt2|Ass3Amt3|OscInitPhs|PunchInt|RingMod|NoiseColor|DelayColor|ABoostInt|ABoostTune|DistInt|RingmodMix|Osc3Volume|Osc3Semi|Osc3Detune|Lfo1AssAmt|Lfo2AssAmt|PhaserMix|PhaserRate|PhaserDept|PhaserFreq|PhaserFdbk|PhaserSprd|RevbDecay|RevDamping|RevbColor|RevPredely|RevFeedbck|SecBalance|ArpNoteLen|ArpSwing|ArpPattern|EqMidGain|EqMidFreq|EqMidQFactor|Assign4Amt|Assign5Amt|Assign6Amt");
        default: return {};
    }
}

juce::StringArray items (Fmt f)
{
    static const auto all = [] { std::vector<juce::StringArray> v; for (int i = 0; i <= (int) Fmt::note; ++i) v.push_back (makeItems ((Fmt) i)); return v; }();
    return all[(size_t) f];
}

juce::String valueText (Fmt f, int v)
{
    auto sgn = [] (int x) { return (x > 0 ? "+" : "") + juce::String (x); };
    switch (f)
    {
        case Fmt::num:      return juce::String (v);
        case Fmt::signed_:  return sgn (v - 64);
        case Fmt::pan:      return v == 0 ? "Left" : v == 127 ? "Right" : v == 64 ? "Center" : sgn (v - 64);
        case Fmt::oscShape: return v == 0 ? "Wave" : v == 64 ? "Saw" : v == 127 ? "Pulse" : sgn (v - 64);
        case Fmt::susTime:  return v == 64 ? juce::String ("Infinite") : sgn (v - 64);
        case Fmt::bpm:      return juce::String (63 + v) + " BPM";
        case Fmt::swing:    return juce::String (juce::roundToInt (50.0 + v * 25.0 / 127.0)) + "%";
        case Fmt::note:     return juce::MidiMessage::getMidiNoteName (v, true, true, 3);
        default:            return items (f)[v];
    }
}

Param::Param (const Def& d)
    : AudioParameterInt (juce::ParameterID { juce::String (d.id < B ? "A" : d.id < C ? "B" : "C") + juce::String (d.id & 127).paddedLeft ('0', 3), 1 },
                         d.name, d.min, d.max, d.def,
                         juce::AudioParameterIntAttributes().withStringFromValueFunction ([f = d.fmt] (int v, int) { return valueText (f, v); })),
      def (d) {}
}
