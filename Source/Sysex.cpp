#include "Sysex.h"

namespace vce::sysex
{
static Bytes make (int device, std::initializer_list<int> body)
{
    Bytes b { 0xf0, 0x00, 0x20, 0x33, 0x01, (juce::uint8) (device & 0x7f) };
    for (auto v : body) b.push_back ((juce::uint8) (v & 0x7f));
    b.push_back (0xf7);
    return b;
}

Bytes paramChange (int d, int page, int part, int index, int value) { return make (d, { 0x70 + page, part, index, value }); }
Bytes requestSingle (int d, int bank, int program)                  { return make (d, { 0x30, bank, program }); }
Bytes requestBank (int d, int bank)                                 { return make (d, { 0x32, bank }); }
Bytes requestGlobal (int d)                                         { return make (d, { 0x35 }); }

// Sum of everything from the device id up to the last data byte
static juce::uint8 checksum (const juce::uint8* d, size_t end)
{
    int s = 0;
    for (size_t i = 5; i < end; ++i) s += d[i];
    return (juce::uint8) (s & 0x7f);
}

Bytes singleDump (int d, int bank, int program, const Patch& p)
{
    auto b = make (d, { 0x10, bank, program });
    b.pop_back();
    for (auto v : p) b.push_back (v & 0x7f);
    b.push_back (checksum (b.data(), b.size()));
    b.push_back (0xf7);
    return b;
}

Message parse (const juce::uint8* d, size_t n)
{
    Message m;
    if (n < 8 || d[0] != 0xf0 || d[n - 1] != 0xf7 || d[1] != 0x00 || d[2] != 0x20 || d[3] != 0x33 || d[4] != 0x01) return m;
    if (std::any_of (d + 5, d + n - 1, [] (juce::uint8 b) { return b > 127; })) return m;     // damaged: the numbers below are used as indexes
    m.type = Message::other;
    const int cmd = d[6];

    if (cmd >= 0x70 && cmd <= 0x72 && n == 11)
    {
        m.type = Message::param;
        m.page = cmd - 0x70; m.part = d[7]; m.index = d[8]; m.value = d[9];
    }
    else if (cmd == 0x10 && n >= 266)            // longer dumps (TI) start with the same 256 bytes + checksum; the manual calls the checksum optional
    {
        m.bank = d[7]; m.program = d[8];
        std::copy_n (d + 9, 256, m.patch.begin());
        m.type = n == 266 || checksum (d, 265) == d[265] ? Message::single : Message::badChecksum;
    }
    return m;
}

juce::String name (const Patch& p)
{
    juce::String s;
    for (size_t i = 0; i < 10; ++i) { auto c = p[128 + 112 + i]; s << juce::String::charToString (c >= 32 && c < 127 ? (juce::juce_wchar) c : ' '); }
    return s.trimEnd();
}

void setName (Patch& p, const juce::String& s)
{
    for (int i = 0; i < 10; ++i) { auto c = i < s.length() ? s[i] : ' '; p[(size_t) (128 + 112 + i)] = (juce::uint8) (c >= 32 && c < 127 ? c : ' '); }
}

std::vector<Bytes> split (const juce::uint8* d, size_t n)
{
    std::vector<Bytes> out;
    for (size_t i = 0; i < n; ++i)
        if (d[i] == 0xf0)
        {
            auto e = i + 1;
            while (e < n && d[e] < 0x80) ++e;
            if (e < n && d[e] == 0xf7) out.emplace_back (d + i, d + e + 1);
            i = e < n && d[e] == 0xf0 ? e - 1 : e;
        }
    return out;
}
}
