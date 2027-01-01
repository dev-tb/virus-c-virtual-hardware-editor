#pragma once
#include "ModDrag.h"

namespace vce
{
class Keyboard : public juce::Component
{
public:
    explicit Keyboard (Processor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { play (e); }
    void mouseDrag (const juce::MouseEvent& e) override { play (e); }
    void mouseUp (const juce::MouseEvent&) override { release(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void refresh();
private:
    static constexpr int whites = 25;
    juce::Rectangle<float> key (int note) const;
    int noteAt (juce::Point<float>) const;
    void play (const juce::MouseEvent&);
    void release();
    Processor& proc; int low = 41, held = -1; std::array<bool, 128> shown {};
};

class Wheel : public juce::Component, public juce::SettableTooltipClient
{
public:
    Wheel (bool springs, std::function<void (float)> f) : spring (springs), onMove (std::move (f)), pos (springs ? 0.5f : 0.0f) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { start = pos; }
    void mouseDrag (const juce::MouseEvent& e) override { move (start - (float) e.getDistanceFromDragStartY() / 45.0f); }
    void mouseUp (const juce::MouseEvent&) override { if (spring) move (0.5f); }
    bool spring;
private:
    void move (float v) { v = juce::jlimit (0.0f, 1.0f, v); if (! juce::approximatelyEqual (v, pos)) { pos = v; onMove (v); repaint(); } }
    std::function<void (float)> onMove; float pos, start = 0;
};

/** One of the two assignable knobs of the synth, on every page: turns the parameter it is assigned to in this sound. */
class SoftKnob : public juce::Component, public juce::SettableTooltipClient
{
public:
    SoftKnob (Processor&, int index);
    void refresh (const ModMap&);                        // 30 Hz
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent& e) override { setOver (e.position.y >= labelTop || target == 0 ? 2 : 1); }
    void mouseExit (const juce::MouseEvent&) override { setOver (0); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    juce::String getTooltip() override;
    void choose (int id);                                // an entry of the menu
    Knob* knob() const { return dial.get(); }            // null when nothing or a MIDI controller is assigned
    static constexpr int nameItem = 1000, modeItem = 2000;
private:
    static constexpr float radius = 13, labelTop = 40;             // the display is below the dial
    void setOver (int o) { if (o != over) { over = o; repaint(); } }
    void showMenu();
    juce::String title() const;
    Processor& proc; const int index; Param &dest, &name, &mode;
    std::unique_ptr<Knob> dial;
    int target = 0, shownDest = -1, over = 0, start = 0; juce::String shown;
};

/** Knob for the plugin's own output gain (not a synth parameter). */
class OutputKnob : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit OutputKnob (juce::AudioParameterFloat&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { att.beginGesture(); start = p.convertTo0to1 (p.get()); }
    void mouseDrag (const juce::MouseEvent& e) override { att.setValueAsPartOfGesture (p.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, start - (float) e.getDistanceFromDragStartY() / 200.0f))); }
    void mouseUp (const juce::MouseEvent&) override { att.endGesture(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { att.setValueAsCompleteGesture (0.0f); }
private:
    juce::AudioParameterFloat& p; juce::ParameterAttachment att; float start = 0;
};

/** Header, tabs, page area and performance strip at 1x mockup scale; the editor scales it. */
class Surface : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit Surface (Processor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { setHover (0); }
    juce::String getTooltip() override;
    void showTab (int);
    void dragSource (int source, juce::Point<float> at);         // from a source chip, in the coordinates of this component
    void dropSource();
    ModPopup modPopup;
    SoftKnob soft1, soft2;
private:
    /** Sees every click in the window: closes the popup, and opens it with the right button on a knob. */
    struct Watcher : juce::MouseListener { Surface& s; explicit Watcher (Surface& x) : s (x) {} void mouseDown (const juce::MouseEvent&) override; } watcher { *this };

    enum Zone { none, tab0 = 1, preset = 20, patchMenu, catMenu, prev, next, pitchLed, holdLed, bpmZone };
    int zoneAt (juce::Point<float>) const;
    void setHover (int z) { if (z != hover) { hover = z; repaint(); } }
    void timerCallback() override;
    void showPatchMenu(); void showCategoryMenu(); void showTempoMenu(); void editTempo();
    void paintHeader (juce::Graphics&); void paintTabs (juce::Graphics&); void paintBottom (juce::Graphics&);

    Processor& proc;
    std::unique_ptr<Page> page;
    ModLayer layer; std::vector<std::unique_ptr<SourceChip>> chips; int tabTicks = 0;
    Keyboard keyboard; Wheel pitch, mod; Knob master; OutputKnob output;
    juce::TextEditor bpmEdit; bool bpmDrag = false; int bpmStart = 0;
    int hover = 0; bool hold = false; juce::String stateKey; float meter[2] {}; int themeRevision = theme::revision;
};

class Editor : public juce::AudioProcessorEditor
{
public:
    explicit Editor (Processor&);
    ~Editor() override { setLookAndFeel (nullptr); }
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff1d2124)); }
private:
    juce::SharedResourcePointer<theme::Assets> assets;   // first member: outlives everything that draws
public:
    Surface surface;
private:
    Processor& proc; theme::Look look; juce::TooltipWindow tips { this, 600 };
};
}
