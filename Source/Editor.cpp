#include "Editor.h"

namespace vce
{
using namespace theme;
using J = juce::Justification;

// ------------------------------------------------------------------------------------------------ keyboard

static bool black (int n) { static constexpr int m = 0b010101001010; return (m >> (n % 12)) & 1; }

Rectangle<float> Keyboard::key (int note) const
{
    int w = 0; for (int n = low; n < note; ++n) if (! black (n)) ++w;
    const float ww = (float) getWidth() / whites;
    if (black (note)) return { (float) w * ww - ww * 0.31f, 0, ww * 0.62f, (float) getHeight() * 0.62f };
    return { (float) w * ww, 0, ww, (float) getHeight() };
}

int Keyboard::noteAt (Point<float> p) const
{
    for (bool b : { true, false })
        for (int n = low, w = 0; w < whites && n < 128; ++n) { if (black (n) == b && key (n).contains (p)) return n; if (! black (n)) ++w; }
    return -1;
}

void Keyboard::paint (Graphics& g)
{
    g.fillAll (Colour (0xff0c0d0e));
    for (bool b : { false, true })
        for (int n = low, w = 0; w < whites && n < 128; ++n)
        {
            const bool isBlack = black (n);
            if (! isBlack) ++w;
            if (isBlack != b || (isBlack && w == 0)) continue;
            const auto r = key (n); const bool down = proc.engine.notes[(size_t) n] > 0;
            if (! isBlack)
            {
                g.setGradientFill ({ down ? red.interpolatedWith (juce::Colours::white, 0.2f).withMultipliedBrightness (0.9f) : Colour (0xffc9cccd), 0, 0, down ? red.interpolatedWith (juce::Colours::white, 0.45f) : Colour (0xfff3f4f4), 0, r.getHeight() * 0.4f, false });
                g.fillRoundedRectangle (r.reduced (0.45f, 0).withTrimmedTop (-3), 1.6f);
                g.setColour (Colour (0x30000000)); g.fillRect (r.getX() + 1, r.getBottom() - 2.4f, r.getWidth() - 2, 1.6f);
            }
            else
            {
                g.setColour (Colour (0x50000000)); g.fillRect (r.translated (1.1f, 1.4f));
                g.setColour (Colour (0xff0e0f10)); g.fillRoundedRectangle (r.withTrimmedTop (-2), 1.2f);
                g.setGradientFill ({ down ? theme::dark (0.67f) : Colour (0xff3a3d3f), 0, 0, down ? theme::dark (0.51f) : Colour (0xff25282a), 0, r.getBottom(), false });
                g.fillRoundedRectangle (r.reduced (1.3f, 0).withTrimmedBottom (4), 1);
            }
        }
    g.setGradientFill ({ Colour (0x90000000), 0, 0, Colour (0), 0, 4, false }); g.fillRect (0, 0, getWidth(), 4);
}

void Keyboard::play (const juce::MouseEvent& e)
{
    const int n = noteAt (e.position);
    if (n == held) return;
    release();
    if (n >= 0) { held = n; proc.playNote (n, juce::jlimit (1, 127, juce::roundToInt (30 + 97 * e.position.y / key (n).getHeight()))); repaint(); }
}
void Keyboard::release() { if (held >= 0) { proc.playNote (held, 0); held = -1; repaint(); } }
void Keyboard::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) { release(); low = juce::jlimit (5, 77, low + (w.deltaY > 0 ? 12 : -12)); repaint(); }
void Keyboard::refresh()
{
    bool changed = false;
    for (size_t i = 0; i < 128; ++i) { const bool d = proc.engine.notes[i] > 0; changed |= d != shown[i]; shown[i] = d; }
    if (changed) repaint();
}

void Wheel::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (Colour (0xff0b0c0d)); g.fillRoundedRectangle (r, 2);
    r = r.reduced (1.8f);
    juce::ColourGradient cg (theme::tone (Role::controls, 0xff0f1112), 0, r.getY(), theme::tone (Role::controls, 0xff0f1112), 0, r.getBottom(), false); cg.addColour (0.5, theme::tone (Role::controls, 0xff474c4f));
    g.setGradientFill (cg); g.fillRoundedRectangle (r, 1.5f);
    const float y = r.getBottom() - 4 - pos * (r.getHeight() - 8);
    g.setColour (Colour (0xff08090a)); g.fillRect (r.getX() + 0.6f, y - 2.4f, r.getWidth() - 1.2f, 4.8f);
    g.setColour (Colour (0xff8d9498)); g.fillRect (r.getX() + 0.6f, y + 1.7f, r.getWidth() - 1.2f, 0.9f);
}

SoftKnob::SoftKnob (Processor& p, int i)
    : proc (p), index (i), dest (p.param (i ? SK2Dest : SK1Dest)), name (p.param (i ? SK2Name : SK1Name)), mode (p.param (i ? SK2Mode : SK1Mode))
{
    setSize (48, 60);
}

juce::String SoftKnob::title() const
{
    if (target == 0) return dest.get() == 0 ? "Assign..." : dest.text();
    if (name.get() != 0) return name.text();
    return dial != nullptr ? juce::String (dial->p.def.name) : dest.text();
}

juce::String SoftKnob::getTooltip()
{
    const juce::String n ("Soft knob " + juce::String (index + 1) + ":  ");
    if (target == 0 && dest.get() == 0) return n + "click the display to choose what it controls in this sound";
    if (target == 0) return n + dest.text() + "   Only the knob on the synth can turn this.  Click to choose something else";
    return n + dest.text() + "   Click the display to choose something else" + (mode.get() != 0 ? ".  The knob on the synth itself is set to " + mode.text() : juce::String());
}

void SoftKnob::refresh (const ModMap& map)
{
    if (dest.get() != shownDest && ! (dial != nullptr && dial->isMouseButtonDown()))
    {
        shownDest = dest.get(); target = softTarget (shownDest); dial.reset();
        if (target > 0)
        {
            dial = std::make_unique<Knob> (proc.param (target), "", radius, Knob::accent);
            dial->labelText = false;
            dial->place ((float) getWidth() / 2, radius * 1.5f);
            addAndMakeVisible (*dial);
        }
        repaint();
    }
    if (dial != nullptr && target < C) if (auto& m = map[(size_t) target]; ! (m == dial->mod)) { dial->mod = m; dial->repaint(); }
    const auto now = title() + (dial != nullptr ? dial->valueString() + juce::String ((int) dial->isMouseOverOrDragging()) : target < 0 ? juce::String (proc.motion.controller (-target)) : juce::String());
    if (now != shown) { shown = now; repaint(); }
}

void SoftKnob::paint (Graphics& g)
{
    const Point<float> c ((float) getWidth() / 2, radius * 1.5f);
    const int value = target < 0 ? proc.motion.controller (-target) : 0;
    if (dial == nullptr)
    {
        if (target == 0) g.beginTransparencyLayer (0.45f);
        Knob::draw (g, c, radius, (float) value / 127.0f, target == 0 ? Knob::plain : Knob::accent, false, over == 1);
        if (target == 0) g.endTransparencyLayer();
    }
    const bool live = dial != nullptr ? dial->isMouseOverOrDragging() : target < 0 && over == 1;
    const Rectangle<float> r (0.5f, labelTop, (float) getWidth() - 1, (float) getHeight() - labelTop);
    theme::lcd (g, r, 2.5f, over == 2 || live);
    g.setFont (font (live ? 9.4f : 7.8f, medium)); g.setColour (live || over == 2 ? redHot : target == 0 ? redDim.brighter (0.25f) : redText);
    g.drawFittedText (live ? (dial != nullptr ? dial->valueString() : juce::String (value)) : title(), r.reduced (3, 1).toNearestInt(), J::centred, live ? 1 : 2, 0.7f);
    label (g, juce::String (index + 1), 5, 34, 7.4f, semibold, textDim);
}

void SoftKnob::mouseDown (const juce::MouseEvent& e)
{
    if (target >= 0 || e.position.y >= labelTop || e.mods.isPopupMenu()) { showMenu(); start = -1; }
    else start = proc.motion.controller (-target);
}

void SoftKnob::mouseDrag (const juce::MouseEvent& e)
{
    if (target >= 0 || start < 0) return;
    const int v = juce::jlimit (0, 127, start - juce::roundToInt ((float) e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.1f : 0.64f)));
    if (v != proc.motion.controller (-target)) { proc.sendController (-target, v); repaint(); }
}

void SoftKnob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.eventComponent != this || e.position.y < labelTop || juce::approximatelyEqual (w.deltaY, 0.0f)) return;
    choose (1 + juce::jlimit (dest.def.min, dest.def.max, dest.get() + (w.deltaY > 0 ? -1 : 1)));      // through the list, like the other displays
}

void SoftKnob::showMenu()
{
    auto list = [this] (Param& p, int first, int column)
    {
        juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel());
        const auto l = items (p.def.fmt);
        for (int i = 0; i < l.size(); ++i) { if (i > 0 && i % column == 0) m.addColumnBreak(); m.addItem (first + i, l[i], true, i == p.get()); }
        return m;
    };
    auto m = list (dest, 1, 30);                         // one click away: what the knob controls; the rest is in the last column
    m.addSeparator();
    m.addSubMenu ("Name on the synth: " + name.text(), list (name, nameItem, 24));
    m.addSubMenu ("Mode on the synth: " + mode.text(), list (mode, modeItem, 24));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe = SafePointer<SoftKnob> (this)] (int r) { if (r > 0 && safe != nullptr) safe->choose (r); });
}

void SoftKnob::choose (int id)
{
    auto& p = id >= modeItem ? mode : id >= nameItem ? name : dest;
    const int v = id - (id >= modeItem ? modeItem : id >= nameItem ? nameItem : 1);
    p.beginChangeGesture(); p.setValueNotifyingHost (p.convertTo0to1 ((float) juce::jlimit (p.def.min, p.def.max, v))); p.endChangeGesture();
}

OutputKnob::OutputKnob (juce::AudioParameterFloat& f) : p (f), att (f, [this] (float) { repaint(); }) { setTooltip ("Gain of the Virus audio routed through this plugin"); setRepaintsOnMouseActivity (true); }
void OutputKnob::paint (Graphics& g)
{
    const Point<float> c ((float) getWidth() / 2, 27);
    Knob::draw (g, c, 18, p.convertTo0to1 (p.get()), Knob::plain, false, isMouseOverOrDragging());
    const bool live = isMouseOverOrDragging();
    label (g, live ? juce::String (p.get(), 1) + " dB" : "OUTPUT", c.x, c.y + 26, 8.0f, live ? medium : regular, live ? redText : text);
}

// ------------------------------------------------------------------------------------------------ surface

static const char* tabNames[numTabs] { "EASY / OVERVIEW", "OSC / FILTER", "LFO / MATRIX", "EFFECTS", "ARP / SEQ", "HARDWARE / CONFIG", "BROWSER" };
// Left and right edges: 2 + 3 + 2 tabs, flush with the panels below (31-344, 352-665 and 673-986) and with the same gaps
static constexpr float tabX[numTabs][2] { { 31, 183.5f }, { 191.5f, 344 }, { 352, 451 }, { 459, 558 }, { 566, 665 }, { 673, 825.5f }, { 833.5f, 986 } };

static Rectangle<int> at (float x, float y, float w, float h) { return Rectangle<float> (x - originX, y - originY, w, h).toNearestInt(); }

Surface::Surface (Processor& p)
    : modPopup (p), soft1 (p, 0), soft2 (p, 1), proc (p), keyboard (p),
      pitch (true, [&p] (float v) { p.sendPitchBend (juce::jlimit (0, 16383, juce::roundToInt (v * 16384))); }),
      mod (false, [&p] (float v) { p.sendController (1, juce::roundToInt (v * 127)); }),
      master (p.param (MasterVol), "MASTER VOLUME", 18, Knob::accent), output (*p.outputGain)
{
    setSize (designW, designH);
    soft1.setBounds (at (192, 543, 48, 60)); addAndMakeVisible (soft1);
    soft2.setBounds (at (242, 543, 48, 60)); addAndMakeVisible (soft2);
    keyboard.setBounds (at (415, 560, 394, 45)); addAndMakeVisible (keyboard);
    static constexpr std::pair<int, const char*> sources[] { { Motion::lfo1, "LFO 1" }, { Motion::lfo2, "LFO 2" }, { Motion::lfo3, "LFO 3" }, { Motion::filterEnv, "FILT ENV" },
                                                             { Motion::ampEnv, "AMP ENV" }, { Motion::velocity, "VELOCITY" }, { Motion::modWheel, "MOD WHL" }, { 0, "" } };
    for (size_t i = 0; i < std::size (sources); ++i)
    {
        auto c = std::make_unique<SourceChip> (p, sources[i].first, sources[i].second);
        c->setBounds (at (415 + 49.9f * (float) i, 541, 45, 15));
        c->onDrag = [this, chip = c.get()] (Point<float> pos) { dragSource (chip->source(), getLocalPoint (chip, pos)); };
        c->onDrop = [this] { dropSource(); };
        addAndMakeVisible (*c); chips.push_back (std::move (c));
    }
    addChildComponent (layer); addChildComponent (modPopup); addMouseListener (&watcher, true);
    pitch.setBounds (at (351, 546, 15.5f, 56)); pitch.setTooltip ("Pitch bend"); addAndMakeVisible (pitch);
    mod.setBounds (at (378, 546, 15.5f, 56)); mod.setTooltip ("Modulation"); addAndMakeVisible (mod);
    master.labelSize = 8.0f; master.labelGap = 26; master.place (861.5f - originX, 570 - originY); addAndMakeVisible (master);
    output.setBounds (at (898, 543, 64, 60)); addAndMakeVisible (output);
    bpmEdit.setFont (font (10.4f, medium)); bpmEdit.setInputRestrictions (3, "0123456789"); bpmEdit.setSelectAllWhenFocused (true);
    bpmEdit.setBorder ({ 0, 2, 0, 0 }); bpmEdit.setIndents (1, 1);
    bpmEdit.setBounds (at (818, 70, 40, 15)); addChildComponent (bpmEdit);
    bpmEdit.onReturnKey = [this] { const int v = bpmEdit.getText().getIntValue(); bpmEdit.setVisible (false); if (v > 0) proc.setTempo (juce::jlimit (Processor::minBpm, Processor::maxBpm, v)); };
    bpmEdit.onEscapeKey = [this] { bpmEdit.setText ({}, false); bpmEdit.setVisible (false); };
    bpmEdit.onFocusLost = [this] { if (bpmEdit.isVisible()) bpmEdit.onReturnKey(); };
    showTab (p.uiTab);
    startTimerHz (30);
}

void Surface::showTab (int t)
{
    proc.uiTab = t;
    page = makePage (t, proc);
    page->setBounds (0, pageTop - originY, designW, pageBottom - pageTop);
    page->goTo = [safe = SafePointer<Surface> (this)] (int tab) { juce::MessageManager::callAsync ([safe, tab] { if (safe != nullptr) safe->showTab (tab); }); };
    { const auto map = page->updateModulation(); soft1.refresh (map); soft2.refresh (map); }
    addAndMakeVisible (*page);
    modPopup.close(); layer.setPage (page.get()); layer.toFront (false); modPopup.toFront (false);
    repaint();
}

void Surface::dragSource (int source, Point<float> p) { modPopup.close(); layer.drag (source, p); }

void Surface::dropSource()
{
    const int source = layer.source(); auto* b = layer.drop();
    if (b == nullptr) return;
    if (assign (proc, source, b->p.def.id)) modPopup.open (b->p, getLocalArea (b, b->dropArea()), source);
    else layer.say ("All six matrix slots are in use");
}

void Surface::Watcher::mouseDown (const juce::MouseEvent& e)
{
    auto* c = e.originalComponent;
    if (c == &s.modPopup || s.modPopup.isParentOf (c)) return;
    s.modPopup.close();
    auto* b = dynamic_cast<Bound*> (c);
    if (e.mods.isPopupMenu() && b != nullptr && items (b->p.def.fmt).isEmpty() && modDestination (s.proc, b->p.def.id) > 0) s.modPopup.open (b->p, s.getLocalArea (b, b->dropArea()));
}

int Surface::zoneAt (Point<float> p) const
{
    const float x = p.x + originX, y = p.y + originY;
    if (y >= 105 && y < 136) for (int i = 0; i < numTabs; ++i) if (x >= tabX[i][0] && x < tabX[i][1]) return tab0 + i;
    if (y >= 46 && y < 92)
    {
        if (x >= 440 && x < 508) return preset;
        if (x >= 508 && x < 782) return y < 69 ? patchMenu : catMenu;
        if (x >= 790 && x < 845 && y < 69) return catMenu;
        if (x >= 790 && x < 860 && y >= 69) return bpmZone;
        if (x >= 911 && x < 947) return prev;
        if (x >= 947 && x < 983) return next;
    }
    if (x > 290 && x < 339 && y > 546 && y < 566) return pitchLed;
    if (x > 290 && x < 339 && y > 582 && y < 602) return holdLed;
    return none;
}

void Surface::mouseMove (const juce::MouseEvent& e)
{
    setHover (zoneAt (e.position));
    setMouseCursor (hover == bpmZone && ! proc.followsHost() ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
}

void Surface::mouseDrag (const juce::MouseEvent& e)
{
    if (! bpmDrag) return;
    auto& p = proc.param (Tempo);
    const int v = juce::jlimit (p.def.min, p.def.max, bpmStart - juce::roundToInt ((float) e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.15f : 0.6f)));
    if (v != p.get()) p.setValueNotifyingHost (p.convertTo0to1 ((float) v));
}
void Surface::mouseUp (const juce::MouseEvent&) { if (bpmDrag) { bpmDrag = false; proc.param (Tempo).endChangeGesture(); } }
void Surface::mouseDoubleClick (const juce::MouseEvent& e) { if (zoneAt (e.position) == bpmZone && ! e.mods.isPopupMenu() && ! proc.followsHost()) editTempo(); }

void Surface::editTempo()
{
    bpmEdit.setText (juce::String (proc.tempo()), false);
    bpmEdit.setVisible (true); bpmEdit.toFront (false); bpmEdit.grabKeyboardFocus();
}

void Surface::showTempoMenu()
{
    juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel());
    m.addItem (1, "Sync to host", true, proc.cfg.syncHost);
    m.addItem (2, "Enter tempo...", ! proc.followsHost());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (at (790, 69, 70, 20))),
                     [safe = SafePointer<Surface> (this)] (int r) { if (safe == nullptr) return; if (r == 1) safe->proc.cfg.syncHost = ! safe->proc.cfg.syncHost; if (r == 2) safe->editTempo(); });
}

juce::String Surface::getTooltip()
{
    switch (hover)
    {
        case pitchLed: return "Pitch wheel springs back when lit";
        case holdLed:  return "Hold pedal (controller 64)";
        case patchMenu: return "Choose a sound from this bank";
        case catMenu:  return "Set the category of this sound";
        case bpmZone:  return proc.followsHost() ? "The Virus follows the DAW tempo (63 - 190 BPM).  Click to change" : "Drag, or double-click to type.  Right-click: sync to host";
        default: return {};
    }
}

void Surface::mouseDown (const juce::MouseEvent& e)
{
    const int z = zoneAt (e.position);
    if (z >= tab0 && z < tab0 + numTabs) showTab (z - tab0);
    else switch (z)
    {
        case preset:    showTab (browserTab); break;
        case patchMenu: showPatchMenu(); break;
        case catMenu:   showCategoryMenu(); break;
        case bpmZone:
            if (e.mods.isPopupMenu() || proc.followsHost()) showTempoMenu();
            else { bpmDrag = true; bpmStart = proc.param (Tempo).get(); proc.param (Tempo).beginChangeGesture(); }
            break;
        case prev:      proc.step (-1); break;
        case next:      proc.step (1); break;
        case pitchLed:  pitch.spring = ! pitch.spring; if (pitch.spring) pitch.mouseUp (e); break;
        case holdLed:   hold = ! hold; proc.sendController (64, hold ? 127 : 0); break;
        default: break;
    }
    repaint();
}

void Surface::showPatchMenu()
{
    juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel());
    for (int b = 0; b < PatchLibrary::banks; ++b)
    {
        juce::PopupMenu sub; sub.setLookAndFeel (&getLookAndFeel());
        for (int p = 0; p < 128; ++p)
        {
            if (p > 0 && p % 32 == 0) sub.addColumnBreak();
            auto& s = proc.library.get (b, p);
            sub.addItem (1 + b * 128 + p, juce::String (p) + "  " + (s.used ? sysex::name (s.patch) : juce::String ("-")), true, b == proc.bank && p == proc.program);
        }
        m.addSubMenu (juce::String (b < 2 ? "RAM " : "ROM ") + juce::String::charToString ((juce::juce_wchar) ('A' + b)), sub, true, nullptr, b == proc.bank);
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (at (508, 46, 274, 23))),
                     [safe = SafePointer<Surface> (this)] (int r) { if (r > 0 && safe != nullptr) safe->proc.selectProgram ((r - 1) / 128, (r - 1) % 128); });
}

void Surface::showCategoryMenu()
{
    juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel());
    const auto l = items (Fmt::category);
    for (int c = 0; c < 2; ++c)
    {
        auto& p = proc.param (c == 0 ? Cat1 : Cat2);
        if (c == 1) m.addColumnBreak();
        m.addSectionHeader (p.def.name);
        for (int i = 0; i < l.size(); ++i) m.addItem (l[i], true, i == p.get(), [safe = SafePointer<Surface> (this), &p, i] { if (safe != nullptr) p.setValueNotifyingHost (p.convertTo0to1 ((float) i)); });
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (at (508, 69, 274, 23))));
}

void Surface::timerCallback()
{
    if (themeRevision != theme::revision)
    {
        themeRevision = theme::revision;
        if (auto* l = dynamic_cast<theme::Look*> (&getLookAndFeel())) { l->apply(); sendLookAndFeelChange(); }
        getTopLevelComponent()->repaint();
    }
    page->refresh(); { const auto map = page->updateModulation(); soft1.refresh (map); soft2.refresh (map); } keyboard.refresh(); modPopup.refresh(); layer.refresh();
    for (auto& c : chips) c->refresh();
    if (layer.dragging())                                // holding a source over a tab opens it
    {
        const int t = zoneAt (layer.position()) - tab0;
        if (t >= 0 && t < configTab && t != proc.uiTab) { if (++tabTicks > 10) { tabTicks = 0; showTab (t); } } else tabTicks = 0;
    }

    for (int i = 0; i < 2; ++i)
    {
        const float v = juce::jlimit (0.0f, 1.0f, juce::jmap (juce::Decibels::gainToDecibels (proc.level[i].load(), -60.0f), -60.0f, 0.0f, 0.0f, 1.0f));
        if (std::abs (v - meter[i]) > 0.02f) { meter[i] = v; repaint (at (960, 543, 24, 62)); }
        proc.level[i] = proc.level[i].load() * 0.8f;
    }

    const auto now = juce::Time::getMillisecondCounter();
    const bool midi = now - proc.engine.lastOut < 90 || now - proc.engine.lastIn < 90;
    juce::String k; k << proc.patchName() << (int) proc.edited() << proc.bank << "." << proc.program << (int) proc.link() << (int) midi << (int) (proc.cpuLoad() * 10)
                      << proc.tempo() << (int) proc.followsHost() << proc.param (Cat1).get() << "." << proc.param (Cat2).get();
    if (k != stateKey) { stateKey = k; repaint (0, 0, designW, pageTop - originY); repaint (at (19, 530, 312, 86)); }
}

void Surface::paint (Graphics& g)
{
    g.addTransform (juce::AffineTransform::translation (-(float) originX, -(float) originY));
    g.setGradientFill ({ theme::tone (Role::background, 0xff363b40), 0, 33, theme::tone (Role::background, 0xff272b2f), 0, 530, false }); g.fillRect (19, 33, designW, 583);
    paintHeader (g); paintTabs (g); paintBottom (g);
}

static void chevron (Graphics& g, float x, float y, float dx, float dy, float t, Colour c)
{
    Path p; p.startNewSubPath (x - dx, y - dy); p.lineTo (x + (dy > dx ? dx : 0), y + (dy > dx ? 0 : dy)); p.lineTo (dy > dx ? x - dx : x + dx, dy > dx ? y + dy : y - dy);
    g.setColour (c); g.strokePath (p, juce::PathStrokeType (t));
}

void Surface::paintHeader (Graphics& g)
{
    juce::SharedResourcePointer<theme::Assets> assets;
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.setGradientFill ({ theme::tone (Role::text, 0xffe6e9ea), 45, 48, theme::tone (Role::text, 0xffa9b0b4), 68, 90, false });
    const Rectangle<float> logo (35.5f, 47.0f, 40.5f, 43.0f);
    size_t mip = assets->emblem.size() - 1;              // smallest version that is still large enough: clean edges at any zoom
    while (mip > 0 && (float) assets->emblem[mip].getHeight() < logo.getHeight() * g.getInternalContext().getPhysicalPixelScaleFactor()) --mip;
    g.drawImage (assets->emblem[mip], logo, juce::RectanglePlacement::centred, true);
    label (g, "VIRUS C", 87, 61.5f, 18.6f, bold, theme::tone (Role::text, 0xffe6e9ea), J::left, 1.2f);
    label (g, "VIRTUAL HARDWARE EDITOR", 87.5f, 80, 10.6f, regular, theme::tone (Role::text, 0xffa9b0b4), J::left);

    // preset strip, its right edge flush with the panels
    const Graphics::ScopedSaveState state (g);
    g.addTransform (juce::AffineTransform::translation (2.5f, 0));
    const Rectangle<float> box (440, 45.5f, 543.5f, 46.5f);
    g.setColour (theme::tone (Role::background, 0xff121517)); g.fillRoundedRectangle (box, 4.5f);
    g.setColour (Colour (0x20ffffff)); g.drawRoundedRectangle (box.expanded (0.5f), 5, 0.7f);
    auto cell = [&] (Rectangle<float> r, bool l, bool rr, bool over)
    {
        Path p; p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 3.6f, 3.6f, l, rr, l, rr);
        g.setGradientFill ({ theme::tone (Role::background, over ? 0xff474d51 : 0xff3a3f44), 0, r.getY(), theme::tone (Role::background, over ? 0xff383d41 : 0xff2b2f33), 0, r.getBottom(), false }); g.fillPath (p);
        g.setColour (Colour (0x1cffffff)); g.fillRect (r.getX() + 3, r.getY(), r.getWidth() - 6, 0.7f);
    };
    cell ({ 441, 46.5f, 66.5f, 44.5f }, true, false, hover == preset);
    label (g, "PRESET", 474, 62.5f, 11.6f, semibold); label (g, "BROWSER", 474, 76.5f, 8.8f, regular, textDim);
    cell ({ 911.5f, 46.5f, 35, 44.5f }, false, false, hover == prev); cell ({ 947.5f, 46.5f, 35, 44.5f }, false, true, hover == next);
    chevron (g, 929, 69, -3.8f, 7.4f, 2.0f, text); chevron (g, 965, 69, 3.8f, 7.4f, 2.0f, text);

    const Rectangle<float> d (508.5f, 46.5f, 402, 44.5f);
    g.setGradientFill ({ theme::tone (Role::display, 0xff341a1c), 0, d.getY(), theme::tone (Role::display, 0xff1e0f11), 0, d.getBottom(), false }); g.fillRect (d);
    g.setGradientFill ({ red.withAlpha (0.13f), 640, 66, red.withAlpha (0.0f), 860, 66, true }); g.fillRect (d);
    g.setGradientFill ({ Colour (0x90000000), 0, d.getY(), Colour (0), 0, d.getY() + 5, false }); g.fillRect (d);

    const auto bankCh = juce::String::charToString ((juce::juce_wchar) ('A' + proc.bank));
    label (g, "BANK: " + bankCh + juce::String::fromUTF8 (" \xe2\x80\xa2 ") + juce::String (proc.program).paddedLeft ('0', 2) + " " + proc.patchName() + (proc.edited() ? " *" : ""), 521, 60.5f, 11.8f, semibold, hover == patchMenu ? redHot : redText, J::left);
    const auto& c1 = proc.param (Cat1); const auto& c2 = proc.param (Cat2);
    const auto cats = c1.get() == 0 && c2.get() == 0 ? juce::String ("No category") : c2.get() == 0 ? c1.text() : c1.get() == 0 ? c2.text() : c1.text() + " / " + c2.text();
    label (g, "[" + cats + "]", 521, 77.5f, 10.4f, regular, (hover == catMenu ? redHot : redText).withMultipliedAlpha (0.9f), J::left);
    chevron (g, 767, 60.5f, 2.2f, 4.2f, 1.4f, redText); chevron (g, 767, 77.5f, 4.2f, 2.2f, 1.4f, redText);
    g.setColour (redDim.withAlpha (0.55f)); g.fillRect (782.0f, 53.0f, 0.8f, 32.0f);

    g.setColour (theme::dark (0.45f)); g.fillRoundedRectangle (794, 53, 49, 14, 2); label (g, "Category", 818.5f, 60, 9.8f, medium, redHot);
    label (g, proc.followsHost() ? "HOST" : "BPM", 794, 77.5f, 10.2f, regular, theme::tone (Role::text, 0xffb99a9b), J::left, proc.followsHost() ? 0.84f : 1.0f);
    label (g, juce::String ((double) proc.tempo(), 1), 820.5f, 77.5f, 10.4f, medium, hover == bpmZone ? redHot : redText, J::left);
    const auto now = juce::Time::getMillisecondCounter();
    theme::led (g, { 868, 60.5f }, proc.cpuLoad() > 0.5, 3.1f);
    theme::led (g, { 868, 77.5f }, now - proc.engine.lastOut < 90 || now - proc.engine.lastIn < 90, 3.1f);
    label (g, "CPU", 877.5f, 60.5f, 10, regular, theme::tone (Role::text, 0xffb9b1b2), J::left); label (g, "MIDI", 877.5f, 77.5f, 10, regular, theme::tone (Role::text, 0xffb9b1b2), J::left);
}

void Surface::paintTabs (Graphics& g)
{
    for (int i = 0; i < numTabs; ++i)
    {
        const Rectangle<float> r (tabX[i][0], 105.2f, tabX[i][1] - tabX[i][0], 30.4f);
        g.setColour (theme::tone (Role::background, 0xff15181a)); g.fillRoundedRectangle (r.expanded (0.9f), 3.6f);
        const bool on = i == (proc.uiTab == themeTab ? (int) configTab : proc.uiTab), ov = hover == tab0 + i;
        if (on)
        {
            g.setGradientFill ({ theme::tone (Role::background, 0xff232628), 0, r.getY(), theme::tone (Role::background, 0xff2a2e32).interpolatedWith (red, 0.16f), 0, r.getBottom(), false }); g.fillRoundedRectangle (r, 3);
            g.setGradientFill ({ red.withAlpha (0.35f), r.getCentreX(), r.getBottom(), red.withAlpha (0.0f), r.getCentreX(), r.getY() + 8, true }); g.fillRoundedRectangle (r, 3);
            Path l; l.startNewSubPath (r.getX() + 2.5f, 134.4f); l.lineTo (r.getRight() - 2.5f, 134.4f); theme::glow (g, l, 2.0f);
        }
        else
        {
            g.setGradientFill ({ theme::tone (Role::background, ov ? 0xff3d4246 : 0xff31363a), 0, r.getY(), theme::tone (Role::background, ov ? 0xff33383b : 0xff2a2e32), 0, r.getBottom(), false }); g.fillRoundedRectangle (r, 3);
            g.setColour (Colour (0x18ffffff)); g.fillRect (r.reduced (3, 0).withHeight (0.7f));
        }
        label (g, tabNames[i], r.getCentreX() - 0.5f, 120.5f, 10.4f, medium, on ? juce::Colours::white : theme::tone (Role::text, 0xffd3d7d9));
    }
}

void Surface::paintBottom (Graphics& g)
{
    g.setGradientFill ({ theme::tone (Role::background, 0xff22272a), 0, 530, theme::tone (Role::background, 0xff1a1d21), 0, 616, false }); g.fillRect (19, 530, designW, 86);
    g.setColour (theme::tone (Role::background, 0xff0e1011)); g.fillRect (19.0f, 530.0f, (float) designW, 1.0f);
    g.setColour (Colour (0x18ffffff)); g.fillRect (19.0f, 531.0f, (float) designW, 0.8f);

    label (g, "ACCESS VIRUS C", 39.5f, 562, 18.0f, semibold, theme::tone (Role::text, 0xffe3e6e7), J::left, 0.97f);
    const auto k = proc.link(); const bool linked = k == Processor::Link::linked, waiting = k == Processor::Link::waiting;
    label (g, linked ? "HARDWARE LINKED" : waiting ? "MIDI OUTPUT OPEN" : "NOT CONNECTED", 40, 580, 9.3f, regular, textDim, J::left, 0.96f);
    label (g, linked ? "CONNECTED via USB/MIDI" : waiting ? "NO REPLY FROM VIRUS" : "SELECT A MIDI PORT", 40, 592, 9.3f, regular, textDim, J::left, 0.96f);

    g.setFont (font (7.4f)); g.setColour (textDim);
    g.drawText ("The Access logo and the Access and Virus trademarks are the property of Access Music. This is an independent project, not affiliated with or endorsed by Access Music.",
                Rectangle<float> (40, 606, 900, 10), J::centredLeft, false);

    label (g, "PITCH", 318.5f, 556.5f, 8.8f, regular, hover == pitchLed ? text : textDim, J::right); theme::led (g, { 328.5f, 556.5f }, pitch.spring);
    label (g, "HOLD", 318.5f, 592, 8.8f, regular, hover == holdLed ? text : textDim, J::right); theme::led (g, { 328.5f, 592 }, hold);
    Path w; w.addTriangle (398, 548, 403.5f, 548, 400.7f, 599); g.setGradientFill ({ theme::tone (Role::text, 0xff9aa1a5), 0, 548, theme::tone (Role::text, 0xff4a5054), 0, 599, false }); g.fillPath (w);

    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < 14; ++i)
        {
            const Rectangle<float> r (963.0f + 10.5f * (float) c, 598.0f - 3.9f * (float) i, 7, 2.6f);
            const bool on = meter[c] * 14 > (float) i;
            if (on) { g.setColour (red.withAlpha (0.25f)); g.fillRoundedRectangle (r.expanded (1), 1); }
            g.setColour (on ? red : theme::dark (0.275f)); g.fillRect (r);
        }
}

// ------------------------------------------------------------------------------------------------ editor

Editor::Editor (Processor& p) : AudioProcessorEditor (p), surface (p), proc (p)
{
    const float s = p.uiScale;                           // read first: every resize below updates it
    setLookAndFeel (&look);
    addAndMakeVisible (surface);
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) designW / designH);
    setResizeLimits (designW * 3 / 4, designH * 3 / 4, designW * 3, designH * 3);
    setSize (juce::roundToInt (designW * s), juce::roundToInt (designH * s));
}

void Editor::resized()
{
    const float s = (float) getWidth() / designW;
    surface.setTransform (juce::AffineTransform::scale (s));
    proc.uiScale = s;
}
}
