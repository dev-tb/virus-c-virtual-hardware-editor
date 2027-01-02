#pragma once
#include "Controls.h"

namespace vce
{
/** Everything is laid out in the pixel coordinates of the design mockup; the window frame starts at (19,33). */
constexpr int originX = 19, originY = 33, designW = 979, designH = 583;
constexpr int pageTop = 136, pageBottom = 530;
enum Tab { easyTab, mainTab, lfoTab, fxTab, arpTab, configTab, browserTab, numTabs, themeTab = numTabs };   // themeTab has no button in the tab bar

class Page : public juce::Component
{
public:
    explicit Page (Processor& pr) : proc (pr) { setInterceptsMouseClicks (true, true); }
    void paint (juce::Graphics&) override;
    virtual void refresh() {}                            // 30 Hz while visible
    ModMap updateModulation();                           // same
    bool canModulate (int id) const { return modDestination (proc, id) > 0; }
    std::function<void (int)> goTo;                      // switches to another tab
protected:
    template <class T, class... Args> T& make (Args&&... a)
    {
        auto c = std::make_unique<T> (std::forward<Args> (a)...);
        auto& r = *c; addAndMakeVisible (r); owned.push_back (std::move (c)); return r;
    }
    void panel (float x, float y, float r, float b, juce::String title, juce::String sub = {});
    Knob& knob (int id, juce::String label, float cx, float cy, Knob::Style = Knob::plain, float radius = 18, bool inverted = false);
    Fader& fader (int id, juce::String label, float cx, float top, float h = 58);
    LedButton& led (int id, juce::String caption, float x, float y, float w, int on, int off = -1);
    Selector& select (int id, juce::String label, float x, float y, float w);
    virtual void paintPage (juce::Graphics&) {}

    Processor& proc;
    struct PanelDef { juce::Rectangle<float> r; juce::String title, sub; };
    std::vector<PanelDef> panels;
    std::vector<std::unique_ptr<juce::Component>> owned;
};

std::unique_ptr<Page> makePage (int tab, Processor&);
std::unique_ptr<Page> makeThemePage (Processor&);
}
