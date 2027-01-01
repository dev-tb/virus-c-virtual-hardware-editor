#pragma once
#include <bitset>
#include "Sysex.h"

namespace vce
{
/** Eight banks (A-H) of 128 Singles, cached on disk so hardware banks only have to be fetched once. */
class PatchLibrary
{
public:
    static constexpr int banks = 8, programs = 128;
    explicit PatchLibrary (juce::File cacheFile);

    struct Slot { bool used = false; sysex::Patch patch {}; };
    const Slot& get (int bank, int prog) const { return slots[(size_t) (bank * programs + prog)]; }
    void set (int bank, int prog, const sysex::Patch&);
    void saveCache();                            // other instances share the file: their sounds are taken over, not overwritten

    struct ImportResult { int imported = 0, bad = 0; };
    ImportResult importFile (const juce::File&, int bank, int startProgram);   // .syx or .mid
    bool exportBank (const juce::File&, int bank) const;

    int revision = 0;
private:
    void readCache();
    juce::File cache;
    std::vector<Slot> slots;
    std::bitset<(size_t) (banks * programs)> changed;     // since the last save
};
}
