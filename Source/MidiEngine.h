#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include <deque>
#include "Sysex.h"

namespace vce
{
/** Lock-free single-producer/single-consumer queue of small byte messages. */
class ByteFifo
{
public:
    explicit ByteFifo (int size) : fifo (size), buf ((size_t) size) {}
    bool push (const juce::uint8* d, int n);
    int pop (juce::uint8* dest, int maxSize);    // 0 when empty; oversize messages are dropped
private:
    void put (int& pos, juce::uint8 b) { buf[(size_t) (pos++ % (int) buf.size())] = b; }
    juce::AbstractFifo fifo;
    std::vector<juce::uint8> buf;
};

/** Owns the hardware ports and paces outgoing traffic to DIN MIDI speed. Notes always overtake SysEx. */
class MidiEngine : private juce::Thread, private juce::MidiInputCallback
{
public:
    MidiEngine();
    ~MidiEngine() override;

    static constexpr const char* hostPort = "host";      // pseudo port: use the plugin's own MIDI in/out

    bool openInput (const juce::String& id);             // message thread
    bool openOutput (const juce::String& id);
    juce::String inputId() const  { const juce::ScopedLock sl (queueLock); return inId; }      // any thread
    juce::String outputId() const { const juce::ScopedLock sl (queueLock); return outId; }
    bool outputActive() const { return outActive; }
    bool inputActive() const { return inActive; }

    // what goes over the ports, for the monitor on the config page
    struct LogEntry { juce::uint32 time = 0; bool out = false; int size = 0; std::array<juce::uint8, 11> head {}; };
    std::vector<LogEntry> recent (int most) const;       // oldest first
    std::atomic<int> logged { 0 }, clocksIn { 0 };       // clocksIn: clock and active sensing, which are not listed

    void send (sysex::Bytes);                            // message thread
    void sendNow (const juce::MidiMessage&);             // message thread, ahead of SysEx
    int queued() const;
    void clearQueue();

    // audio thread
    void processHostMidi (juce::MidiBuffer&, bool forward, int channel);
    std::array<std::atomic<juce::uint8>, 128> notes {};  // velocities of held notes, for display

    std::vector<sysex::Bytes> takeInbound();             // message thread
    std::atomic<juce::uint32> lastIn { 0 }, lastOut { 0 };

private:
    void run() override;
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;
    void write (const juce::uint8*, int);
    void note (bool isOut, const juce::uint8*, int);

    juce::CriticalSection portLock;
    mutable juce::CriticalSection queueLock;
    std::unique_ptr<juce::MidiInput> in;
    std::unique_ptr<juce::MidiOutput> out;
    std::atomic<bool> outActive { false }, inActive { false }, hostIn { false }, hostOut { false };
    std::deque<sysex::Bytes> queue, urgent;
    std::vector<sysex::Bytes> inbound;
    juce::String inId, outId;
    mutable juce::CriticalSection logLock;
    std::deque<LogEntry> log;
    ByteFifo rt { 16384 }, fromHost { 65536 }, toHost { 65536 };
    std::array<juce::uint8, 4096> audioScratch {}, msgScratch {};
    double nextSysexTime = 0;
};
}
