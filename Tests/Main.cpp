#include <set>
#include "Editor.h"
#include <iostream>

using namespace vce;

static int failures = 0;
#define CHECK(x) do { if (! (x)) { ++failures; std::cout << "FAIL line " << __LINE__ << ": " #x "\n"; } } while (0)

static std::vector<sysex::Bytes> drain (Processor& p, int blocks)       // collects what the plugin sends through the host MIDI output
{
    std::vector<sysex::Bytes> r;
    juce::AudioBuffer<float> a (2, 64); juce::MidiBuffer m;
    for (int i = 0; i < blocks; ++i)
    {
        p.tick(); juce::Thread::sleep (10);
        m.clear(); a.clear(); p.processBlock (a, m);
        for (auto e : m) r.emplace_back (e.data, e.data + e.numBytes);
    }
    return r;
}

static void setValue (Processor& p, int id, int v) { auto& q = p.param (id); q.setValueNotifyingHost (q.convertTo0to1 ((float) v)); }

static void feed (Processor& p, const sysex::Bytes& b)
{
    juce::AudioBuffer<float> a (2, 64); juce::MidiBuffer m; m.addEvent (b.data(), (int) b.size(), 0);
    a.clear(); p.processBlock (a, m); p.tick();
}

/** A pretend Virus with four banks: whole banks arrive with gaps, and the gaps are requested one by one. */
static void reading (const juce::File& tmp)
{
    const auto file = tmp.getChildFile ("read.syx"); file.deleteFile();
    int bankRequests = 0, singleRequests = 0;
    auto run = [&] (Processor& p)
    {
        p.fetchPatience = 150; p.setInput (MidiEngine::hostPort); p.setOutput (MidiEngine::hostPort);
        for (int i = 0; i < 1500; ++i)
        {
            for (auto& m : drain (p, 1))
            {
                if (m.size() < 9) continue;
                auto sound = p.currentPatch();
                auto reply = [&] (int bank, int prog) { sysex::setName (sound, "B" + juce::String (bank) + " " + juce::String (prog)); feed (p, sysex::singleDump (16, bank, prog, sound)); };
                if (m[6] == 0x30 && m[7] == 0) reply (0, 0x40);
                if (m[6] == 0x30 && m[7] >= 1 && m[7] <= 4) { ++singleRequests; reply (m[7], m[8]); }
                if (m[6] == 0x32) { ++bankRequests; if (m[7] <= 4) for (int n = 0; n < 128; ++n) if (m[7] != 2 || n % 40 != 7) reply (m[7], n); }
            }
            if (i > 20 && ! p.fetching()) break;
        }
    };
    {
        Processor p (file); run (p);
        for (int b = 0; b < 4; ++b) for (int n = 0; n < 128; ++n) CHECK (sysex::name (p.library.get (b, n).patch) == "B" + juce::String (b + 1) + " " + juce::String (n));
        CHECK (! p.library.get (4, 0).used && ! p.fetching()); CHECK (bankRequests == 5 && singleRequests == 4); CHECK (p.status.startsWith ("512 sounds read"));
        p.selectProgram (1, 7); CHECK (p.patchName() == "B2 7");
    }
    bankRequests = 0;                                    // the next time only the bank that is missing is tried
    Processor q (file); run (q); CHECK (bankRequests == 1 && q.library.get (3, 127).used);
}

static void protocol (const juce::File& tmp)
{
    CHECK ((sysex::paramChange (16, 0, 0x40, 40, 100) == sysex::Bytes { 0xf0, 0, 0x20, 0x33, 1, 0x10, 0x70, 0x40, 40, 100, 0xf7 }));
    CHECK ((sysex::requestSingle (16, 0, 0x40) == sysex::Bytes { 0xf0, 0, 0x20, 0x33, 1, 0x10, 0x30, 0, 0x40, 0xf7 }));
    for (size_t i = 1; i < defs().size(); ++i) CHECK (defs()[i].id > defs()[i - 1].id);   // sorted, so no duplicates
    for (auto& d : defs()) { auto l = items (d.fmt); CHECK (d.def >= d.min && d.def <= d.max); CHECK (l.isEmpty() || l.size() > d.max); }

    Processor p (tmp.getChildFile ("lib.syx")); p.autoRead = false;
    sysex::Patch x {};
    for (size_t i = 0; i < 256; ++i) x[i] = (juce::uint8) ((i * 7) & 127);
    sysex::setName (x, "Test Sound");
    auto d = sysex::singleDump (16, 0, 0x40, x);
    CHECK (d.size() == 267);
    auto m = sysex::parse (d.data(), d.size());
    CHECK (m.type == sysex::Message::single && m.patch == x);
    // A checksummed dump without F7 must not be mistaken for a checksum-free dump.
    CHECK (sysex::parse (d.data(), d.size() - 1).type == sysex::Message::none);
    auto unterminated = sysex::paramChange (16, 0, 0x40, 40, 100);
    unterminated.back() = 0;
    CHECK (sysex::parse (unterminated.data(), unterminated.size()).type == sysex::Message::none);
    d[50] ^= 1; CHECK (sysex::parse (d.data(), d.size()).type == sysex::Message::badChecksum);

    // nothing leaves without an output; opening one asks for the current sound
    setValue (p, Cut1, 20); CHECK (drain (p, 5).empty());
    p.setInput (MidiEngine::hostPort); p.setOutput (MidiEngine::hostPort);
    auto out = drain (p, 30);
    CHECK (out.size() == 2 && out[0] == sysex::requestSingle (16, 0, 0x40) && out[1] == sysex::requestGlobal (16));
    CHECK (p.link() == Processor::Link::waiting);

    // the reply is applied and not echoed
    for (auto& def : defs()) if (def.id < C) x[(size_t) def.id] = (juce::uint8) juce::jlimit (def.min, def.max, (int) x[(size_t) def.id]);
    feed (p, sysex::singleDump (16, 0, 0x40, x));
    CHECK (p.link() == Processor::Link::linked);
    CHECK (p.patchName() == "Test Sound"); CHECK (p.currentPatch() == x); CHECK (! p.edited());
    CHECK (drain (p, 20).empty());

    // one edit = one parameter change, on both pages
    setValue (p, Cut1, 99); setValue (p, O3Vol, 33);
    out = drain (p, 20);
    CHECK (out.size() == 2);
    CHECK (std::find (out.begin(), out.end(), sysex::paramChange (16, 0, 0x40, 40, 99)) != out.end());
    CHECK (std::find (out.begin(), out.end(), sysex::paramChange (16, 1, 0x40, 42, 33)) != out.end());
    CHECK (p.edited());

    // knob turned on the synth: SysEx and controller form
    feed (p, sysex::paramChange (16, 0, 0x40, 42, 77)); CHECK (p.param (Res1).get() == 77);
    feed (p, { 0xb0, 43, 55 });                         CHECK (p.param (Res2).get() == 55);
    CHECK (drain (p, 20).empty());

    // stored bank dumps land in the library; selecting one sends it to the edit buffer
    for (int i = 0; i < 128; ++i) { auto y = x; sysex::setName (y, "Snd " + juce::String (i)); feed (p, sysex::singleDump (16, 1, i, y)); }
    CHECK (p.library.get (0, 127).used); CHECK (p.patchName() == "Test Sound");
    drain (p, 5);
    p.selectProgram (0, 5); CHECK (p.patchName() == "Snd 5");
    out = drain (p, 30);
    CHECK (out.size() == 1 && sysex::parse (out[0].data(), out[0].size()).patch == p.currentPatch());

    // state round trip, library cache and file import
    juce::MemoryBlock mb; p.getStateInformation (mb);
    Processor q (tmp.getChildFile ("lib2.syx")); q.setStateInformation (mb.getData(), (int) mb.getSize());
    CHECK (q.currentPatch() == p.currentPatch()); CHECK (q.program == 5);
    out = drain (q, 60);
    CHECK (out.size() == 2 && sysex::parse (out[0].data(), out[0].size()).type == sysex::Message::single);
    auto f = tmp.getChildFile ("bank.syx"); CHECK (p.library.exportBank (f, 0));
    CHECK (q.library.importFile (f, 3, 0).imported == 128); CHECK (sysex::name (q.library.get (3, 9).patch) == "Snd 9");
    CHECK (PatchLibrary (tmp.getChildFile ("lib2.syx")).get (3, 100).used);

    // The saved state above selects program 5 and sends a patch through the host on restore.
    // Invalid data must neither change the program nor schedule any MIDI output.
    {
        auto state = juce::ValueTree::readFromData (mb.getData(), mb.getSize());
        const auto encoded = state["patch"].toString();
        // early versions saved the same properties under another type name; those projects must still open
        {
            juce::ValueTree older ("OlderVersion");
            older.copyPropertiesFrom (state, nullptr);
            juce::MemoryOutputStream stream;
            older.writeToStream (stream);
            Processor target (tmp.getChildFile ("older-restore.syx"));
            target.setStateInformation (stream.getData(), (int) stream.getDataSize());
            CHECK (target.program == (int) state["program"] && target.currentPatch() == p.currentPatch());
        }
        auto damaged = p.currentPatch();
        damaged[0] = 0xff;
        const auto highBit = juce::Base64::toBase64 (damaged.data(), damaged.size());
        for (const auto& bad : { juce::String ("AA=="), encoded + "!!!!", highBit })
        {
            state.setProperty ("patch", bad, nullptr);
            juce::MemoryOutputStream stream;
            state.writeToStream (stream);
            Processor target (tmp.getChildFile ("invalid-restore.syx"));
            const auto before = target.currentPatch();
            target.setStateInformation (stream.getData(), (int) stream.getDataSize());
            CHECK (target.program == 0 && target.currentPatch() == before);
            CHECK (drain (target, 5).empty());
            CHECK (! target.engine.outputActive());
        }
    }

    // soft knobs: destination and name belong to the sound, the mode to the synth
    setValue (p, SK1Dest, 94); setValue (p, SK2Name, 12); setValue (p, SK2Mode, 1);
    out = drain (p, 20); CHECK (out.size() == 3);
    for (auto& want : { sysex::paramChange (16, 1, 0x40, 62, 94), sysex::paramChange (16, 1, 0x40, 52, 12), sysex::paramChange (16, 2, 0, 111, 1) }) CHECK (std::find (out.begin(), out.end(), want) != out.end());
    CHECK (p.param (SK1Dest).text() == "PhaserMix" && p.param (SK2Name).text() == "Cutoff" && p.currentPatch()[128 + 62] == 94);
    feed (p, sysex::paramChange (16, 2, 0, 110, 2)); CHECK (p.param (SK1Mode).get() == 2); CHECK (drain (p, 10).empty());
    reading (tmp);

    // two instances share the library file: neither may lose what the other stored
    {
        const auto shared = tmp.getChildFile ("shared.syx"); shared.deleteFile();
        PatchLibrary one (shared), two (shared);
        auto a = p.currentPatch(), b = a, c = a; sysex::setName (a, "One"); sysex::setName (b, "Two"); sysex::setName (c, "Newer");
        one.set (0, 1, a); one.saveCache(); two.set (7, 127, b); two.saveCache();
        CHECK (sysex::name (two.get (0, 1).patch) == "One");
        two.set (0, 1, c); two.saveCache(); one.set (3, 3, a); one.saveCache();
        PatchLibrary after (shared);
        CHECK (sysex::name (after.get (0, 1).patch) == "Newer" && sysex::name (after.get (7, 127).patch) == "Two" && sysex::name (after.get (3, 3).patch) == "One");
    }

    // the ports that were chosen last are used by a new instance, but not by one that has its own; the monitor tells what happened
    {
        const auto ports = tmp.getChildFile ("ports.json"); ports.deleteFile();
        auto open = [&tmp] (Processor& x) { std::unique_ptr<juce::AudioProcessorEditor> ed (x.createEditor()); x.tick(); juce::ignoreUnused (tmp); };
        Processor n (tmp.getChildFile ("lib6.syx")); n.autoRead = false; open (n); CHECK (n.engine.inputId().isEmpty() && n.linkText() == "No MIDI output selected" && n.engine.recent (9).empty());
        n.choosePort (false, MidiEngine::hostPort); CHECK (n.linkText().startsWith ("No MIDI input"));
        n.choosePort (true, "gone"); CHECK (n.linkText().startsWith ("The MIDI input does not open"));
        n.choosePort (true, MidiEngine::hostPort); CHECK (n.linkText().startsWith ("Ports are open")); drain (n, 30);
        Processor o (tmp.getChildFile ("lib6.syx")); o.autoRead = false; o.tick(); CHECK (! o.engine.outputActive());              // not before there is an editor
        open (o); CHECK (o.engine.inputId() == MidiEngine::hostPort && o.engine.outputActive());
        const auto sent = drain (o, 30); CHECK (! sent.empty()); for (auto& m : sent) CHECK (m[6] == 0x30 || m[6] == 0x35);         // it asks, and does not overwrite the sound
        Processor none (tmp.getChildFile ("lib6.syx")); none.autoRead = false; none.choosePort (false, ""); none.choosePort (true, "");
        juce::MemoryBlock st; none.getStateInformation (st); n.choosePort (false, MidiEngine::hostPort);
        Processor again (tmp.getChildFile ("lib6.syx")); again.autoRead = false; again.setStateInformation (st.getData(), (int) st.getSize()); open (again); CHECK (! again.engine.outputActive());

        feed (o, sysex::paramChange (16, 0, 0x40, 40, 95)); CHECK (o.linkText() == "Virus is responding");
        CHECK (! o.engine.recent (1)[0].out && o.describe (o.engine.recent (1)[0]).startsWith ("Page A 40 = 95  ") && ! o.describe (o.engine.recent (1)[0]).contains ("ignored"));
        feed (o, sysex::paramChange (16, 0, 2, 40, 95)); CHECK (o.describe (o.engine.recent (1)[0]).contains ("part 3, ignored"));
        feed (o, { 0xb0, 7, 100 }); CHECK (o.describe (o.engine.recent (1)[0]) == "Controller ch 1  7 = 100");
        feed (o, sysex::singleDump (16, 1, 12, o.currentPatch())); CHECK (o.describe (o.engine.recent (1)[0]) == "Sound A12, 267 bytes");
        {
            setValue (o, Res1, 99); drain (o, 5); o.uiTab = configTab;
            std::unique_ptr<juce::AudioProcessorEditor> ed (o.createEditor()); o.setStatus ("The MIDI log is on the clipboard: paste it into a message or bug report");
            auto f = tmp.getChildFile ("monitor.png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f), os);
        }
        for (int i = 0; i < 500; ++i) feed (o, { 0xb0, 7, (juce::uint8) (i & 127) });
        CHECK (o.engine.recent (1000).size() == 400); const auto report = o.midiReport ("x", "y"); CHECK (report.contains ("IN   b0 07 73") && report.contains ("Virus is responding"));
        ports.deleteFile();
        auto bare = sysex::singleDump (16, 1, 5, o.currentPatch()); bare.erase (bare.end() - 2);                                     // the manual calls the checksum optional
        CHECK (bare.size() == 266 && sysex::parse (bare.data(), bare.size()).type == sysex::Message::single);
    }

    // damaged input is refused instead of being used as an index
    {
        auto bad = sysex::paramChange (16, 2, 0, 5, 1); bad[8] = 0xff; CHECK (sysex::parse (bad.data(), bad.size()).type == sysex::Message::none); feed (p, bad);
        auto dump = sysex::singleDump (16, 1, 0, p.currentPatch()); dump[8] = 0xf0; CHECK (sysex::parse (dump.data(), dump.size()).type == sysex::Message::none); feed (p, dump);
        for (size_t n = 0; n < 12; ++n) { auto part = sysex::paramChange (16, 0, 0x40, 40, 1); part.resize (juce::jmin (n, part.size())); sysex::parse (part.data(), part.size()); }
        juce::Random r (1);
        for (int i = 0; i < 20000; ++i)
        {
            sysex::Bytes x { 0xf0, 0x00, 0x20, 0x33, 0x01 }; const int len = r.nextInt (300);
            for (int k = 0; k < len; ++k) x.push_back ((juce::uint8) (k == 1 && r.nextBool() ? 0x70 + r.nextInt (3) : r.nextInt (256)));
            x.push_back (0xf7);
            const auto m = sysex::parse (x.data(), x.size()); CHECK (m.index < 128 && m.value < 128 && m.program < 128 && m.bank < 128);
        }
        Processor s (tmp.getChildFile ("lib5.syx")); juce::MemoryBlock st; s.getStateInformation (st);
        auto t = juce::ValueTree::readFromData (st.getData(), st.getSize());
        t.setProperty ("scale", std::numeric_limits<double>::quiet_NaN(), nullptr); t.setProperty ("output", std::numeric_limits<double>::infinity(), nullptr);
        juce::MemoryBlock broken; { juce::MemoryOutputStream os (broken, false); t.writeToStream (os); }
        s.setStateInformation (broken.getData(), (int) broken.getSize()); CHECK (std::isfinite (s.uiScale) && std::isfinite (s.outputGain->get()));
        for (int cut = 0; cut < (int) st.getSize(); cut += 7) s.setStateInformation (st.getData(), cut);
    }

    // tempo: the synth follows the host, the sound keeps its own tempo
    {
        Processor t (tmp.getChildFile ("lib4.syx")); t.setOutput (MidiEngine::hostPort); drain (t, 30);
        auto tempoMsg = [] (int bpm) { return sysex::paramChange (16, 1, 0x40, Tempo & 127, bpm - 63); };
        t.setTempo (100); out = drain (t, 10); CHECK (out.size() == 1 && out[0] == tempoMsg (100));
        const auto before = t.currentPatch();
        t.hostBpm = 139.6; out = drain (t, 10); CHECK (out.size() == 1 && out[0] == tempoMsg (140)); CHECK (t.tempo() == 140);
        CHECK (drain (t, 10).empty()); CHECK (t.currentPatch() == before);
        t.hostBpm = 40.0; out = drain (t, 10); CHECK (out.size() == 1 && out[0] == tempoMsg (63));
        t.hostBpm = 250.0; out = drain (t, 10); CHECK (out.size() == 1 && out[0] == tempoMsg (190));
        t.pushPatch(); out = drain (t, 30); CHECK (out.size() == 2 && out[1] == tempoMsg (190));      // a new sound does not break the sync
        t.cfg.syncHost = false; out = drain (t, 10); CHECK (out.size() == 1 && out[0] == tempoMsg (100));
        juce::MemoryBlock st; t.getStateInformation (st);
        Processor u (tmp.getChildFile ("lib4.syx")); u.setStateInformation (st.getData(), (int) st.getSize()); CHECK (! u.cfg.syncHost && u.tempo() == 100);
    }

    // host notes are forwarded on the configured channel when the synth has its own input port
    Processor h (tmp.getChildFile ("lib3.syx")); h.cfg.channel = 4; h.setOutput (MidiEngine::hostPort); drain (h, 30);
    feed (h, { 0x90, 60, 100 });
    out = drain (h, 5);
    CHECK (out.size() == 1 && (out[0] == sysex::Bytes { 0x94, 60, 100 }));
}

static void themes (const juce::File& dir)
{
    dir.getChildFile ("theme.json").deleteFile();
    theme::open (dir);
    CHECK (theme::palette() == theme::builtIn()[0]);
    for (auto& p : theme::builtIn()) CHECK (theme::fromJson (theme::toJson (p)) == p);
    auto mine = theme::builtIn()[2]; mine.name = "My / theme"; mine.colours[3] = juce::Colour (0xff123456);
    const auto f = theme::fileFor (mine.name); f.deleteFile();
    CHECK (f.isAChildOf (dir)); CHECK (theme::save (f, mine)); CHECK (theme::load (f) == mine); f.deleteFile();
    CHECK (! theme::fromJson ("not a theme")); CHECK (! theme::fromJson ("{}"));
    CHECK (! theme::fromJson (theme::toJson (mine).replace ("#123456", "#12zz56")));
    {
        auto old = theme::fromJson (theme::toJson (theme::builtIn()[0]).replace ("\"marker\"", "\"unknown\""));   // a file from before the modulation dot
        CHECK (old && *old == theme::builtIn()[0]);
    }
    CHECK (theme::fromJson (theme::toJson (mine).replace ("\"panel\"", "\"other\"")));           // a missing colour gets the default
}

static void modulations (const juce::File& dir)
{
    CHECK (numModTargets() == items (Fmt::modDst).size());
    for (int i = 1; i < numModTargets(); ++i) CHECK (modTarget (i) > 0 && modTarget (i) < 256);
    Processor p (dir.getChildFile ("mod.syx"));
    auto at = [&p] (int id) { return modulation (p)[(size_t) id]; };
    for (auto& m : modulation (p)) CHECK (! m.active());                                        // the init sound has none
    setValue (p, L2Cut1, 80); CHECK (at (Cut1).active() && juce::approximatelyEqual (at (Cut1).hi, 0.25f) && juce::approximatelyEqual (at (Cut1).lo, -0.25f));
    CHECK (at (Cut1).sources == "Lfo 2 +16"); CHECK (! at (Cut2).active());
    setValue (p, M1Dst, 26); setValue (p, M1Amt, 32); CHECK (! at (Res1).active());             // no source yet
    setValue (p, M1Src, 3); CHECK (at (Res1).sources == "ModWheel -32" && juce::exactlyEqual (at (Res1).hi, 0.0f) && juce::approximatelyEqual (at (Res1).lo, -0.5f));
    setValue (p, L3Amt, 10); setValue (p, L3Dest, 4); CHECK (at (O1PW).active() && at (O2PW).active() && ! at (O1Semi).active());
    setValue (p, Env2, 127); CHECK (juce::approximatelyEqual (at (Cut2).hi, 1.0f)); setValue (p, F2Pol, 0); CHECK (juce::approximatelyEqual (at (Cut2).lo, -1.0f));
}

static void motions (const juce::File& dir)
{
    Processor p (dir.getChildFile ("motion.syx")); p.autoRead = false;
    auto& m = p.motion;
    auto send = [&m] (int a, int b, int c) { const juce::uint8 d[] { (juce::uint8) a, (juce::uint8) b, (juce::uint8) c }; m.midi (d, 3); };
    auto run = [&m] (double s) { for (; s > 0; s -= 0.005) m.advance (0.005); };
    auto now = [&p] (int id) { const auto map = modulation (p); for (size_t i = 0; i < 256; ++i) p.motion.offset[i] = map[i].live ? map[i].now : 0.0f; return map[(size_t) id].now; };

    // filter envelope: up to the peak, down to the sustain level, back after the release
    for (auto [id, v] : std::initializer_list<std::pair<int, int>> { { Env1, 64 }, { FA, 80 }, { FD, 60 }, { FS, 64 }, { FR, 60 }, { AS, 127 }, { AR, 70 } }) setValue (p, id, v);
    CHECK (! m.playing() && juce::exactlyEqual (now (Cut1), 0.0f) && ! modulation (p)[Cut1].live);
    send (0x90, 60, 100);
    float peak = 0, last = 0; int steps = 0;
    for (; steps < 2000 && now (Cut1) >= last; ++steps) { last = now (Cut1); peak = juce::jmax (peak, last); m.advance (0.005); }
    CHECK (std::abs (peak - 64 / 127.0f) < 0.02f); CHECK (std::abs (steps * 0.005 - Motion::seconds (80 / 127.0f)) < 0.03);
    run (4); CHECK (std::abs (now (Cut1) - 64 / 127.0f * 64 / 127.0f) < 0.01f);
    setValue (p, F1Pol, 0); CHECK (now (Cut1) < -0.2f); setValue (p, F1Pol, 1);
    send (0xb0, 64, 127); send (0x80, 60, 0); run (1); CHECK (m.playing() && now (Cut1) > 0.2f);           // held by the pedal
    send (0xb0, 64, 0); run (6); CHECK (! m.playing() && juce::exactlyEqual (now (Cut1), 0.0f));

    // velocity raises the envelope amount, which raises the cutoff further
    send (0x90, 60, 127); run (4); const float plain = now (Cut1);
    setValue (p, VEnv1, 96); now (Cut1); CHECK (now (Env1) > 0.4f); CHECK (now (Cut1) > plain * 1.5f); setValue (p, VEnv1, 64);
    send (0xb0, 120, 0); CHECK (! m.playing());

    // LFO: both directions; one 1/4 cycle lasts a beat; env mode runs once
    setValue (p, Env1, 0); setValue (p, L2Cut1, 127); setValue (p, L2Shape, 0); setValue (p, L2Trig, 1); setValue (p, L2Clk, 5); p.setTempo (120);
    CHECK (juce::approximatelyEqual (m.lfoHz (1, 60), 2.0));
    send (0x90, 60, 100); m.advance (0.125); CHECK (now (Cut1) > 0.9f); m.advance (0.25); CHECK (now (Cut1) < -0.9f); m.advance (0.125); CHECK (std::abs (now (Cut1)) < 0.02f);
    setValue (p, L2Env, 1); setValue (p, L2Shape, 2); send (0x90, 60, 100); CHECK (now (Cut1) > 0.9f); m.advance (0.25); CHECK (std::abs (now (Cut1) - 0.49f) < 0.03f);
    run (1); CHECK (juce::exactlyEqual (now (Cut1), 0.0f)); setValue (p, L2Env, 0);

    // every note starts the LFOs afresh, whatever the key trigger, LFO mode and key mode are
    setValue (p, L2Trig, 0); setValue (p, L2Shape, 0);
    for (int key : { 0, 1, 2, 3, 4, 5 }) for (int mono : { 0, 1 })
    {
        setValue (p, KeyMode, key); setValue (p, L2Mode, mono);
        for (int note : { 60, 64, 64, 67 })              // legato, and the same key twice
        {
            send (0x90, note, 100); CHECK (std::abs (now (Cut1)) < 0.01f);
            m.advance (0.125); CHECK (now (Cut1) > 0.9f); m.advance (0.06);
        }
        if (key == 0) { send (0x80, 67, 0); const float older = now (Cut1); CHECK (mono ? std::abs (older - 0.729f) < 0.02f : older < -0.9f); }    // in poly the older key has an LFO of its own, 0.74 cycles on
        send (0xb0, 120, 0);
    }
    setValue (p, KeyMode, 0); setValue (p, L2Mode, 0);
    setValue (p, L2Trig, 64); send (0x90, 60, 100); m.advance (0.125); CHECK (now (Cut1) < -0.9f);      // starts halfway when the trigger says so
    send (0xb0, 120, 0); setValue (p, L2Trig, 1);

    // symmetry bends every shape in its own way, and the dot follows: falling or rising sawtooth, pulse width, decay
    {
        auto at = [&] (int shape, int sym, double phase) { setValue (p, L2Shape, shape); setValue (p, L2Sym, sym); send (0xb0, 120, 0); send (0x90, 60, 100); m.advance (phase / 4); m.advance (phase / 4); return now (Cut1); };
        CHECK (std::abs (at (1, 64, 0.25) - 1) < 0.02f); CHECK (std::abs (at (1, 127, 0.25) - 0.5f) < 0.02f); CHECK (std::abs (at (1, 0, 0.25) - 0.5f) < 0.02f);
        CHECK (std::abs (at (1, 127, 0.4) - 0.8f) < 0.02f); CHECK (std::abs (at (1, 0, 0.4) - 0.2f) < 0.03f);
        CHECK (at (3, 64, 0.6) < -0.9f); CHECK (at (3, 96, 0.6) > 0.9f); CHECK (at (3, 32, 0.4) < -0.9f);
        CHECK (std::abs (at (2, 64, 0.3) - 0.4f) < 0.02f); CHECK (at (2, 0, 0.3) < -0.5f); CHECK (at (2, 127, 0.3) > 0.9f);
        CHECK (std::abs (at (0, 64, 0.125) - 0.707f) < 0.02f); CHECK (std::abs (at (0, 0, 0.125) - 0.5f) < 0.02f); CHECK (at (0, 127, 0.125) > 0.9f);
        setValue (p, M6Src, 3); setValue (p, M6Dst, 51); setValue (p, M6Amt, 127); CHECK (modTarget (51) == L2Sym);          // the symmetry can be modulated too
        at (3, 64, 0.6); send (0xb0, 1, 127); now (Cut1); CHECK (now (Cut1) > 0.9f); send (0xb0, 1, 0); setValue (p, M6Src, 0); setValue (p, M6Dst, 0); setValue (p, M6Amt, 64);
        for (int s = 0; s < 68; ++s)
        {
            float top = 0, plain = 0;                    // the sketches of the ROM waves go slightly over 1 and are limited later; symmetry must not add to that
            for (int i = 0; i <= 2000; ++i) plain = juce::jmax (plain, std::abs (theme::lfoWave (s, (float) i / 1000.0f)));
            for (int sym = 0; sym < 128; sym += 9) for (int i = 0; i <= 50; ++i) top = juce::jmax (top, std::abs (theme::lfoWave (s, (float) i / 25.0f, (float) (sym - 64) / 64.0f)));
            CHECK (top <= juce::jmax (1.0f, plain) + 0.01f); CHECK (s >= 6 || plain <= 1.001f);
        }
        // env mode: one cycle from and to zero, to one side only, also on the ring around the knob
        setValue (p, L2Env, 1); CHECK (modulation (p)[Cut1].lo >= 0 && modulation (p)[Cut1].hi > 0.9f);
        for (int sym : { 0, 32, 64, 96, 127 }) { const float first = at (1, sym, 0.0), v = at (1, sym, 0.5); CHECK (first < 0.02f && v > 0.3f); }
        setValue (p, L2Env, 0); CHECK (modulation (p)[Cut1].lo < -0.9f);
        setValue (p, L2Sym, 64);
    }
    for (int s = 0; s < 68; ++s) { setValue (p, L2Shape, s); for (int i = 0; i < 40; ++i) { m.advance (0.02); const float v = now (Cut1); CHECK (v >= -1 && v <= 1); } }
    send (0xb0, 120, 0);

    // key modes: the display goes back to a key that is still down; hold keeps sounding until the next chord
    setValue (p, L2Cut1, 64); setValue (p, M1Src, 26); setValue (p, M1Dst, 24); setValue (p, M1Amt, 127);
    for (int mode : { 0, 1, 3 }) { setValue (p, KeyMode, mode); send (0x90, 48, 90); send (0x90, 72, 90); const float hi = now (Cut1); send (0x80, 72, 0); CHECK (hi > 0 && now (Cut1) < 0); send (0xb0, 120, 0); }
    setValue (p, KeyMode, 5); send (0x90, 48, 90); send (0x80, 48, 0); run (3); CHECK (m.playing()); send (0x90, 72, 90); CHECK (now (Cut1) > 0);
    send (0xb0, 123, 0); run (3); CHECK (! m.playing());

    // keys played on the synth or in the host arrive here as well
    setValue (p, KeyMode, 0); feed (p, { 0x90, 62, 100 }); CHECK (m.playing() && p.engine.notes[62] == 100); feed (p, { 0x80, 62, 0 }); CHECK (p.engine.notes[62] == 0);
    CHECK (p.param (Cut1).get() == 127);                 // the setting itself never moves
}

static void screenshots (const juce::File& dir)
{
    Processor p (dir.getChildFile ("shot.syx"));
    for (int i = 0; i < 128; ++i) if (i % 5 != 4) { auto y = p.currentPatch(); sysex::setName (y, "Demo " + juce::String (i)); y[Cat1] = (juce::uint8) (i % 13); p.library.set (2, i, y); }
    // values as shown in the mockup
    auto y = p.currentPatch(); sysex::setName (y, "Dark Star Lead");
    for (auto [id, v] : std::initializer_list<std::pair<int, int>> { { O1Shape, 64 }, { O2Shape, 0 }, { O2Wave, 7 }, { O3Mode, 4 }, { RingVol, 45 }, { O2FM, 64 }, { SubVol, 45 }, { O1PW, 64 }, { O2PW, 64 }, { NoiseVol, 64 },
             { Cut1, 48 }, { Cut2, 88 }, { Res1, 70 }, { Res2, 70 }, { F1Mode, 2 }, { F2Mode, 2 }, { FD, 0 }, { FS, 64 }, { FR, 35 }, { AD, 60 }, { AS, 20 }, { AR, 0 }, { O3Vol, 110 }, { L1Shape, 2 }, { SatCurve, 2 }, { OscVol, 90 }, { L2Cut1, 80 }, { L1PW, 78 }, { VRes1, 84 }, { VRes2, 84 }, { L2Pan, 90 }, { M1Src, 3 }, { M1Dst, 80 - 12 }, { M1Amt, 90 }, { M2Src, 21 }, { M2Dst1, 24 }, { M2Amt1, 40 }, { M3Src, 24 }, { M3Dst1, 16 }, { M3Amt1, 127 }, { L2Shape, 0 },
             { DlyMode, 2 }, { DistCurve, 2 }, { DistInt, 50 }, { ChoMix, 30 }, { PhMix, 1 }, { Cat1, 1 }, { Cat2, 6 }, { Tempo, 65 }, { SK1Dest, 27 }, { SK2Dest, 22 } }) y[(size_t) id] = (juce::uint8) v;
    p.library.set (2, 1, y); p.selectProgram (2, 1);
    p.noteHistory = { 40, 60, 45, 85, 115, 38, 42, 80, 105, 20, 40, 45, 100, 45, 40, 90, 60 };
    p.level[0] = p.level[1] = 0.25f;

    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto& s = dynamic_cast<Editor&> (*ed).surface;
    std::set<int> reachable { FiltSel };                 // set by the 1 / 2 / 1+2 buttons, which are not bound controls
    std::function<void (juce::Component&)> visit = [&] (juce::Component& c)
    {
        if (! c.isVisible()) return;
        if (auto* b = dynamic_cast<Bound*> (&c)) reachable.insert (b->p.def.id);
        for (auto* k : c.getChildren()) visit (*k);
    };
    for (int t = 0; t <= numTabs; ++t)                   // the extra round shows the details of the main page
    {
        p.uiDetail = t == numTabs;
        s.showTab (t == numTabs ? mainTab : t);
        visit (s);
        auto f = dir.getChildFile ("tab" + juce::String (t) + ".png"); f.deleteFile();
        juce::FileOutputStream os (f);
        juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f), os);
    }
    for (int m : { 1, 2 })                               // delay and reverb show different controls
    {
        p.param (DlyMode).setValueNotifyingHost (p.param (DlyMode).convertTo0to1 ((float) m));
        s.showTab (fxTab); visit (s);
        const int id = m == 1 ? DlyShape : DlyDepth;
        const int last = m == 1 ? 5 : 3;
        auto page = makePage (fxTab, p);
        Selector* selector = nullptr;
        for (auto* child : page->getChildren())
            if (auto* box = dynamic_cast<Selector*> (child); box && box->isVisible() && box->p.def.id == id) selector = box;
        CHECK (selector != nullptr);
        if (selector == nullptr) continue;
        const auto options = selector->menuItems();
        CHECK (options.size() == last + 1);
        const int saved = selector->value();
        setValue (p, id, 127);
        CHECK (selector->value() == 127 && selector->valueString() == options[last]);
        const auto now = juce::Time::getCurrentTime();
        const juce::MouseEvent event (juce::Desktop::getInstance().getMainMouseSource(), {}, {}, 1.0f, 0, 0, 0, 0, selector, selector, now, {}, now, 1, false);
        juce::MouseWheelDetails wheel {};
        wheel.deltaY = 1.0f;
        selector->mouseWheelMove (event, wheel);
        CHECK (selector->value() == last - 1);
        wheel.deltaY = -1.0f;
        selector->mouseWheelMove (event, wheel);
        selector->mouseWheelMove (event, wheel);
        CHECK (selector->value() == last);
        setValue (p, id, saved);
    }
    for (auto& d : defs())
    {
        if (reachable.count (d.id) == 0) std::cout << "No control for: " << d.name << "\n";
        CHECK (reachable.count (d.id) == 1);
        CHECK (p.param (d.id).isAutomatable());
    }
    std::cout << defs().size() << " parameters checked\n";

    CHECK (theme::builtIn().size() == 13);
    // the theme maker, and the main page in every built-in theme
    auto shot = [&] (const juce::String& name) { auto f = dir.getChildFile (name + ".png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f), os); };
    p.uiDetail = false;
    s.showTab (themeTab);
    {
        const juce::uint8 on[] { 0x90, 60, 110 }, off[] { 0xb0, 120, 0 };
        p.motion.midi (on, 3); for (int i = 0; i < 20; ++i) p.motion.advance (0.01);
        auto t = theme::palette(); t.colours[(size_t) theme::Role::marker] = juce::Colour (0xff40ff60); theme::use (t);     // a green dot
        s.showTab (themeTab); shot ("theme");
        p.motion.midi (off, 3); theme::use (theme::builtIn()[0]);
    }
    s.showTab (mainTab);
    for (auto& t : theme::builtIn()) { theme::use (t); shot ("theme-" + t.name.toLowerCase().replaceCharacter (' ', '-')); }
    theme::use (theme::builtIn()[0]);

    // film strip of a note: filters and knobs at four moments, and the cost of drawing one frame
    {
        juce::Image film (juce::Image::RGB, 1468, 4 * 372, true); auto g = std::make_unique<juce::Graphics> (film);
        for (auto [id, v] : std::initializer_list<std::pair<int, int>> { { Env1, 90 }, { FA, 70 }, { FD, 80 }, { FS, 20 }, { L1Trig, 1 }, { L2Trig, 1 }, { Cut1, 30 }, { AS, 100 } }) setValue (p, id, v);
        const juce::uint8 on[] { 0x90, 60, 110 }; p.motion.midi (on, 3);
        auto* pg = [&]() -> Page* { for (auto* c : s.getChildren()) if (auto* q = dynamic_cast<Page*> (c)) return q; return nullptr; }();
        double cost = 0;
        for (int i = 0; i < 4; ++i)
        {
            for (int k = 0; k < 25; ++k) { p.motion.advance (i == 0 ? 0.001 : 0.01); pg->updateModulation(); }
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            auto img = ed->createComponentSnapshot (ed->getLocalBounds().withY (160).withHeight (372), true, 1.0f);
            cost += juce::Time::getMillisecondCounterHiRes() - t0;
            g->drawImageAt (img, 0, i * 372);
        }
        std::cout << "whole panel redraw " << juce::String (cost / 4, 1) << " ms\n";
        g.reset();                                       // finishes the drawing
        CHECK (p.param (Cut1).get() == 30);
        const juce::uint8 off[] { 0xb0, 120, 0 }; p.motion.midi (off, 3); pg->updateModulation();
        auto f = dir.getChildFile ("motion.png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (film, os);
    }

    // tempo in the header: drag up by 20 px, blocked while following the host
    auto mouse = [&] (float x, float y, float startY)
    {
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), { x - originX, y - originY }, juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, &s, &s, now, { x - originX, startY - originY }, now, 1, true);
    };
    p.setTempo (120);
    s.mouseDown (mouse (830, 78, 78)); s.mouseDrag (mouse (830, 58, 78)); s.mouseUp (mouse (830, 58, 78)); CHECK (p.tempo() == 132);
    p.hostBpm = 141.0; s.showTab (arpTab);
    { auto f = dir.getChildFile ("host.png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f), os); }
    p.hostBpm = 0;

    {   // every LFO shape with its symmetry at the left, in the middle and at the right
        juce::Image sheet (juce::Image::RGB, 1000, 5 * 190, true); auto g = std::make_unique<juce::Graphics> (sheet);
        const int shapes[] { 0, 1, 2, 3, 7 };
        for (int row = 0; row < 5; ++row) for (int col = 0; col < 3; ++col)
        {
            setValue (p, L1Shape, shapes[row]); setValue (p, L1Sym, col == 0 ? 0 : col == 1 ? 64 : 127);
            s.showTab (lfoTab);
            g->drawImageAt (ed->createComponentSnapshot (ed->getLocalBounds().withTrimmedTop (ed->getHeight() / 5).withSize (330, 185), true, 1.0f), col * 333, row * 190);
        }
        g.reset(); auto f = dir.getChildFile ("symmetry.png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (sheet, os);
        setValue (p, L1Sym, 64);
    }

    // resonance knobs move together only while 1+2 is selected
    s.showTab (mainTab);
    std::function<Bound* (juce::Component&, int)> find = [&] (juce::Component& c, int id) -> Bound*
    {
        if (auto* b = dynamic_cast<Knob*> (&c)) if (b->p.def.id == id) return b;
        for (auto* k : c.getChildren()) if (auto* r = find (*k, id)) return r;
        return nullptr;
    };
    auto choose = [&] (int v) { p.param (FiltSel).setValueNotifyingHost (p.param (FiltSel).convertTo0to1 ((float) v)); };
    choose (2); find (s, Res1)->set (33); CHECK (p.param (Res2).get() == 33);
    find (s, Res2)->set (90); CHECK (p.param (Res1).get() == 90);
    choose (0); find (s, Res1)->set (12); CHECK (p.param (Res1).get() == 12 && p.param (Res2).get() == 90);

    // contact sheet of all saturation curves at low, medium and full amount
    juce::Image sheet (juce::Image::RGB, 15 * 110, 3 * 144, true);
    {
        juce::Graphics g (sheet);
        for (int c = 0; c < 15; ++c)
            for (int a = 0; a < 3; ++a)
            {
                p.param (SatCurve).setValueNotifyingHost (p.param (SatCurve).convertTo0to1 ((float) c));
                p.param (OscVol).setValueNotifyingHost (p.param (OscVol).convertTo0to1 (a == 0 ? 64.0f : a == 1 ? 95.0f : 127.0f));
                g.drawImageAt (ed->createComponentSnapshot (juce::Rectangle<int> (638 - originX, 278 - originY, 72, 95).toFloat().transformedBy (juce::AffineTransform::scale (1.5f)).toNearestInt(), true, 1.0f), c * 110, a * 144);
            }
    }
    { auto f = dir.getChildFile ("saturation.png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (sheet, os); }

    // contact sheet of the four filter routings
    juce::Image routes (juce::Image::RGB, 519, 4 * 150, true);
    {
        juce::Graphics g (routes);
        for (int r = 0; r < 4; ++r)
        {
            p.param (Routing).setValueNotifyingHost (p.param (Routing).convertTo0to1 ((float) r));
            g.drawImageAt (ed->createComponentSnapshot (juce::Rectangle<int> (690 - 54 - originX, 277 - originY, 346, 98).toFloat().transformedBy (juce::AffineTransform::scale (1.5f)).toNearestInt(), true, 1.0f), 0, r * 150);
        }
    }
    { auto f = dir.getChildFile ("routing.png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (routes, os); }

    // interface state round trip
    p.uiTab = lfoTab; p.uiDetail = true;
    juce::MemoryBlock mb; p.getStateInformation (mb);
    Processor q (dir.getChildFile ("shot.syx")); q.setStateInformation (mb.getData(), (int) mb.getSize());
    CHECK (q.uiTab == lfoTab && q.uiDetail);
    auto old = juce::ValueTree::readFromData (mb.getData(), mb.getSize());
    old.removeProperty ("page", nullptr);
    for (auto [was, now] : { std::pair { 0, (int) easyTab }, { 1, (int) mainTab }, { 2, (int) mainTab }, { 7, (int) browserTab } })
    {
        old.setProperty ("tab", was, nullptr);
        juce::MemoryBlock ob; { juce::MemoryOutputStream os (ob, false); old.writeToStream (os); }
        q.setStateInformation (ob.getData(), (int) ob.getSize());
        CHECK (q.uiTab == now);
    }
}

/** Every source on every destination: the plugin finds a place, nothing else moves, and removing it restores the sound. */
static void routing (const juce::File& dir)
{
    Processor p (dir.getChildFile ("route.syx"));
    const auto init = p.currentPatch();
    std::set<int> ids; for (int i = 1; i < numModTargets(); ++i) if (modDestination (p, modTarget (i)) > 0) ids.insert (modTarget (i));
    CHECK (ids.size() > 100 && ids.count (Cut1) == 1 && ids.count (F1Mode) == 0 && modDestination (p, F1Mode) == 0 && ! assign (p, Motion::lfo1, F1Mode));
    for (int src = 1; src <= 27; ++src)
        for (int id : ids)
        {
            const auto r = assign (p, src, id); CHECK (r.has_value()); if (! r) continue;
            r->set (p, 20); CHECK (r->value (p) == 20 && r->valid (p));
            const auto list = routesTo (p, id); CHECK (list.size() == 1 && list[0].src == src && list[0].amountId == r->amountId);
            const auto map = modulation (p);
            for (int other : ids) CHECK (map[(size_t) other].active() == (other == id));
            CHECK (map[(size_t) id].sources == sourceLabel (src) + " +20");
            CHECK (assign (p, src, id)->amountId == r->amountId && r->value (p) == 20);          // a second time: the same place, same amount
            r->remove (p); CHECK (p.currentPatch() == init);
        }
    // negative envelope amounts use the polarity switch
    auto e = *assign (p, Motion::filterEnv, Cut2); e.set (p, -50); CHECK (p.param (Env2).get() == 50 && p.param (F2Pol).get() == 0 && e.value (p) == -50); e.set (p, 50); CHECK (p.param (F2Pol).get() == 1); e.remove (p);
    CHECK (p.currentPatch() == init);
    // delay and reverb have their own names for the same parameter
    CHECK (items (Fmt::modDst)[modDestination (p, DlyRate)] == "DelayRate"); setValue (p, DlyMode, 2); CHECK (items (Fmt::modDst)[modDestination (p, DlyRate)] == "RevbDecay"); setValue (p, DlyMode, 0);
    // one source fills all nine outputs of the matrix, then it is full and nothing changes
    std::vector<Route> used; int n = 0;
    for (int id : ids) { if (auto r = assign (p, Motion::random, id)) used.push_back (*r); if (++n == 9) break; }
    CHECK (used.size() == 9); std::set<int> amounts; for (auto& r : used) amounts.insert (r.amountId); CHECK (amounts.size() == 9);
    const auto full = p.currentPatch(); CHECK (! assign (p, Motion::random, PhMix) && ! assign (p, Motion::ampEnv, Cut1) && p.currentPatch() == full);
    CHECK (assign (p, Motion::lfo2, Cut1)->amountId == L2Cut1);                                  // has a place of its own
    for (auto& r : used) r.remove (p);
    assign (p, Motion::lfo2, Cut1)->remove (p); CHECK (p.currentPatch() == init);
    // six different sources fit as well
    for (int src : { 3, 4, 5, 19, 26, 27 }) CHECK (assign (p, src, Cut1).has_value()); CHECK (routesTo (p, Cut1).size() == 6 && ! assign (p, 9, Cut1));
}

/** The same with the mouse: chip onto a knob, drag the amount, remove it again. */
static void dragSources (const juce::File& dir)
{
    Processor p (dir.getChildFile ("drag.syx"));
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto& s = dynamic_cast<Editor&> (*ed).surface;
    s.showTab (mainTab);
    std::vector<SourceChip*> chips; for (auto* c : s.getChildren()) if (auto* k = dynamic_cast<SourceChip*> (c)) chips.push_back (k);
    CHECK (chips.size() == 8);
    std::function<Bound* (juce::Component&, int)> find = [&] (juce::Component& c, int id) -> Bound*
    { for (auto* k : c.getChildren()) { if (auto* b = dynamic_cast<Knob*> (k)) if (b->p.def.id == id) return b; if (auto* r = find (*k, id)) return r; } return nullptr; };
    auto shot = [&] (const char* name) { auto f = dir.getChildFile (name); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f), os); };
    auto ev = [] (juce::Component& c, juce::Point<float> at, juce::Point<float> from, bool right = false)
    { const auto now = juce::Time::getCurrentTime(); return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, right ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, &c, &c, now, from, now, 1, true); };
    auto dragTo = [&] (SourceChip& chip, juce::Point<float> to, const char* picture = nullptr)
    {
        const juce::Point<float> from (20, 7); const auto end = chip.getLocalPoint (&s, to);
        chip.mouseDown (ev (chip, from, from)); chip.mouseDrag (ev (chip, (from + end) / 2.0f, from)); chip.mouseDrag (ev (chip, end, from)); if (picture) shot (picture); chip.mouseUp (ev (chip, end, from));
    };
    auto centre = [&] (int id) { auto* b = find (s, id); return s.getLocalPoint (b, b->dropArea().getCentre()); };

    const auto init = p.currentPatch();
    dragTo (*chips[0], centre (Cut1), "drag.png");       // LFO 1 has no connection to the cutoff: its free destination is used
    CHECK (p.param (L1ADst).get() == 24 && p.param (L1AAmt).get() == 96 && s.modPopup.isVisible() && s.modPopup.list().size() == 1);
    auto& pop = s.modPopup; auto mid = pop.amountArea (0).getCentre();
    pop.mouseDown (ev (pop, mid, mid)); pop.mouseDrag (ev (pop, mid.translated (0, 60), mid)); CHECK (p.param (L1AAmt).get() == 96 - 42); pop.mouseDrag (ev (pop, mid.translated (0, -500), mid)); CHECK (p.param (L1AAmt).get() == 127); pop.mouseUp (ev (pop, mid, mid));
    dragTo (*chips[3], centre (Cut1)); CHECK (p.param (Env1).get() == 64 && pop.list().size() == 2); shot ("popup.png");
    for (int i = 0; i < 2; ++i) { const auto x = pop.removeArea (0).getCentre(); pop.mouseDown (ev (pop, x, x)); }
    CHECK (p.currentPatch() == init && ! pop.isVisible());
    dragTo (*chips[0], { 5, 5 }); CHECK (p.currentPatch() == init && ! pop.isVisible());          // not on a knob
    chips[7]->mouseDown (ev (*chips[7], { 20, 7 }, { 20, 7 }));                                    // the last chip: key follow
    dragTo (*chips[7], centre (Res1)); CHECK (p.param (M3Src).get() == Motion::keyFollow && p.param (M3Dst1).get() == 26);
    s.showTab (fxTab); CHECK (! pop.isVisible());
    p.uiSource = 2; juce::MemoryBlock mb; p.getStateInformation (mb); Processor q (dir.getChildFile ("drag.syx")); q.setStateInformation (mb.getData(), (int) mb.getSize()); CHECK (q.uiSource == 2);
}

/** The soft knobs in the bottom bar: what they control follows the sound, on every page. */
static void softKnobs (const juce::File& dir)
{
    const auto l = items (Fmt::softDest); CHECK (l.size() == 118);
    auto is = [&l] (const char* n, int id) { const int i = l.indexOf (n); CHECK (i >= 0 && softTarget (i) == id); };
    is ("Off", 0); is ("ModWheel", -1); is ("Data", -6); is ("Contr16", -16); is ("PatchVolume", PatchVol); is ("EffectSend", FxSend); is ("Osc1WavSelect", O1Wave); is ("FmEnvAmount", FMEnv); is ("NoiseVolume", NoiseVol);
    is ("Filt2Keyfollow", Key2); is ("Lfo2>Panorama", L2Pan); is ("PanoramaVel", VPan); is ("Assign3Amt3", M3Amt3); is ("ClockTempo", Tempo); is ("InputThru", 0); is ("DistortionInt", DistInt); is ("Osc3Detune", O3Det);
    is ("PhaserSpread", PhSpread); is ("ReverbFeedback", DlyFb); is ("ArpMode", ArpMode); is ("ArpHold", ArpHold); is ("EqMidQFactor", EqMidQ); is ("Assign6Amt", M6Amt); CHECK (softTarget (118) == 0 && softTarget (-1) == 0);

    Processor p (dir.getChildFile ("soft.syx")); p.autoRead = false; p.setInput (MidiEngine::hostPort); p.setOutput (MidiEngine::hostPort); drain (p, 30);
    for (int i = 0; i < l.size(); ++i) if (const int t = softTarget (i); t > 0) CHECK (p.param (t).def.id == t);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto& s = dynamic_cast<Editor&> (*ed).surface;
    auto update = [&] { const auto m = modulation (p); s.soft1.refresh (m); s.soft2.refresh (m); };
    auto shot = [&] (const char* n) { update(); auto f = dir.getChildFile (n); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f), os); };
    update(); CHECK (s.soft1.knob() == nullptr && s.soft1.getTooltip().contains ("to choose what it controls")); shot ("soft-none.png");
    auto sent = [&] (const sysex::Bytes& want) { for (int n = 0; n < 20; ++n) for (auto& m : drain (p, 1)) if (m == want) return true; return false; };

    s.soft1.choose (1 + l.indexOf ("Filt1Resonance")); CHECK (p.param (SK1Dest).get() == l.indexOf ("Filt1Resonance") && p.param (SK2Dest).get() == 0);
    CHECK (sent (sysex::paramChange (16, 1, 0x40, SK1Dest & 127, l.indexOf ("Filt1Resonance"))));                                  // the synth gets the assignment
    update(); CHECK (s.soft1.knob() != nullptr && &s.soft1.knob()->p == &p.param (Res1) && s.soft2.knob() == nullptr);
    auto ev = [] (juce::Component& c, juce::Point<float> at, float dy) { const auto now = juce::Time::getCurrentTime(); return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at.translated (0, dy), juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, &c, &c, now, at, now, 1, true); };
    for (int t = 0; t < numTabs; ++t)                    // reachable and working on every page
    {
        s.showTab (t); setValue (p, Res1, 20); CHECK (sent (sysex::paramChange (16, 0, 0x40, Res1, 20))); auto* k = s.soft1.knob(); const juce::Point<float> at ((float) k->getWidth() / 2, 19.5f);
        CHECK (s.getComponentAt (s.getLocalPoint (k, at)) == k);
        k->mouseDown (ev (*k, at, 0)); k->mouseDrag (ev (*k, at, -40)); k->mouseUp (ev (*k, at, -40)); CHECK (p.param (Res1).get() > 40);
        CHECK (sent (sysex::paramChange (16, 0, 0x40, Res1, p.param (Res1).get())));
    }
    s.showTab (mainTab);
    setValue (p, VRes1, 100); update(); CHECK (s.soft1.knob()->mod.active());                                                       // the modulation ring as well
    s.soft1.choose (SoftKnob::nameItem + 12); CHECK (p.param (SK1Name).text() == "Cutoff"); s.soft1.choose (SoftKnob::modeItem + 1); CHECK (p.param (SK1Mode).get() == 1); update(); CHECK (s.soft1.getTooltip().contains ("Global")); s.soft1.choose (SoftKnob::modeItem);

    s.soft2.choose (1 + 2); update(); CHECK (s.soft2.knob() == nullptr);                                                            // breath: a MIDI controller without a parameter
    const juce::Point<float> c (23, 19); s.soft2.mouseDown (ev (s.soft2, c, 0)); s.soft2.mouseDrag (ev (s.soft2, c, -100)); CHECK (p.motion.controller (2) == 64); CHECK (sent ({ 0xb0, 2, 64 }));
    feed (p, { 0xb0, 2, 90 }); CHECK (p.motion.controller (2) == 90); shot ("soft.png");
    feed (p, sysex::paramChange (16, 1, 0x40, SK2Dest & 127, l.indexOf ("ChorusMix"))); update(); CHECK (s.soft2.knob() != nullptr && s.soft2.knob()->p.def.id == ChoMix);   // assigned on the synth
    s.soft2.choose (1 + l.indexOf ("InputThru")); update(); CHECK (s.soft2.knob() == nullptr);
    {   // the wheel on the display steps through the list, on the dial it turns the knob
        juce::MouseWheelDetails w { 0, -0.2f, false, false, false }; s.soft2.choose (1 + 21);
        s.soft2.mouseWheelMove (ev (s.soft2, { 24, 50 }, 0), w); CHECK (p.param (SK2Dest).get() == 22); w.deltaY = 0.2f; s.soft2.mouseWheelMove (ev (s.soft2, { 24, 50 }, 0), w); CHECK (p.param (SK2Dest).get() == 21);
        s.soft2.mouseWheelMove (ev (s.soft2, { 24, 20 }, 0), w); update(); const int before = s.soft2.knob()->value(); s.soft2.knob()->mouseWheelMove (ev (*s.soft2.knob(), { 50, 19 }, 0), w); CHECK (p.param (SK2Dest).get() == 21 && s.soft2.knob()->value() > before);
    }
    p.initPatch(); update(); CHECK (s.soft1.knob() == nullptr && p.param (SK1Dest).get() == 0);                                     // another sound, another assignment
    for (int i = 0; i < l.size(); ++i) { s.soft1.choose (1 + i); update(); ed->createComponentSnapshot (s.soft1.getBounds(), true, 1.0f); }
}

/** Drags every visible knob with the mouse and checks that exactly its own parameter leaves for the synth. */
static void knobsReachSynth (const juce::File& dir)
{
    Processor p (dir.getChildFile ("knobs.syx")); p.autoRead = false;
    p.setInput (MidiEngine::hostPort); p.setOutput (MidiEngine::hostPort); drain (p, 30);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto& s = dynamic_cast<Editor&> (*ed).surface;
    std::set<int> dragged;
    for (int t = 0; t <= numTabs; ++t)
    {
        p.uiDetail = t == numTabs;
        s.showTab (t == numTabs ? mainTab : t);
        std::vector<Bound*> list;
        std::function<void (juce::Component&)> visit = [&] (juce::Component& c)
        {
            if (! c.isVisible()) return;
            if (dynamic_cast<Knob*> (&c) != nullptr || dynamic_cast<ValueBox*> (&c) != nullptr) list.push_back (static_cast<Bound*> (&c));
            for (auto* k : c.getChildren()) visit (*k);
        };
        visit (s);
        for (auto* b : list)
        {
            const auto id = b->p.def.id;
            if (id == Tempo) continue;                   // follows the host, checked separately
            juce::Point<float> at ((float) b->getWidth() / 2, (float) b->getHeight() / 2);
            if (dynamic_cast<Knob*> (b) != nullptr) while (at.y > 1 && ! b->hitTest ((int) at.x, (int) at.y)) --at.y;
            auto* hit = s.getComponentAt (s.getLocalPoint (b, at));
            if (hit != b) std::cout << "Covered: " << b->p.def.name << " on tab " << t << "\n";
            CHECK (hit == b);

            const int before = b->value();
            const auto now = juce::Time::getCurrentTime();
            auto ev = [&] (float dy) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at.translated (0, dy), juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, b, b, now, at, now, 1, true); };
            for (float dy : { -150.0f, 150.0f })            // the other way when it was already at the end
                if (b->value() == before) { b->mouseDown (ev (0)); b->mouseDrag (ev (dy)); b->mouseUp (ev (dy)); }
            const int v = b->value();
            if (v == before) std::cout << "Does not move: " << b->p.def.name << "\n";
            CHECK (v != before);
            const auto want = sysex::paramChange (16, id >> 7, id >= C ? 0 : 0x40, id & 127, v);
            sysex::Bytes got;
            for (int n = 0; n < 20 && got != want; ++n) for (auto& m : drain (p, 1)) if (m.size() == 11 && m[8] == (id & 127) && m[6] == 0x70 + (id >> 7)) got = m;
            if (got != want) std::cout << "Not sent: " << b->p.def.name << "\n";
            CHECK (got == want);
            dragged.insert (id);
        }
    }
    for (int id : { OscBal, SubVol, OscVol, NoiseVol, RingVol, UniDet, UniPan, UniLfo }) CHECK (dragged.count (id) == 1);
    std::cout << dragged.size() << " knobs dragged and received\n";
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    auto dir = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[1])) : juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("virus-c-editor-tests");
    dir.createDirectory();
    protocol (dir);
    themes (dir);
    modulations (dir);
    motions (dir);
    screenshots (dir);
    routing (dir);
    dragSources (dir);
    softKnobs (dir);
    knobsReachSynth (dir);
    std::cout << (failures == 0 ? "All tests passed\n" : juce::String (failures) + " failures\n");
    return failures == 0 ? 0 : 1;
}
