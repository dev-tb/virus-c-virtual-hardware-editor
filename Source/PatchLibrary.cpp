#include "PatchLibrary.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace vce
{
PatchLibrary::PatchLibrary (juce::File f) : cache (std::move (f)), slots (banks * programs) { readCache(); }

void PatchLibrary::readCache()
{
    juce::MemoryBlock mb;
    if (cache.existsAsFile() && cache.loadFileAsData (mb))
        for (auto& m : sysex::split ((const juce::uint8*) mb.getData(), mb.getSize()))
        {
            auto p = sysex::parse (m.data(), m.size());
            if (p.type != sysex::Message::single || p.bank < 1 || p.bank > banks) continue;
            const auto i = (size_t) ((p.bank - 1) * programs + p.program);
            if (changed[i] || (slots[i].used && slots[i].patch == p.patch)) continue;
            slots[i] = { true, p.patch };
            ++revision;
        }
}

void PatchLibrary::set (int bank, int prog, const sysex::Patch& p)
{
    const auto i = (size_t) (bank * programs + prog);
    slots[i] = { true, p };
    changed.set (i);
    ++revision;
}

static constexpr juce::int64 maxImportSize = 16 * 1024 * 1024;     // a full set of eight banks is 0.3 MB

static juce::MemoryBlock dump (const PatchLibrary& l, int from, int to)
{
    juce::MemoryBlock mb;
    for (int b = from; b < to; ++b)
        for (int p = 0; p < PatchLibrary::programs; ++p)
            if (auto& s = l.get (b, p); s.used) { auto d = sysex::singleDump (0x10, b + 1, p, s.patch); mb.append (d.data(), d.size()); }
    return mb;
}

void PatchLibrary::saveCache()
{
    if (cache == juce::File()) return;
    cache.getParentDirectory().createDirectory();
    juce::InterProcessLock lock ("VirusCEditorLibrary" + juce::String::toHexString (cache.getFullPathName().hashCode64()));
    const bool locked = lock.enter (2000);
    readCache();
    auto mb = dump (*this, 0, banks);
    if (mb.getSize() > 0 && cache.replaceWithData (mb.getData(), mb.getSize())) changed.reset();
    if (locked) lock.exit();
}

bool PatchLibrary::exportBank (const juce::File& f, int bank) const
{
    auto mb = dump (*this, bank, bank + 1);
    return mb.getSize() > 0 && f.replaceWithData (mb.getData(), mb.getSize());
}

PatchLibrary::ImportResult PatchLibrary::importFile (const juce::File& f, int bank, int start)
{
    ImportResult r;
    std::vector<sysex::Bytes> msgs;
    juce::MemoryBlock mb;
    if (f.getSize() > maxImportSize || ! f.loadFileAsData (mb)) return r;

    if (f.hasFileExtension ("mid;midi"))
    {
        juce::MidiFile mf;
        juce::MemoryInputStream is (mb, false);
        if (mf.readFrom (is))
            for (int t = 0; t < mf.getNumTracks(); ++t)
                for (auto* e : *mf.getTrack (t))
                    if (e->message.isSysEx()) msgs.emplace_back (e->message.getRawData(), e->message.getRawData() + e->message.getRawDataSize());
    }
    else msgs = sysex::split ((const juce::uint8*) mb.getData(), mb.getSize());

    int prog = start;
    for (auto& m : msgs)
    {
        auto p = sysex::parse (m.data(), m.size());
        if (p.type == sysex::Message::badChecksum) ++r.bad;
        if (p.type != sysex::Message::single || prog >= programs) continue;
        set (bank, prog++, p.patch);
        ++r.imported;
    }
    if (r.imported > 0) saveCache();
    return r;
}
}
