#include <optional>
#include "Processor.h"
#include "Editor.h"

namespace vce
{
static juce::uint32 nowMs() { return juce::Time::getMillisecondCounter(); }
static juce::String bankName (int b) { return juce::String::charToString ((juce::juce_wchar) ('A' + b)); }

juce::File Processor::defaultCache()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile (appName).getChildFile ("library.syx");
}

Processor::Processor (juce::File cache)
    : AudioProcessor (BusesProperties().withInput ("Hardware Return", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      dataFolder (cache.getParentDirectory()), library (cache)
{
    for (auto& d : defs())
    {
        auto* p = new Param (d);
        addParameter (p);
        byId[(size_t) d.id] = p;
        all.push_back (p);
        hw[(size_t) d.id] = d.def;
    }
    addParameter (outputGain = new juce::AudioParameterFloat (juce::ParameterID { "output", 1 }, "Output",
                                                              juce::NormalisableRange<float> (-60.0f, 12.0f, 0.1f, 3.0f), 0.0f,
                                                              juce::AudioParameterFloatAttributes().withLabel ("dB")));
    base[0] = 6;                                         // version byte: Virus C
    base[8] = 64; base[11] = 127;                       // balance, expression
    sysex::setName (base, "- Init -");
    reference = currentPatch();
    startTimer (10);
}

Processor::~Processor() { stopTimer(); }

// ---------------------------------------------------------------------------------------------------- patch

sysex::Patch Processor::currentPatch() const
{
    const juce::ScopedLock sl (patchLock);
    auto p = base;
    for (auto* v : all) if (v->def.id < C) p[(size_t) v->def.id] = (juce::uint8) v->get();
    return p;
}

juce::String Processor::patchName() const { const juce::ScopedLock sl (patchLock); return sysex::name (base); }

void Processor::renamePatch (const juce::String& n)
{
    const juce::ScopedLock sl (patchLock);
    const auto old = base;
    sysex::setName (base, n);
    for (int i = NameFirst; i < NameFirst + 10; ++i)
        if (base[(size_t) i] != old[(size_t) i]) engine.send (sysex::paramChange (cfg.device, 1, cfg.part, i & 127, base[(size_t) i]));
}

static void setParam (Param& p, int v) { p.setValueNotifyingHost (p.convertTo0to1 ((float) juce::jlimit (p.def.min, p.def.max, v))); }

void Processor::applyPatch (const sysex::Patch& p, bool send)
{
    {
        const juce::ScopedLock sl (patchLock);
        base = p;
        for (auto* v : all)
            if (v->def.id < C)
            {
                const auto id = (size_t) v->def.id;
                hw[id] = juce::jlimit (v->def.min, v->def.max, (int) p[id]);
                setParam (*v, p[id]);
            }
        reference = currentPatch();
    }
    if (send) pushPatch();
}

void Processor::pushPatch()
{
    if (! engine.outputActive()) return;
    engine.send (sysex::singleDump (cfg.device, sysex::editBuffer, cfg.part, currentPatch()));
    for (auto* v : all) if (v->def.id < C) hw[(size_t) v->def.id] = v->get();
}

void Processor::initPatch()
{
    sysex::Patch p {};
    p[0] = 6; p[8] = 64; p[11] = 127;
    for (auto& d : defs()) if (d.id < C) p[(size_t) d.id] = (juce::uint8) d.def;
    sysex::setName (p, "- Init -");
    applyPatch (p, true);
}

void Processor::selectProgram (int b, int prog)
{
    bank = juce::jlimit (0, PatchLibrary::banks - 1, b);
    program = juce::jlimit (0, PatchLibrary::programs - 1, prog);
    waitBank = -1;
    if (auto& s = library.get (bank, program); s.used) { applyPatch (s.patch, true); return; }

    if (engine.outputActive())
    {
        waitBank = bank; waitProgram = program;
        engine.send (sysex::requestSingle (cfg.device, bank + 1, program));
        setStatus ("Requesting " + bankName (bank) + juce::String (program));
    }
    else setStatus (bankName (bank) + juce::String (program) + " is empty: import a .syx or connect the Virus");
}

void Processor::step (int delta)
{
    const int total = PatchLibrary::banks * PatchLibrary::programs;
    const int i = (bank * PatchLibrary::programs + program + delta + total) % total;
    selectProgram (i / PatchLibrary::programs, i % PatchLibrary::programs);
}

void Processor::storeToLibrary (int b, int p)
{
    bank = b; program = p;
    reference = currentPatch();
    library.set (b, p, reference);
    library.saveCache();
    setStatus ("Stored in library slot " + bankName (b) + juce::String (p));
}

void Processor::storeToHardware (int b, int p)
{
    jassert (b < 2);
    if (b >= 2 || ! engine.outputActive()) return;
    storeToLibrary (b, p);
    engine.send (sysex::singleDump (cfg.device, b + 1, p, reference));
    setStatus ("Sent to Virus RAM slot " + bankName (b) + juce::String (p));
}

// ---------------------------------------------------------------------------------------------------- hardware

void Processor::setInput (const juce::String& id)
{
    lastReply = 0; autoReadDone = false; fetchBank = -1;
    if (! engine.openInput (id)) setStatus ("Could not open the MIDI input. It may be in use by another program.");
    else if (engine.outputActive()) requestPatch();
}

void Processor::setOutput (const juce::String& id)
{
    lastReply = 0; autoReadDone = false; fetchBank = -1;
    if (! engine.openOutput (id)) { setStatus ("Could not open the MIDI output. It may be in use by another program."); return; }
    for (auto* v : all) hw[(size_t) v->def.id] = v->get();   // nothing pending: the synth's own sound is fetched instead
    if (engine.outputActive()) requestPatch();
}

void Processor::choosePort (bool input, const juce::String& id)
{
    portsChosen = true;
    input ? setInput (id) : setOutput (id);
    auto* o = new juce::DynamicObject();
    o->setProperty ("in", engine.inputId()); o->setProperty ("out", engine.outputId());
    dataFolder.createDirectory();
    dataFolder.getChildFile ("ports.json").replaceWithText (juce::JSON::toString (juce::var (o)));
}

/** A new instance takes the ports that were chosen last. It reads the sound of the synth; it never sends its own. */
void Processor::useLastPorts()
{
    if (portsChosen || engine.inputId().isNotEmpty() || engine.outputId().isNotEmpty()) return;
    const auto f = dataFolder.getChildFile ("ports.json");
    if (! f.existsAsFile() || f.getSize() > 65536) return;
    const auto v = juce::JSON::parse (f.loadFileAsString());
    const auto i = v["in"].toString(), o = v["out"].toString();
    if (i.isNotEmpty()) setInput (i);
    if (o.isNotEmpty()) setOutput (o);
}

juce::String Processor::linkText() const
{
    const auto i = engine.inputId(), o = engine.outputId();
    if (o.isEmpty()) return "No MIDI output selected";
    if (! engine.outputActive()) return "The MIDI output does not open: missing, or in use by another program";
    if (lastReply != 0) return "Virus is responding";
    if (i.isEmpty()) return "No MIDI input selected: answers cannot arrive";
    if (! engine.inputActive()) return "The MIDI input does not open: missing, or in use by another program";
    return "Ports are open, no answer from the Virus yet";
}

juce::String Processor::describe (const MidiEngine::LogEntry& e) const
{
    const auto& d = e.head;
    auto slot = [&d] (int b, int p) { return b == 0 ? juce::String ("edit buffer") : b <= PatchLibrary::banks ? bankName (b - 1) + juce::String (p) : "bank " + juce::String (b) + " sound " + juce::String (p); };
    if (d[0] == 0xf0)
    {
        if (e.size < 8 || d[1] != 0 || d[2] != 0x20 || d[3] != 0x33 || d[4] != 1) return "SysEx of another device, " + juce::String (e.size) + " bytes";
        const int cmd = d[6];
        if (cmd >= 0x70 && cmd <= 0x72 && e.size == 11)
        {
            const size_t id = (size_t) ((cmd - 0x70) * 128 + (d[8] & 127));
            auto s = "Page " + bankName (cmd - 0x70) + " " + juce::String (d[8]) + " = " + juce::String (d[9]);
            if (byId[id] != nullptr) s << "  " << byId[id]->def.name;
            if (cmd != 0x72 && d[7] != cfg.part) s << (d[7] == sysex::singlePart ? juce::String ("  (Single") : "  (part " + juce::String (d[7] + 1)) << (e.out ? ")" : ", ignored: not the edit target)");
            return s;
        }
        if (cmd == 0x10) return "Sound " + slot (d[7], d[8]) + ", " + juce::String (e.size) + " bytes";
        if (cmd == 0x30) return "Request sound " + slot (d[7], d[8]);
        if (cmd == 0x32) return "Request bank " + bankName (d[7] - 1);
        if (cmd == 0x35) return "Request global settings";
        return "Virus message " + juce::String::toHexString (cmd) + ", " + juce::String (e.size) + " bytes";
    }
    const auto ch = " ch " + juce::String ((d[0] & 15) + 1) + "  ";
    switch (d[0] & 0xf0)
    {
        case 0x80: return "Note off" + ch + juce::String (d[1]);
        case 0x90: return "Note on" + ch + juce::String (d[1]) + ", " + juce::String (d[2]);
        case 0xa0: return "Poly pressure" + ch + juce::String (d[1]) + " = " + juce::String (d[2]);
        case 0xb0: return "Controller" + ch + juce::String (d[1]) + " = " + juce::String (d[2]);
        case 0xc0: return "Program change" + ch + juce::String (d[1]);
        case 0xd0: return "Pressure" + ch + juce::String (d[1]);
        case 0xe0: return "Pitch bend" + ch + juce::String ((d[2] << 7 | d[1]) - 8192);
        default:   return "System message " + juce::String::toHexString (d[0]);
    }
}

juce::String Processor::midiReport (const juce::String& inName, const juce::String& outName) const
{
    juce::String s;
    s << appName << " " << VCE_VERSION << ", " << juce::SystemStats::getOperatingSystemName() << ", " << juce::PluginHostType().getHostDescription() << "\n"
      << "Input: " << inName << (engine.inputActive() ? " (open)" : " (not open)") << "\nOutput: " << outName << (engine.outputActive() ? " (open)" : " (not open)") << "\n"
      << "Device ID: " << (cfg.device == 16 ? juce::String ("Omni") : juce::String (cfg.device + 1)) << ", channel: " << cfg.channel + 1 << ", edit target: " << (cfg.part == sysex::singlePart ? juce::String ("Single") : "part " + juce::String (cfg.part + 1)) << "\n"
      << "Connection: " << linkText() << "\nStatus: " << (fetching() ? fetchStatus() : status) << "\nClock / active sensing received: " << engine.clocksIn.load() << "\n\n";
    const auto now = nowMs();
    for (auto& e : engine.recent (400))
    {
        s << juce::String (-(double) (now - e.time) / 1000.0, 2).paddedLeft (' ', 9) << (e.out ? " s  OUT  " : " s  IN   ")
          << juce::String::toHexString (e.head.data(), juce::jmin (e.size, (int) e.head.size())) << (e.size > (int) e.head.size() ? " ..." : "") << "  " << describe (e) << "\n";
    }
    return s;
}

void Processor::requestPatch()
{
    engine.send (sysex::requestSingle (cfg.device, sysex::editBuffer, cfg.part));
    engine.send (sysex::requestGlobal (cfg.device));
    setStatus ("Requested the current sound from the Virus");
}

Processor::Link Processor::link() const
{
    if (! engine.outputActive()) return Link::noPort;
    return lastReply != 0 ? Link::linked : Link::waiting;
}

void Processor::fetchBanks (int first, int last, bool onlyIncomplete)
{
    if (! engine.outputActive()) { setStatus ("Select a MIDI output first"); return; }
    fetchBank = first; fetchLast = last; fetchIncomplete = onlyIncomplete; fetchTotal = 0;
    startBank();
}

juce::String Processor::fetchStatus() const
{
    return fetchBank < 0 ? juce::String() : "Reading bank " + bankName (fetchBank) + ": " + juce::String ((int) fetched.count()) + " / 128";
}

void Processor::startBank()
{
    auto complete = [this] { for (int p = 0; p < PatchLibrary::programs; ++p) if (! library.get (fetchBank, p).used) return false; return true; };
    while (fetchIncomplete && fetchBank <= fetchLast && complete()) ++fetchBank;
    if (fetchBank > fetchLast)
    {
        fetchBank = -1;
        if (fetchTotal > 0) setStatus (juce::String (fetchTotal) + " sounds read from the Virus");
        return;
    }
    fetched.reset(); fetchOne = -1; fetchMissed = 0; fetchTime = nowMs();
    engine.send (sysex::requestBank (cfg.device, fetchBank + 1));
}

void Processor::askMissing()
{
    do ++fetchOne; while (fetchOne < PatchLibrary::programs && fetched[(size_t) fetchOne]);
    fetchTries = 0; fetchTime = nowMs();
    if (fetchOne < PatchLibrary::programs) engine.send (sysex::requestSingle (cfg.device, fetchBank + 1, fetchOne));
}

/** First the whole bank is requested; sounds that do not arrive that way are requested one by one. */
void Processor::updateFetch()
{
    if (fetchBank < 0) return;
    const auto waited = nowMs() - fetchTime;
    const bool single = fetchOne >= 0;
    if (! fetched.all() && fetchOne < PatchLibrary::programs)
    {
        if (! single) { if (waited >= fetchPatience) askMissing(); return; }
        if (fetched[(size_t) fetchOne]) { fetchMissed = 0; askMissing(); return; }
        if (waited < fetchPatience / 3) return;
        if (++fetchTries < 2) { fetchTime = nowMs(); engine.send (sysex::requestSingle (cfg.device, fetchBank + 1, fetchOne)); return; }
        if (++fetchMissed < 3 && fetched.any()) { askMissing(); return; }
    }

    if (fetched.none())                                  // banks E-H are optional on the synth
    {
        setStatus (fetchTotal > 0 ? juce::String (fetchTotal) + " sounds read; the Virus has no bank " + bankName (fetchBank)
                                  : "No answer for bank " + bankName (fetchBank) + ". Check the MIDI input, device ID and cables.");
        fetchBank = -1;
        return;
    }
    library.saveCache();
    fetchTotal += (int) fetched.count();
    ++fetchBank;
    startBank();
}

void Processor::setFromHardware (int id, int value)
{
    if (id >= NameFirst && id < NameFirst + 10) { const juce::ScopedLock sl (patchLock); base[(size_t) id] = (juce::uint8) value; return; }
    if (auto* p = byId[(size_t) id])
    {
        hw[(size_t) id] = juce::jlimit (p->def.min, p->def.max, value);
        setParam (*p, value);
    }
}

void Processor::handleInbound (const sysex::Bytes& b)
{
    if (b.empty()) return;
    if (b[0] == 0xf0)
    {
        const auto m = sysex::parse (b.data(), b.size());
        using T = sysex::Message;
        if (m.type != T::none) lastReply = juce::jmax (1u, nowMs());

        if (m.type == T::param)
        {
            if (m.page == 2) { if (byId[(size_t) (C + m.index)] != nullptr) setFromHardware (C + m.index, m.value); }
            else if (m.part == cfg.part) setFromHardware (m.page * 128 + m.index, m.value);
        }
        else if (m.type == T::badChecksum) setStatus ("Received a sound with a wrong checksum: ignored");
        else if (m.type == T::single)
        {
            if (m.bank == sysex::editBuffer)
            {
                if (m.program == cfg.part) { applyPatch (m.patch, false); setStatus ("Received \"" + patchName() + "\" from the Virus"); }
            }
            else if (m.bank <= PatchLibrary::banks && m.program < PatchLibrary::programs)
            {
                library.set (m.bank - 1, m.program, m.patch);
                if (m.bank - 1 == fetchBank) { fetched.set ((size_t) m.program); fetchTime = nowMs(); }
                if (m.bank - 1 == waitBank && m.program == waitProgram) { waitBank = -1; library.saveCache(); applyPatch (m.patch, true); }
            }
        }
        return;
    }

    if (b.size() < 2) return;
    const int type = b[0] & 0xf0, ch = b[0] & 15;
    if (type == 0x90 && b.size() > 2 && b[2] > 0) pushNoteHistory (b[2]);
    if ((type == 0x90 || type == 0x80) && b.size() > 2) engine.notes[(size_t) (b[1] & 127)] = type == 0x90 ? b[2] : (juce::uint8) 0;   // also keys played on the synth
    motion.midi (b.data(), b.size());
    if (ch != cfg.channel || b.size() < 3) return;
    // The Virus knobs can also transmit page A as controllers and page B as poly pressure
    if (type == 0xb0 && b[1] < 120) setFromHardware (A + b[1], b[2] & 127);
    if (type == 0xa0) setFromHardware (B + (b[1] & 127), b[2] & 127);
}

int Processor::tempo() const { return followsHost() ? juce::jlimit (minBpm, maxBpm, juce::roundToInt (hostBpm.load())) : minBpm + param (Tempo).get(); }

void Processor::setTempo (int bpm)
{
    auto& p = param (Tempo);
    p.beginChangeGesture(); setParam (p, bpm - minBpm); p.endChangeGesture();
}

void Processor::sendChanges()
{
    if (! engine.outputActive()) return;
    // Only top up a nearly empty queue, so fast knob moves collapse to their latest value
    for (size_t n = 0; n < all.size() && engine.queued() < 3; ++n)
    {
        auto* p = all[scan++ % all.size()];
        const int id = p->def.id, v = id == Tempo ? tempo() - minBpm : p->get();
        if (hw[(size_t) id].exchange (v) != v)
            engine.send (sysex::paramChange (cfg.device, id >> 7, id >= C ? 0 : cfg.part, id & 127, v));
    }
}

void Processor::timerCallback()
{
    if (restorePending.exchange (false))
    {
        juce::String i, o;
        { const juce::ScopedLock sl (patchLock); i = restoreIn; o = restoreOut; }
        lastReply = 0;
        const bool okIn = engine.openInput (i), okOut = engine.openOutput (o);
        if (! okIn || ! okOut) setStatus ("A saved MIDI port is missing or in use: check Hardware / Config");
        if (engine.outputActive())
        {
            if (cfg.pushOnLoad) { pushPatch(); engine.send (sysex::requestGlobal (cfg.device)); }
            else requestPatch();
        }
    }
    if (wantLastPorts.exchange (false)) useLastPorts();
    for (auto& m : engine.takeInbound()) handleInbound (m);
    const double now = juce::Time::getMillisecondCounterHiRes();
    motion.advance ((now - motionTime) / 1000.0);
    motionTime = now;
    if (autoRead && ! autoReadDone && lastReply != 0 && ! fetching())
    {
        autoReadDone = true;
        fetchBanks (0, PatchLibrary::banks - 1, true);
    }
    updateFetch();
    sendChanges();
}

void Processor::pushNoteHistory (int v)
{
    std::rotate (noteHistory.begin(), noteHistory.begin() + 1, noteHistory.end());
    noteHistory.back() = v;
}

void Processor::sendPlayed (const juce::MidiMessage& m)
{
    engine.sendNow (m);
    motion.midi (m.getRawData(), (size_t) m.getRawDataSize());
}

void Processor::playNote (int note, int vel)
{
    engine.notes[(size_t) (note & 127)] = (juce::uint8) vel;
    sendPlayed (vel > 0 ? juce::MidiMessage::noteOn (cfg.channel + 1, note, (juce::uint8) vel) : juce::MidiMessage::noteOff (cfg.channel + 1, note));
    if (vel > 0) pushNoteHistory (vel);
}
void Processor::sendController (int cc, int v) { sendPlayed (juce::MidiMessage::controllerEvent (cfg.channel + 1, cc, v)); }
void Processor::sendPitchBend (int v)          { sendPlayed (juce::MidiMessage::pitchWheel (cfg.channel + 1, v)); }

// ---------------------------------------------------------------------------------------------------- audio

void Processor::prepareToPlay (double sr, int block) { load.reset (sr, block); }

bool Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && (in.isDisabled() || in == juce::AudioChannelSet::stereo());
}

void Processor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    juce::AudioProcessLoadMeasurer::ScopedTimer st (load, buf.getNumSamples());

    engine.processHostMidi (midi, cfg.forwardHost, cfg.channel);
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm()) hostBpm = *bpm;

    for (int c = getTotalNumInputChannels(); c < buf.getNumChannels(); ++c) buf.clear (c, 0, buf.getNumSamples());
    const auto db = outputGain->get();
    buf.applyGain (db <= -60.0f ? 0.0f : juce::Decibels::decibelsToGain (db));
    for (int c = 0; c < juce::jmin (2, buf.getNumChannels()); ++c)
        level[c] = juce::jmax (buf.getMagnitude (c, 0, buf.getNumSamples()), level[c].load() * 0.92f);
}

// ---------------------------------------------------------------------------------------------------- state

void Processor::getStateInformation (juce::MemoryBlock& mb)
{
    const auto p = currentPatch();
    juce::ValueTree t ("VirusCEditor");
    t.setProperty ("patch", juce::Base64::toBase64 (p.data(), p.size()), nullptr);
    t.setProperty ("master", param (MasterVol).get(), nullptr);
    t.setProperty ("output", outputGain->get(), nullptr);
    t.setProperty ("bank", bank, nullptr);
    t.setProperty ("program", program, nullptr);
    {
        // A state saved before a restore has reached the timer must still name the restored ports
        const juce::ScopedLock sl (patchLock);
        t.setProperty ("midiIn", restorePending ? restoreIn : engine.inputId(), nullptr);
        t.setProperty ("midiOut", restorePending ? restoreOut : engine.outputId(), nullptr);
    }
    t.setProperty ("portsChosen", portsChosen.load(), nullptr);
    t.setProperty ("device", cfg.device, nullptr);
    t.setProperty ("channel", cfg.channel, nullptr);
    t.setProperty ("part", cfg.part, nullptr);
    t.setProperty ("forward", cfg.forwardHost, nullptr);
    t.setProperty ("push", cfg.pushOnLoad, nullptr);
    t.setProperty ("sync", cfg.syncHost, nullptr);
    t.setProperty ("page", uiTab == themeTab ? (int) configTab : uiTab, nullptr);
    t.setProperty ("detail", uiDetail ? 1 : 0, nullptr);
    t.setProperty ("scale", uiScale, nullptr);
    t.setProperty ("source", uiSource, nullptr);
    juce::MemoryOutputStream os (mb, false);
    t.writeToStream (os);
}

static std::optional<sysex::Patch> decodeSound (const juce::ValueTree& state)
{
    if (! state.hasType ("VirusCEditor")) return std::nullopt;
    const auto encoded = state["patch"].toString();
    juce::MemoryOutputStream os;
    sysex::Patch patch;
    if (! juce::Base64::convertFromBase64 (os, encoded) || os.getDataSize() != patch.size())
        return std::nullopt;
    std::copy_n ((const juce::uint8*) os.getData(), patch.size(), patch.begin());
    if (std::any_of (patch.begin(), patch.end(), [] (juce::uint8 byte) { return byte > 127; }))
        return std::nullopt;
    return patch;
}

void Processor::setStateInformation (const void* d, int n)
{
    if (d == nullptr || n <= 0) return;
    auto t = juce::ValueTree::readFromData (d, (size_t) n);
    if (! t.hasProperty ("patch")) return;
    // Finish validation before mutating the live patch or arming MIDI restore.
    const auto sound = decodeSound (t);
    if (! sound) return;
    applyPatch (*sound, false);
    const int master = t.getProperty ("master", 100);
    hw[MasterVol] = master;
    setParam (param (MasterVol), master);
    auto number = [&t] (const char* key, float fallback) { const float v = t.getProperty (key, fallback); return std::isfinite (v) ? v : fallback; };
    *outputGain = number ("output", 0.0f);
    bank = juce::jlimit (0, 7, (int) t.getProperty ("bank", 0));
    program = juce::jlimit (0, 127, (int) t.getProperty ("program", 0));
    cfg.device = juce::jlimit (0, 16, (int) t.getProperty ("device", 16));
    cfg.channel = juce::jlimit (0, 15, (int) t.getProperty ("channel", 0));
    const int part = t.getProperty ("part", sysex::singlePart);
    cfg.part = juce::isPositiveAndBelow (part, 16) ? part : sysex::singlePart;
    portsChosen = (bool) t.getProperty ("portsChosen", false);
    cfg.forwardHost = t.getProperty ("forward", true);
    cfg.pushOnLoad = t.getProperty ("push", true);
    cfg.syncHost = t.getProperty ("sync", true);
    const int oldTab = t.getProperty ("tab", 2);         // before oscillators and filters shared a tab
    uiTab = juce::jlimit (0, 6, (int) t.getProperty ("page", oldTab > 1 ? oldTab - 1 : oldTab));
    uiDetail = ((int) t.getProperty ("detail", 0) & 1) != 0;
    uiSource = juce::jlimit (1, 27, (int) t.getProperty ("source", (int) Motion::keyFollow));
    uiScale = juce::jlimit (0.75f, 3.0f, number ("scale", 1.5f));

    const juce::ScopedLock sl (patchLock);
    restoreIn = t["midiIn"].toString();
    restoreOut = t["midiOut"].toString();
    restorePending = true;
}

juce::AudioProcessorEditor* Processor::createEditor() { wantLastPorts = true; theme::open (dataFolder); return new Editor (*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new vce::Processor(); }
