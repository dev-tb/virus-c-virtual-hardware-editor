#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <bitset>
#include "Params.h"
#include "Sysex.h"
#include "MidiEngine.h"
#include "PatchLibrary.h"
#include "Motion.h"

namespace vce
{
constexpr const char* appName = "Virus C - Virtual Hardware Editor";

class Processor : public juce::AudioProcessor, private juce::Timer
{
public:
    explicit Processor (juce::File libraryCache = defaultCache());
    ~Processor() override;
    static juce::File defaultCache();

    // --- parameters -------------------------------------------------------------------------------
    Param& param (int id) const { jassert (byId[(size_t) id] != nullptr); return *byId[(size_t) id]; }
    juce::AudioParameterFloat* outputGain = nullptr;     // plugin-side gain on the hardware audio return

    // --- patch handling (message thread) ----------------------------------------------------------
    sysex::Patch currentPatch() const;
    juce::String patchName() const;
    void renamePatch (const juce::String&);
    bool edited() const { return currentPatch() != reference; }
    void applyPatch (const sysex::Patch&, bool sendToHardware);
    void initPatch();
    void selectProgram (int newBank, int newProgram);    // loads from the library, or asks the hardware for it
    void step (int delta);
    void storeToLibrary (int toBank, int toProgram);
    void storeToHardware (int toBank, int toProgram);    // banks A/B only: overwrites synth memory
    int bank = 0, program = 0;
    const juce::File dataFolder;                         // library cache and themes
    PatchLibrary library;

    // --- hardware ---------------------------------------------------------------------------------
    struct Config { int device = 16, channel = 0, part = sysex::singlePart; bool forwardHost = true, pushOnLoad = true, syncHost = true; } cfg;
    MidiEngine engine;
    void setInput (const juce::String& id);
    void setOutput (const juce::String& id);
    void choosePort (bool input, const juce::String& id);   // the same, and new instances start with these ports
    juce::String linkText() const;                       // what is wrong with the connection, if anything
    juce::String describe (const MidiEngine::LogEntry&) const;
    juce::String midiReport (const juce::String& inName, const juce::String& outName) const;     // to send along with a bug report
    void requestPatch();
    void pushPatch();
    void fetchBanks (int first, int last, bool onlyIncomplete = false);
    void cancelFetch() { fetchBank = -1; setStatus ("Stopped reading"); }
    bool fetching() const { return fetchBank >= 0; }
    bool autoRead = true;                                // read the banks that are missing in the library once the synth answers
    juce::uint32 fetchPatience = 5000;                   // ms without an answer
    juce::String fetchStatus() const;
    enum class Link { noPort, waiting, linked };
    Link link() const;
    juce::String status;                                 // last event, shown on the config page
    int statusRevision = 0;
    void setStatus (const juce::String& s) { status = s; ++statusRevision; }

    void playNote (int note, int velocity);              // velocity 0 = off
    void sendController (int cc, int value);
    void sendPitchBend (int value14);

    // --- display ----------------------------------------------------------------------------------
    std::array<int, 17> noteHistory {};
    std::atomic<float> level[2] { 0.0f, 0.0f };
    Motion motion { *this };                             // where the envelopes and LFOs are now
    std::atomic<double> hostBpm { 0 };                   // 0 = the host has no tempo

    // --- tempo ------------------------------------------------------------------------------------
    // While following the host only the synth gets the host tempo: the tempo stored in the sound stays as it is.
    static constexpr int minBpm = 63, maxBpm = 190;
    bool followsHost() const { return cfg.syncHost && hostBpm > 0; }
    int tempo() const;                                   // BPM the synth runs at
    void setTempo (int bpm);                             // tempo of the sound
    double cpuLoad() const { return load.getLoadAsProportion(); }
    int uiTab = 1;                                       // enum Tab; the page of the mockup
    bool uiDetail = false;                               // its bottom left panel: envelopes or oscillator details
    float uiScale = 1.5f;
    int uiSource = Motion::keyFollow;                    // the modulation source on the last chip

    // --- AudioProcessor ---------------------------------------------------------------------------
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return appName; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    void tick() { timerCallback(); }                     // tests

private:
    void timerCallback() override;
    void handleInbound (const sysex::Bytes&);
    void setFromHardware (int id, int value);
    void sendChanges();
    void pushNoteHistory (int velocity);
    void sendPlayed (const juce::MidiMessage&);          // to the synth, and to the display
    void updateFetch();
    void startBank();
    void askMissing();
    void useLastPorts();

    std::array<Param*, 384> byId {};
    std::vector<Param*> all;
    std::array<std::atomic<int>, 384> hw {};             // value the synth is known to have
    size_t scan = 0;
    mutable juce::CriticalSection patchLock;
    sysex::Patch base {}, reference {};                  // base keeps the bytes that have no parameter
    std::atomic<bool> restorePending { false }, wantLastPorts { false }, portsChosen { false };
    juce::String restoreIn, restoreOut;
    juce::uint32 lastReply = 0;
    int waitBank = -1, waitProgram = -1;                 // program asked from the hardware, to be loaded on arrival
    int fetchBank = -1, fetchLast = -1, fetchOne = -1, fetchTries = 0, fetchMissed = 0, fetchTotal = 0;
    bool fetchIncomplete = false, autoReadDone = false;
    std::bitset<128> fetched;
    juce::uint32 fetchTime = 0;
    double motionTime = 0;
    juce::AudioProcessLoadMeasurer load;
};
}
