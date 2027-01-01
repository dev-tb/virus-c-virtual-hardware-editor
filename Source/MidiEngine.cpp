#include "MidiEngine.h"

namespace vce
{
bool ByteFifo::push (const juce::uint8* d, int n)
{
    if (n <= 0 || n > 0xffff || fifo.getFreeSpace() < n + 2) return false;
    int s1, n1, s2, n2;
    fifo.prepareToWrite (n + 2, s1, n1, s2, n2);
    int pos = s1;
    put (pos, (juce::uint8) (n & 255)); put (pos, (juce::uint8) (n >> 8));
    for (int i = 0; i < n; ++i) put (pos, d[i]);
    fifo.finishedWrite (n + 2);
    return true;
}

int ByteFifo::pop (juce::uint8* dest, int maxSize)
{
    while (fifo.getNumReady() > 2)
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead (2, s1, n1, s2, n2);
        const auto size = (int) buf.size();
        const int n = buf[(size_t) s1] | (buf[(size_t) ((s1 + 1) % size)] << 8);
        const bool fits = n <= maxSize;
        if (fits) for (int i = 0; i < n; ++i) dest[i] = buf[(size_t) ((s1 + 2 + i) % size)];
        fifo.finishedRead (n + 2);
        if (fits) return n;
    }
    return 0;
}

MidiEngine::MidiEngine() : Thread ("Virus MIDI out") { startThread (Priority::highest); }

MidiEngine::~MidiEngine()
{
    if (in) in->stop();
    in.reset();
    stopThread (2000);
}

bool MidiEngine::openInput (const juce::String& id)
{
    if (in) in->stop();
    in.reset();
    inActive = false;
    { const juce::ScopedLock sl (queueLock); inId = id; }
    hostIn = id == hostPort;
    if (id.isEmpty() || hostIn) { inActive = hostIn.load(); return true; }
    in = juce::MidiInput::openDevice (id, this);
    if (in) in->start();
    inActive = in != nullptr;
    return inActive;
}

bool MidiEngine::openOutput (const juce::String& id)
{
    clearQueue();
    const juce::ScopedLock sl (portLock);
    out.reset();
    { const juce::ScopedLock ql (queueLock); outId = id; }
    hostOut = id == hostPort;
    if (id.isNotEmpty() && ! hostOut) out = juce::MidiOutput::openDevice (id);
    outActive = hostOut || out != nullptr;
    return id.isEmpty() || outActive;
}

void MidiEngine::send (sysex::Bytes b)
{
    if (! outActive) return;
    const juce::ScopedLock sl (queueLock);
    queue.push_back (std::move (b));
}

void MidiEngine::sendNow (const juce::MidiMessage& m)
{
    if (! outActive) return;
    const juce::ScopedLock sl (queueLock);
    urgent.emplace_back (m.getRawData(), m.getRawData() + m.getRawDataSize());
}

int MidiEngine::queued() const { const juce::ScopedLock sl (queueLock); return (int) queue.size(); }
void MidiEngine::clearQueue()  { const juce::ScopedLock sl (queueLock); queue.clear(); urgent.clear(); }

void MidiEngine::processHostMidi (juce::MidiBuffer& midi, bool forward, int channel)
{
    for (const auto meta : midi)
    {
        if (meta.numBytes <= 0) continue;
        const auto status = meta.data[0];
        if (status == 0xf0) { if (hostIn) fromHost.push (meta.data, meta.numBytes); continue; }
        if (status >= 0xf0 || meta.numBytes > 3) continue;

        const int type = status & 0xf0;
        if (type == 0x90 || type == 0x80)
            notes[meta.data[1] & 127] = type == 0x90 ? meta.data[2] : (juce::uint8) 0;
        if (type == 0xb0 && (meta.data[1] == 123 || meta.data[1] == 120))
            for (auto& n : notes) n = 0;

        // The queue behind hostIn also carries notes/controllers to the UI thread (sync + display)
        fromHost.push (meta.data, meta.numBytes);

        if (forward && outActive && ! hostIn)            // hostIn means this is the synth talking: never echo it back
        {
            juce::uint8 m[3] { (juce::uint8) (type | channel), meta.numBytes > 1 ? meta.data[1] : (juce::uint8) 0, meta.numBytes > 2 ? meta.data[2] : (juce::uint8) 0 };
            rt.push (m, meta.numBytes);
        }
    }

    midi.clear();
    while (const int n = toHost.pop (audioScratch.data(), (int) audioScratch.size()))
        midi.addEvent (audioScratch.data(), n, 0);
}

std::vector<sysex::Bytes> MidiEngine::takeInbound()
{
    std::vector<sysex::Bytes> r;
    { const juce::ScopedLock sl (queueLock); r.swap (inbound); }
    while (const int n = fromHost.pop (msgScratch.data(), (int) msgScratch.size()))
    {
        r.emplace_back (msgScratch.begin(), msgScratch.begin() + n);
        if (hostIn) note (false, msgScratch.data(), n);
    }
    return r;
}

void MidiEngine::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m)
{
    if (m.getRawData()[0] >= 0xf8) { ++clocksIn; return; }                 // clock / active sensing
    note (false, m.getRawData(), m.getRawDataSize());
    const juce::ScopedLock sl (queueLock);
    if (inbound.size() < 20000) inbound.emplace_back (m.getRawData(), m.getRawData() + m.getRawDataSize());
}

void MidiEngine::note (bool isOut, const juce::uint8* d, int n)
{
    LogEntry e { juce::Time::getMillisecondCounter(), isOut, n, {} };
    std::copy_n (d, juce::jmin (n, (int) e.head.size()), e.head.begin());
    const juce::ScopedLock sl (logLock);
    log.push_back (e);
    if (log.size() > 400) log.pop_front();
    ++logged;
}

std::vector<MidiEngine::LogEntry> MidiEngine::recent (int most) const
{
    const juce::ScopedLock sl (logLock);
    return { log.end() - juce::jmin (most, (int) log.size()), log.end() };
}

void MidiEngine::write (const juce::uint8* d, int n)
{
    const juce::ScopedLock sl (portLock);
    if (hostOut) toHost.push (d, n);
    else if (out) out->sendMessageNow (juce::MidiMessage (d, n));
    else return;
    note (true, d, n);
    lastOut = juce::Time::getMillisecondCounter();
}

void MidiEngine::run()
{
    juce::uint8 b[16];
    while (! threadShouldExit())
    {
        while (const int n = rt.pop (b, 16)) write (b, n);

        sysex::Bytes next;
        {
            const juce::ScopedLock sl (queueLock);
            const auto now = juce::Time::getMillisecondCounterHiRes();
            if (! urgent.empty()) { next = std::move (urgent.front()); urgent.pop_front(); }
            else if (! queue.empty() && now >= nextSysexTime)
            {
                next = std::move (queue.front()); queue.pop_front();
                // DIN MIDI moves 3.125 bytes/ms; full dumps get extra time to be digested
                nextSysexTime = now + (double) next.size() / 3.0 + (next.size() > 200 ? 60.0 : 0.0);
            }
        }
        if (! next.empty()) write (next.data(), (int) next.size());
        else wait (1);
    }
}
}
