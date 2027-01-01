#pragma once
#include "Pages.h"

namespace vce
{
/** A modulation source: drag it onto a knob. The line along the bottom shows its current value. */
class SourceChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    SourceChip (Processor&, int source, juce::String caption);           // source 0: a chip on which any source can be chosen
    int source() const { return fixed != 0 ? fixed : proc.uiSource; }
    std::function<void (juce::Point<float>)> onDrag;                     // own coordinates
    std::function<void()> onDrop;
    void refresh();
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override { moving = false; }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    Processor& proc; int fixed; juce::String text; float level = 0; int shown = 0; bool moving = false;
};

/** Transparent layer over the window: marks the possible destinations while a source is dragged. */
class ModLayer : public juce::Component
{
public:
    ModLayer() { setInterceptsMouseClicks (false, false); }
    void setPage (Page* p) { page = p; hot = nullptr; targets.clear(); if (src != 0) collect(); repaint(); }
    void drag (int source, juce::Point<float>);
    Bound* drop();                                                       // ends the drag; the control under the pointer, if it can be modulated
    bool dragging() const { return src != 0; }
    int source() const { return src; }
    juce::Point<float> position() const { return pos; }
    void say (const juce::String&);                                      // short message at the pointer
    void refresh() { if (ticks > 0 && --ticks == 0) { message.clear(); setVisible (false); } }
    void paint (juce::Graphics&) override;
private:
    void collect();
    juce::Component::SafePointer<Page> page; juce::Component::SafePointer<Bound> hot;
    std::vector<juce::Component::SafePointer<Bound>> targets;
    int src = 0, ticks = 0; juce::Point<float> pos; juce::String message;
};

/** Small panel next to a knob with everything that modulates it: drag an amount, remove or add a source. */
class ModPopup : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ModPopup (Processor&);
    void open (Param&, juce::Rectangle<float> besides, int highlight = 0);
    void close() { if (isVisible()) { setVisible (false); endDrag(); } }
    void refresh();
    const std::vector<Route>& list() const { return routes; }
    juce::Rectangle<float> amountArea (int row) const { return rowArea (row).withTrimmedLeft (66).withTrimmedRight (20); }
    juce::Rectangle<float> removeArea (int row) const { const auto r = rowArea (row); return r.withTrimmedLeft (r.getWidth() - 18); }
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { endDrag(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    juce::Rectangle<float> rowArea (int row) const { return { 5, 20 + 21 * (float) row, (float) getWidth() - 10, 19 }; }
    int rowAt (juce::Point<float>) const;
    void load (int highlight);
    void endDrag();
    void addMenu();
    Processor& proc; Param* target = nullptr; juce::Rectangle<int> anchor;
    std::vector<Route> routes; std::vector<int> values;
    juce::String note;
    int lit = -1, over = -1, active = -1; float start = 0;
};
}
