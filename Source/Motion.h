#pragma once
#include <juce_core/juce_core.h>

namespace vce
{
class Processor;

/** Follows the notes that are played and works out where the envelopes and LFOs are at this moment, so the
    interface can show modulation as it happens. The Virus does not report this over MIDI: times and speeds are
    estimates. Every note starts the display afresh; an LFO without a key trigger really runs on at a phase that
    is unknown here, so it is shown from the start of its wave. Message thread only. */
class Motion
{
public:
    explicit Motion (const Processor& p) : proc (p) {}

    void midi (const juce::uint8* d, size_t n);          // any note, controller, bend or pressure message
    void advance (double seconds);
    int controller (int number) const { return cc[(size_t) (number & 127)]; }     // last value sent or received
    bool playing() const { return ! voices.empty(); }

    enum Source { bend = 1, modWheel = 3, ampEnv = 19, filterEnv, lfo1, lfo2, lfo3, velocity, releaseVelocity, keyFollow, random };   // positions in Fmt::modSrc
    float value (int source) const;                      // -1..1 or 0..1, for the note that was played last
    std::array<float, 256> offset {};                    // current shift of every parameter as a fraction of its range

    static double seconds (float x);                     // envelope time for a setting of 0..1
    double lfoHz (int lfo, int note) const;

private:
    struct Env { enum Stage { idle, attack, decay, sustain, release } stage = idle; float v = 0; };
    struct Voice { int note = 0; float vel = 0, offVel = 0, rnd = 0; bool gate = true; double age = 0; Env filter, amp; double phase[3] {}; int seed = 0; };

    float setting (int id) const;                        // 0..1, including its own modulation
    void step (Env&, int firstId, bool gate, double dt) const;
    float lfo (const Voice&, int index) const;
    void start (Voice&, bool envelopes);
    void noteOn (int note, int vel);
    void noteOff (int note, int vel);
    void releaseUnheld();
    const Voice* shown() const;

    const Processor& proc;
    std::vector<Voice> voices;                           // oldest first
    std::vector<int> down;                               // keys that are pressed, oldest first
    std::array<juce::uint8, 128> cc {};
    float bendValue = 0, pressure = 0;
    juce::Random rng;
};
}
