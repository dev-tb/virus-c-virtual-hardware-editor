#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <vector>

/** Access Virus A/B/C System Exclusive: F0 00 20 33 01 <device> <command> ... F7 */
namespace vce::sysex
{
using Bytes = std::vector<juce::uint8>;
using Patch = std::array<juce::uint8, 256>;      // page A (0-127) followed by page B (128-255)

constexpr int editBuffer = 0;                    // bank byte; 1-8 = banks A-H (A and B are RAM)
constexpr int singlePart = 0x40;                 // program/part byte addressing Single mode

Bytes paramChange (int device, int page /*0,1,2*/, int part, int index, int value);
Bytes requestSingle (int device, int bank, int program);
Bytes requestBank (int device, int bank);
Bytes requestGlobal (int device);
Bytes singleDump (int device, int bank, int program, const Patch&);

struct Message
{
    enum Type { none, param, single, badChecksum, other } type = none;
    int page = 0, part = 0, index = 0, value = 0, bank = 0, program = 0;
    Patch patch {};
};
Message parse (const juce::uint8* data, size_t size);

juce::String name (const Patch&);
void setName (Patch&, const juce::String&);
std::vector<Bytes> split (const juce::uint8* data, size_t size);   // F0..F7 chunks out of a .syx file
}
