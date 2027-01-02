#pragma once
#include "Modulation.h"
#include "Theme.h"

namespace vce
{
/** A display that follows modulation while notes sound. */
struct LiveView
{
    virtual ~LiveView() = default;
    virtual void setLive (const ModMap&) = 0;            // 30 Hz
protected:
    /** Copies the current shifts of some parameters; true when something changed. */
    template <size_t n> static bool take (const ModMap& map, const int (&ids)[n], float (&shift)[n])
    {
        bool changed = false;
        for (size_t i = 0; i < n; ++i)
        {
            const float v = ids[i] > 0 && map[(size_t) ids[i]].live ? map[(size_t) ids[i]].now : 0.0f;
            changed |= ! juce::exactlyEqual (v, shift[i]); shift[i] = v;
        }
        return changed;
    }
};

/** Component bound to one synth parameter. */
class Bound : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Bound (Param&);
    Param& p;
    int value() const { return p.get(); }
    void set (int v) { att.setValueAsCompleteGesture ((float) juce::jlimit (p.def.min, p.def.max, v)); if (onEdit) onEdit(); }
    void showMenu (juce::Component* target = nullptr);
    virtual juce::StringArray menuItems() const { return items (p.def.fmt); }
    std::function<juce::String (int)> toText;            // override when the meaning depends on another parameter
    ModRange mod;                                        // kept up to date by the page
    virtual juce::Rectangle<float> dropArea() const { return getLocalBounds().toFloat(); }       // marked while a source is dragged
    virtual bool isRound() const { return false; }
    std::function<void()> onValue;
    std::function<void()> onEdit;                        // only when changed with this control, not by host or synth
    juce::String valueString() const { return toText ? toText (value()) : p.text(); }
    juce::String getTooltip() override { return p.def.name + juce::String (":  ") + valueString() + (mod.active() ? "   modulated by " + mod.sources : juce::String()); }
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
protected:
    juce::ParameterAttachment att;
    bool hover = false, dragging = false;
};

class Knob : public Bound
{
public:
    enum Style { plain, accent, centreDot };
    Knob (Param&, juce::String label, float radius, Style, bool inverted = false);
    void place (float cx, float cy);                     // centre of the dial, page coordinates
    void paint (juce::Graphics&) override;
    bool hitTest (int, int) override;
    juce::Rectangle<float> dropArea() const override { return juce::Rectangle<float> (radius * 2.5f, radius * 2.5f).withCentre ({ (float) getWidth() / 2, radius * 1.5f }); }
    bool isRound() const override { return true; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { set (p.def.def); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    static void draw (juce::Graphics&, juce::Point<float>, float radius, float norm, Style, bool bipolar, bool hot);
    float labelGap = 0, labelSize = 9.0f;
    bool labelText = true;                               // false: no name, and no value while turning
private:
    juce::String text; float radius; Style style; bool inverted;
    float dragValue = 0, wheel = 0; int lastY = 0;
};

class Fader : public Bound
{
public:
    Fader (Param&, juce::String label, float trackHeight = 58);
    void place (float cx, float top);                    // centre line and top of the track
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { if (dragging) { dragging = false; att.endGesture(); repaint(); } }
    void mouseDoubleClick (const juce::MouseEvent&) override { set (p.def.def); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { set (value() + (w.deltaY > 0 ? 2 : -2)); }
private:
    juce::String text; float track, grab = 0;
};

/** LED with a caption that sets the parameter to one value (radio) or toggles between two. */
class LedButton : public Bound
{
public:
    LedButton (Param&, juce::String caption, int onValue, int offValue = -1);
    void place (float ledX, float cy, float width);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    std::function<bool (int)> isLit;                     // default: value == onValue
    std::function<juce::String()> caption;
    bool menuOnClick = false;
private:
    juce::String text; int on, off;
};

/** Red display showing the current choice; click for the list. */
class Selector : public Bound
{
public:
    Selector (Param&, juce::String label);
    void setChoices (juce::StringArray);
    juce::StringArray menuItems() const override { return choices.isEmpty() ? Bound::menuItems() : choices; }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { showMenu(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    juce::String text;
    juce::StringArray choices;
};

/** Red display with the value of a knob next to it; drag it like the knob, double-click for the default. */
class ValueBox : public Bound
{
public:
    using Bound::Bound;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { dragging = true; start = value(); att.beginGesture(); }
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; att.endGesture(); repaint(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { set (p.def.def); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { set (value() + (w.deltaY > 0 ? 1 : -1)); }
private:
    int start = 0;
};

/** Red display with a waveform; click for the list. */
class WaveBox : public Bound, public LiveView
{
public:
    enum Kind { osc, osc3, lfo, line };                  // line = plain grey icon, no display
    WaveBox (Param&, juce::String label, Kind, Param* shape = nullptr, Param* pw = nullptr);   // for an LFO, shape is its symmetry
    void place (juce::Rectangle<float> box, float labelY);
    void setLive (const ModMap& m) override { if (take (m, { shape != nullptr ? shape->def.id : 0, pw != nullptr ? pw->def.id : 0 }, shift)) repaint(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { showMenu(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { set (value() + (w.deltaY > 0 ? -1 : 1)); }
private:
    juce::String text; Kind kind; Param *shape, *pw;
    juce::Rectangle<float> box; float labelY = 0, shift[2] {};
    std::vector<std::unique_ptr<juce::ParameterAttachment>> extra;
};

class PushButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PushButton (juce::String t, std::function<void()> f = {}) : onClick (std::move (f)), text (std::move (t)) {}
    std::function<void()> onClick;
    juce::String text;
    bool active = false;
    void setActive (bool a) { if (a != active) { active = a; repaint(); } }
    void setText (const juce::String& t) { if (t != text) { text = t; repaint(); } }
    void paint (juce::Graphics& g) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { repaint(); if (contains (e.getPosition()) && onClick) onClick(); }
};
}
