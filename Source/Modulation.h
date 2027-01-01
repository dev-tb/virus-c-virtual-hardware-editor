#pragma once
#include "Processor.h"

namespace vce
{
/** How far a parameter is moved by its modulation sources, as a fraction of its full range.
    The size is an indication: the exact depth inside the synth is not published. */
struct ModRange
{
    float lo = 0, hi = 0;                                // lo <= 0 <= hi
    float now = 0;                                       // where it is while a note sounds
    bool live = false;                                   // a note sounds and this parameter is being moved
    juce::String sources;                                // for the tooltip, e.g. "Lfo 2 +20, Velocity -5"
    bool active() const { return hi - lo > 0.0f; }
    bool operator== (const ModRange& o) const { return live == o.live && juce::exactlyEqual (now, o.now) && sources == o.sources && juce::exactlyEqual (lo, o.lo) && juce::exactlyEqual (hi, o.hi); }
};

using ModMap = std::array<ModRange, 256>;                // by parameter id, pages A and B
ModMap modulation (const Processor&);

/** What a soft knob controls: a parameter number, a negative number for a MIDI controller, 0 for nothing. Same order as Fmt::softDest. */
int softTarget (int destination);

int modTarget (int destination);                         // parameter id of an entry in the destination list, 0 for "Off"
int numModTargets();
juce::String sourceLabel (int source);                   // source: position in Fmt::modSrc

/** One connection from a source to a parameter (sometimes to two at once), whichever way the synth makes it:
    a connection of its own, the free destination of an LFO, or a slot of the matrix. */
struct Route
{
    enum Kind { centred, lfo3, polar };                  // amount: -64..63 around the middle, 0..127, or 0..127 with a separate polarity
    int src = 0, amountId = 0, target = 0, second = 0;
    Kind kind = centred;
    int destinationId = 0, sourceId = 0, polarityId = 0; // parameters that hold the choices, 0 when they are fixed
    int lowest() const { return kind == centred ? -64 : kind == polar ? -127 : 0; }
    int highest() const { return kind == centred ? 63 : 127; }
    int initial() const { return kind == centred ? 32 : 64; }
    int value (const Processor&) const;
    void set (const Processor&, int) const;              // one complete change
    void move (const Processor&, int) const;             // during a drag, when the change of the amount has already begun
    void remove (const Processor&) const;
    bool valid (const Processor&) const;                 // false once the slot is used for something else
};
std::vector<Route> allRoutes (const Processor&);
std::vector<Route> routesTo (const Processor&, int target);
int modDestination (const Processor&, int id);           // 0 when the parameter cannot be modulated
std::optional<Route> assign (const Processor&, int source, int target);      // finds the place and starts it; empty when all are taken
}
