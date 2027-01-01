#include "Pages.h"
#include <complex>

namespace vce
{
using namespace theme;
using J = juce::Justification;
using K = Knob;

// ------------------------------------------------------------------------------------------------ Page

void Page::paint (Graphics& g)
{
    g.addTransform (juce::AffineTransform::translation (-(float) originX, -(float) pageTop));
    for (auto& p : panels)
    {
        theme::panel (g, p.r, p.title.isEmpty() ? 0.0f : 20.5f);
        const float x = p.r.getX() + 8, y = p.r.getY() + 10.5f;
        theme::label (g, p.title, x, y, 10.6f, semibold, text, J::left);
        if (p.sub.isNotEmpty())
            theme::label (g, p.sub, x + juce::GlyphArrangement::getStringWidth (font (10.6f, semibold), p.title) + 4, y, 10.2f, regular, theme::tone (Role::text, 0xffbfc4c7), J::left);
    }
    paintPage (g);
}

void Page::panel (float x, float y, float r, float b, juce::String t, juce::String s) { panels.push_back ({ { x, y, r - x, b - y }, std::move (t), std::move (s) }); }

Knob& Page::knob (int id, juce::String l, float cx, float cy, K::Style s, float r, bool inv)
{
    auto& k = make<Knob> (proc.param (id), std::move (l), r, s, inv);
    k.place (cx - originX, cy - pageTop);
    return k;
}
Fader& Page::fader (int id, juce::String l, float cx, float top, float h) { auto& f = make<Fader> (proc.param (id), std::move (l), h); f.place (cx - originX, top - pageTop); return f; }
LedButton& Page::led (int id, juce::String c, float x, float y, float w, int on, int off) { auto& b = make<LedButton> (proc.param (id), std::move (c), on, off); b.place (x - originX, y - pageTop, w); return b; }
Selector& Page::select (int id, juce::String l, float x, float y, float w)
{
    auto& s = make<Selector> (proc.param (id), l);
    s.setBounds (juce::roundToInt (x) - originX, juce::roundToInt (y) - pageTop, juce::roundToInt (w), l.isEmpty() ? 20 : 33);
    return s;
}

ModMap Page::updateModulation()
{
    const auto map = modulation (proc);
    for (auto& c : owned)
        if (auto* b = dynamic_cast<Bound*> (c.get()); b != nullptr && b->p.def.id < C)
            if (auto& m = map[(size_t) b->p.def.id]; ! (m == b->mod)) { b->mod = m; b->repaint(); }
    for (auto& c : owned) if (auto* v = dynamic_cast<LiveView*> (c.get())) v->setLive (map);
    for (size_t i = 0; i < map.size(); ++i) proc.motion.offset[i] = map[i].live ? map[i].now : 0.0f;
    return map;
}

static void vsep (Graphics& g, float x, float y1, float y2) { theme::separator (g, x, y1, x, y2); }
static void hsep (Graphics& g, float x1, float x2, float y) { theme::separator (g, x1, y, x2, y); }
static void head (Graphics& g, const juce::String& s, float x, float y) { theme::label (g, s, x, y, 9.8f, semibold, text, J::left); }

// ------------------------------------------------------------------------------------------------ displays

/** Frequency response of both filters, moving along with the modulation while a note sounds.
    Drag a peak: horizontal = cutoff, vertical = resonance. */
class FilterDisplay : public juce::Component, public juce::SettableTooltipClient, public LiveView
{
public:
    explicit FilterDisplay (Processor& p) : proc (p)
    {
        for (int id : { Cut1, Cut2, Res1, Res2, F1Mode, F2Mode, CutLink })
            atts.push_back (std::make_unique<juce::ParameterAttachment> (p.param (id), [this] (float) { repaint(); }));
        setTooltip ("Drag: cutoff and resonance");
    }

    int cutoff (int f) const                             // Filter 2 is an offset to filter 1 while linked
    {
        const int c1 = proc.param (Cut1).get(), c2 = proc.param (Cut2).get();
        return f == 0 ? c1 : proc.param (CutLink).get() ? juce::jlimit (0, 127, c1 + c2 - 64) : c2;
    }

    void setLive (const ModMap& m) override { if (take (m, { Cut1, Cut2, Res1, Res2 }, shift)) repaint(); }

    float response (int f, float x, bool live) const     // 0..1 display height
    {
        const int mode = proc.param (f == 0 ? F1Mode : F2Mode).get();
        const float fc = 0.06f + 0.88f * juce::jlimit (0.0f, 1.0f, (float) cutoff (f) / 127.0f + (live ? shift[f] : 0.0f));
        const float res = juce::jlimit (0.0f, 1.0f, (float) proc.param (f == 0 ? Res1 : Res2).get() / 127.0f + (live ? shift[2 + f] : 0.0f));
        const float w = std::pow (2.0f, (x - fc) * 10.0f), q = 0.6f + 5.0f * std::pow (res, 1.5f);
        const std::complex<float> s (0, w), den = s * s + s / q + 1.0f;
        std::complex<float> num = 1.0f;
        if (mode == 1) num = s * s; else if (mode == 2) num = s / q * juce::jmax (1.0f, q * 0.8f); else if (mode == 3) num = s * s + 1.0f;
        const float db = 20 * std::log10 (juce::jmax (1.0e-4f, std::abs (num / den)));
        return juce::jlimit (0.0f, 0.97f, 0.52f + db / 52.0f);
    }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1);
        theme::lcd (g, r, 3);
        const auto in = r.reduced (6, 7);
        const float mid = in.getBottom() - in.getHeight() * 0.52f;
        g.setColour (red.withAlpha (0.18f)); g.fillRect (in.getX(), mid, in.getWidth(), 0.8f);

        for (int f = 1; f >= 0; --f)
        {
            auto curve = [&] (bool live)
            {
                Path c;
                for (int i = 0; i <= 160; ++i)
                {
                    const float x = (float) i / 160;
                    const Point<float> pt (in.getX() + x * in.getWidth(), in.getBottom() - response (f, x, live) * in.getHeight());
                    i == 0 ? c.startNewSubPath (pt) : c.lineTo (pt);
                }
                return c;
            };
            const auto p = curve (true);
            if (std::abs (shift[f]) + std::abs (shift[2 + f]) > 0)       // the setting itself stays visible as a thin line
            {
                g.setColour (redText.withAlpha (0.45f)); g.strokePath (curve (false), juce::PathStrokeType (0.8f));
            }
            Path fill (p); fill.lineTo (in.getBottomRight()); fill.lineTo (in.getBottomLeft()); fill.closeSubPath();
            g.setGradientFill ({ red.withAlpha (0.42f), 0, in.getY(), red.withAlpha (0.10f), 0, in.getBottom(), false }); g.fillPath (fill);
            theme::glow (g, p, 1.5f, f == active ? 1.0f : 0.75f);
        }
        static const char* names[] { "LP", "HP", "BP", "BS", "A1", "A2", "A3", "A4" };
        for (int f = 0; f < 2; ++f)
            theme::label (g, juce::String (f + 1) + " " + names[proc.param (f == 0 ? F1Mode : F2Mode).get()], f == 0 ? r.getX() + 6 : r.getRight() - 6, r.getY() + 9,
                          8.0f, medium, redHot, f == 0 ? J::left : J::right);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const float x = norm (e.position.x);
        active = std::abs (x - (float) cutoff (0)) <= std::abs (x - (float) cutoff (1)) ? 0 : 1;
        start = { cutoff (active), res().get() };
        cut().beginChangeGesture(); res().beginChangeGesture(); dragging = true;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        auto put = [] (Param& p, int v) { p.setValueNotifyingHost (p.convertTo0to1 ((float) juce::jlimit (0, 127, v))); };
        int c = juce::jlimit (0, 127, start.x + juce::roundToInt ((float) e.getDistanceFromDragStartX() * 127.0f / (float) getWidth()));
        if (active == 1 && proc.param (CutLink).get()) c = c - proc.param (Cut1).get() + 64;
        put (cut(), c); put (res(), start.y - e.getDistanceFromDragStartY());
    }
    void mouseUp (const juce::MouseEvent&) override { if (dragging) { cut().endChangeGesture(); res().endChangeGesture(); dragging = false; } }

private:
    float norm (float x) const { return ((x - 7) / (float) (getWidth() - 14) - 0.06f) / 0.88f * 127.0f; }
    Param& cut() { return proc.param (active == 0 ? Cut1 : Cut2); }
    Param& res() { return proc.param (active == 0 ? Res1 : Res2); }
    Processor& proc; int active = 0; bool dragging = false; juce::Point<int> start; float shift[4] {};
    std::vector<std::unique_ptr<juce::ParameterAttachment>> atts;
};

/** Picture of the saturation stage. Drag up or down for the amount. The shapes illustrate the type and
    amount of distortion; they are not measured from the synth. */
class SaturationDisplay : public juce::Component, public juce::SettableTooltipClient, public LiveView
{
public:
    explicit SaturationDisplay (Processor& p) : curve (p.param (SatCurve)), amount (p.param (OscVol)), att (amount, [this] (float) { repaint(); }), curveAtt (curve, [this] (float) { repaint(); }) {}

    juce::String getTooltip() override { return "Saturation:  " + curve.text() + ", amount " + amount.text() + ".  Drag up or down for the amount"; }

    void setLive (const ModMap& m) override { if (take (m, { OscVol }, shift)) repaint(); }

    float shape (float x) const                          // x and result -1..1
    {
        const float d = juce::jlimit (0.0f, 1.0f, ((float) (amount.get() - 64) + 127.0f * shift[0]) / 63.0f), pi = juce::MathConstants<float>::pi;
        auto soft = [x] (float k) { return std::tanh (k * x) / std::tanh (k); };
        auto steps = [d] (float v) { const float n = 12.0f - 10.0f * d; return std::round (v * n) / n; };
        switch (curve.get())
        {
            case 1:  return soft (1.0f + 3.0f * d);
            case 2:  return soft (1.5f + 5.0f * d);
            case 3:  return soft (2.0f + 9.0f * d);
            case 4:  { const float u = juce::jlimit (-1.0f, 1.0f, x * (1.2f + 6.0f * d)); return 1.5f * u - 0.5f * u * u * u; }
            case 5:  return juce::jlimit (-1.0f, 1.0f, x * (1.4f + 6.0f * d));
            case 6:  return std::sin (x * pi * (0.5f + 2.0f * d));
            case 7:  { const float m = 0.3f + 0.7f * d; return x * (1 - m) + std::abs (x) * m; }
            case 8:  return juce::jlimit (-1.0f, 1.0f, steps (x));
            case 9: case 10: return std::sin (pi * steps (x)) * 0.9f;                                             // wave over time, held in steps
            case 11: case 12: return 0.6f - 1.6f * juce::jmax (0.0f, x + 0.7f * d);                                // level over frequency
            case 13: case 14: return 0.6f - 1.6f * juce::jmax (0.0f, -x + 0.7f * d);
            default: return x;
        }
    }

    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1);
        theme::lcd (g, r, 3, isMouseOverOrDragging());
        const auto in = r.withTrimmedTop (18).withTrimmedBottom (7).reduced (6, 0);
        g.setColour (red.withAlpha (0.18f));
        g.fillRect (in.getX(), in.getCentreY(), in.getWidth(), 0.8f); g.fillRect (in.getCentreX(), in.getY(), 0.8f, in.getHeight());
        Path p;
        for (int i = 0; i <= 160; ++i)
        {
            const float x = (float) i / 80 - 1;
            const Point<float> pt (in.getCentreX() + x * in.getWidth() / 2, in.getCentreY() - juce::jlimit (-1.0f, 1.0f, shape (x)) * in.getHeight() / 2);
            i == 0 ? p.startNewSubPath (pt) : p.lineTo (pt);
        }
        theme::glow (g, p, 1.5f, curve.get() == 0 ? 0.4f : 1.0f);
        theme::label (g, "SAT", r.getX() + 6, r.getY() + 9, 8.0f, medium, redHot, J::left);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override { start = amount.get(); att.beginGesture(); }
    void mouseDrag (const juce::MouseEvent& e) override { att.setValueAsPartOfGesture ((float) juce::jlimit (0, 127, start - e.getDistanceFromDragStartY())); }
    void mouseUp (const juce::MouseEvent&) override { att.endGesture(); }
private:
    Param &curve, &amount; juce::ParameterAttachment att, curveAtt; int start = 0; float shift[1] {};
};

static void arrowHead (Path& p, float x, float y, float s) { p.startNewSubPath (x - s, y - s); p.lineTo (x, y); p.lineTo (x - s, y + s); }

/** Red display with the signal path through the filters; click to choose.
    Serial: F1 -4-> F2 or F1 -6-> F2, the number being the poles as in "Serial 4" and "Serial 6".
    Parallel: -F1-> above -F2->, both fed by one input. Split: the same, each with its own input. */
class RoutingDisplay : public Bound
{
public:
    using Bound::Bound;
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(), b = r.withTrimmedBottom (17).reduced (1);
        const int v = value();
        theme::lcd (g, b, 2.5f, hover);
        Path p;
        auto name = [&] (const char* t, float x, float y, float size) { theme::label (g, t, x, y, size, medium, redHot); };
        if (v <= 1)
        {
            const float cx = b.getCentreX(), y = b.getCentreY();
            name ("F1", cx - 32, y, 12); name (v == 0 ? "4" : "6", cx - 2, y, 12); name ("F2", cx + 32, y, 12);
            p.startNewSubPath (cx - 22, y); p.lineTo (cx - 8, y);
            p.startNewSubPath (cx + 4, y);  p.lineTo (cx + 21, y); arrowHead (p, cx + 21, y, 3.4f);
        }
        else
        {
            const auto a = b.reduced (15, 11); const float x = a.getX() + a.getWidth() * 0.45f;
            for (float y : { a.getY(), a.getBottom() })
            {
                name (y == a.getY() ? "F1" : "F2", x, y, 11);
                p.startNewSubPath (a.getX(), y); p.lineTo (x - 9, y);
                p.startNewSubPath (x + 9, y); p.lineTo (a.getRight(), y); arrowHead (p, a.getRight(), y, 2.9f);
            }
            if (v == 2) { p.startNewSubPath (a.getX(), a.getY()); p.lineTo (a.getX(), a.getBottom()); p.startNewSubPath (a.getX() - 7, a.getCentreY()); p.lineTo (a.getX(), a.getCentreY()); }
        }
        theme::glow (g, p, 1.4f, 1.0f);
        theme::label (g, hover ? valueString() : "FILTER ROUTING", r.getCentreX(), r.getBottom() - 7, 9.0f, regular, hover ? redText : text);
    }
    void mouseDown (const juce::MouseEvent&) override { showMenu(); }
};

/** Velocities of the most recent notes; click to choose the arpeggiator pattern. */
class NoteBars : public Bound
{
public:
    explicit NoteBars (Processor& pr) : Bound (pr.param (ArpPat)), proc (pr) { onValue = [this] { repaint(); }; }
    juce::String getTooltip() override { return "Velocity of recent notes.  Arp pattern " + p.text() + ": click to change"; }
    void refresh() { if (shown != proc.noteHistory) { shown = proc.noteHistory; repaint(); } }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        theme::lcd (g, r, 2.5f, hover);
        const auto in = r.reduced (3, 2.5f);
        const float w = in.getWidth() / 17;
        for (int i = 0; i < 17; ++i)
        {
            const float v = (float) proc.noteHistory[(size_t) i] / 127.0f, h = 1.6f + v * (in.getHeight() - 1.6f);
            auto b = Rectangle<float> (in.getX() + (float) i * w + 0.7f, in.getBottom() - h, w - 1.4f, h);
            g.setColour (v > 0 ? theme::dark (0.74f) : redDim.withAlpha (0.5f)); g.fillRect (b);
            if (v > 0) { g.setColour (redHot); g.fillRect (b.withHeight (1.4f)); }
        }
    }
    void mouseDown (const juce::MouseEvent&) override { showMenu(); }
private:
    Processor& proc; std::array<int, 17> shown {};
};

// ------------------------------------------------------------------------------------------------ helper for the detail pages

struct Item { int id; const char* label; K::Style style = K::plain; };

class DetailPage : public Page
{
protected:
    using Page::Page;
    /** Row of evenly spaced knobs between x1 and x2; list parameters become selectors. */
    void row (float x1, float x2, float cy, std::initializer_list<Item> list, float radius = 18, float labelSize = 8.5f)
    {
        const float step = (x2 - x1) / (float) list.size();
        float x = x1 + step / 2;
        for (auto& i : list)
        {
            if (i.id >= 0)
            {
                if (items (proc.param (i.id).def.fmt).isEmpty() || i.style != K::plain) knob (i.id, i.label, x, cy, i.style, radius).labelSize = labelSize;
                else { const float w = juce::jmin (step - 6, 96.0f); select (i.id, i.label, x - w / 2, cy - 3, w); }
            }
            x += step;
        }
    }
};

// ------------------------------------------------------------------------------------------------ OSC / FILTER: the mockup

class MainPage : public DetailPage
{
public:
    explicit MainPage (Processor& pr) : DetailPage (pr)
    {
        panel (31, 148, 504, 382, "OSCILLATORS");
        panel (513, 148, 986, 382, "FILTERS");
        panel (31, 390, 504, 520, "ENVELOPES & LFOs");
        panel (513, 390, 986, 520, "EFFECTS");

        // Oscillators. Columns follow the mockup; where the Virus has no such parameter for an
        // oscillator, the slot holds its closest relative and is labelled accordingly.
        const float y[] { 198, 271.5f, 345.5f }, x[] { 72, 192, 259, 326, 393.5f, 469.5f };
        knob (O1Shape, "SHAPE", x[0], y[0], K::accent);     knob (O1Semi, "SEMITONE", x[1], y[0], K::centreDot);
        knob (O1Key, "KEY FOLLOW", x[2], y[0]);             knob (RingVol, "RING MOD", x[3], y[0], K::accent);
        knob (O1PW, "PULSE WIDTH", x[4], y[0], K::accent);  knob (OscBal, "MIX", x[5], y[0], K::plain, 18, true);
        knob (O2Shape, "SHAPE", x[0], y[1], K::accent);     knob (O2Semi, "SEMITONE", x[1], y[1], K::centreDot);
        knob (O2Detune, "DETUNE", x[2], y[1]);              knob (O2FM, "FM", x[3], y[1], K::accent);
        knob (O2PW, "PULSE WIDTH", x[4], y[1], K::accent);  knob (OscBal, "MIX", x[5], y[1]);
        knob (O3Mode, "SHAPE", x[0], y[2], K::accent);      knob (O3Semi, "SEMITONE", x[1], y[2], K::centreDot);
        knob (O3Det, "DETUNE", x[2], y[2]);                 knob (SubVol, "SUB VOLUME", x[3], y[2], K::accent);
        knob (NoiseVol, "NOISE", x[4], y[2], K::accent);    knob (O3Vol, "MIX", x[5], y[2]);
        wave (O1Wave, WaveBox::osc, y[0], O1Shape, O1PW);
        wave (O2Wave, WaveBox::osc, y[1], O2Shape, O2PW);
        wave (O3Mode, WaveBox::osc3, y[2]);

        auto place = [] (juce::Component& c, float px, float py, float w, float h) { c.setBounds (Rectangle<float> (px - originX, py - pageTop, w, h).toNearestInt()); };

        // Unison sits in the title bar of the oscillators: number of voices, then three values to drag
        place (make<Selector> (proc.param (UniMode), ""), 199, 150, 58, 17);
        place (make<ValueBox> (proc.param (UniDet)), 303, 150, 34, 17);
        place (make<ValueBox> (proc.param (UniPan)), 382, 150, 34, 17);
        place (make<ValueBox> (proc.param (UniLfo)), 462, 150, 34, 17);

        // Filters: every filter parameter lives in this panel, one row of knobs per filter
        knob (Cut1, "CUTOFF 1", 557, 208, K::accent, 25);
        cut2 = &knob (Cut2, "CUTOFF 2", 641, 208, K::accent, 25);
        place (make<Selector> (proc.param (F1Mode), ""), 520, 250, 74, 20);
        place (make<Selector> (proc.param (F2Mode), ""), 604, 250, 74, 20);
        led (CutLink, "Link", 587, 177, 34, 1, 0).setTooltip ("Cutoff 2 follows cutoff 1; the knob then sets the distance");
        for (int f = 0; f < 2; ++f)
        {
            const float y = f ? 241.0f : 192.0f;
            const int ids[] { f ? Res2 : Res1, f ? Env2 : Env1, f ? Key2 : Key1, f ? VEnv2 : VEnv1, f ? VRes2 : VRes1 };
            const char* names[] { "RESONANCE", "ENV AMT", "KEY FLW", "VEL > ENV", "VEL > RES" };
            for (int i = 0; i < 5; ++i)
            {
                auto& k = knob (ids[i], names[i], 713.0f + 49 * (float) i, y, i == 0 ? K::accent : K::plain, 14); k.labelSize = 7.6f;
                if (i < 3) sel[f][i] = &k;
            }
            auto& pol = select (f ? F2Pol : F1Pol, "ENV POL", 934, y - 9, 47);
            pol.toText = [] (int v) { return juce::String (v ? "Pos" : "Neg"); };
        }
        for (int f = 0; f < 2; ++f)
            for (int i = 0; i < 3; ++i)                  // with "1+2" these knobs move together, as on the hardware
                sel[f][i]->onEdit = [this, f, i] { auto& o = *sel[1 - f][i]; const int v = sel[f][i]->value(); if (proc.param (FiltSel).get() == 2 && o.value() != v) o.set (v); };

        knob (OscVol, "SATURATION", 574, 310, K::accent, 23).setTooltip ("Osc Volume: values above 0 drive the saturation stage");
        place (make<Selector> (proc.param (SatCurve), ""), 520, 353, 108, 20);
        place (make<SaturationDisplay> (proc), 638, 278, 72, 95);
        place (make<FilterDisplay> (proc), 714, 278, 164, 95);
        place (make<RoutingDisplay> (proc.param (Routing)), 886, 277, 92, 58);
        knob (FiltBal, "BALANCE", 906, 353, K::centreDot, 11).labelSize = 7.6f;
        knob (KeyBase, "KEY BASE", 957, 353, K::plain, 11).labelSize = 7.6f;
        for (int i = 0; i < 3; ++i)
        {
            auto& b = make<PushButton> (items (Fmt::filterSelect)[i], [this, i] { auto& p = proc.param (FiltSel); p.setValueNotifyingHost (p.convertTo0to1 ((float) i)); });
            b.setTooltip (i == 2 ? juce::String ("Resonance, envelope amount and key follow of both filters move together") : "The knobs on the synth control filter " + b.text);
            place (b, 904.0f + 25 * (float) i, 151, 24, 14.5f); fsel[i] = &b;
        }
        filterSel = std::make_unique<juce::ParameterAttachment> (proc.param (FiltSel), [this] (float v) { showFilter ((int) v); });
        showFilter (proc.param (FiltSel).get());
        cut2->toText = [&pr = proc] (int v) { return pr.param (CutLink).get() ? valueText (Fmt::signed_, v) : juce::String (v); };

        // Envelopes & LFOs
        auto first = owned.size();
        const char* n[] { "ATTACK", "DECAY", "SUSTAIN", "RELEASE" };
        const int fe[] { FA, FD, FS, FR }, ae[] { AA, AD, AS, AR };
        const float fx[] { 56, 93, 130, 167 }, ax[] { 219, 256, 293, 330 };
        for (int i = 0; i < 4; ++i) { fader (fe[i], n[i], fx[i], 437); fader (ae[i], n[i], ax[i], 437); }
        led (L1Mode, "Poly", 372, 443.5f, 52, 0); led (L1Mode, "Mono", 372, 459, 52, 1);
        led (L2Mode, "Poly", 445.5f, 443.5f, 52, 0); led (L2Mode, "Mono", 445.5f, 459, 52, 1);
        make<WaveBox> (proc.param (L1Shape), "", WaveBox::lfo, &proc.param (L1Sym)).place ({ 367.0f - originX, 475.0f - pageTop, 54, 24 }, 507.0f - pageTop);
        make<WaveBox> (proc.param (L2Shape), "", WaveBox::lfo, &proc.param (L2Sym)).place ({ 440.0f - originX, 475.0f - pageTop, 55, 24 }, 507.0f - pageTop);

        collect (0, first);

        // Effects
        place (make<Selector> (proc.param (DlyMode), ""), 520, 432, 138, 20);
        knob (DlyTime, "TIME", 542, 484); knob (DlyFb, "FEEDBACK", 589.5f, 485, K::accent, 11).labelSize = 7.4f; knob (FxSend, "VOLUME", 633, 484);
        knob (DistInt, "INTENSITY", 740, 457, K::accent, 21);
        place (make<Selector> (proc.param (DistCurve), ""), 684, 493, 112, 20);
        auto onOff = [&] (int id, const char* t, float px, float py) { led (id, t, px, py, 56, 64, 0).isLit = [] (int v) { return v > 0; }; };
        onOff (ChoMix, "Chorus", 829.5f, 443.5f); onOff (PhMix, "Phaser", 887.5f, 443.5f); onOff (BoostInt, "Boost", 887.5f, 457.5f);
        make<WaveBox> (proc.param (ChoShape), "", WaveBox::line).place ({ 940.0f - originX, 437.5f - pageTop, 29, 11 }, 457.5f - pageTop);
        knob (ChoMix, "CHORUS", 846, 485, K::plain, 14); knob (PhMix, "PHASER", 900, 485, K::plain, 14); knob (BoostInt, "BOOST", 954, 485, K::plain, 14);

        // Details: everything about the oscillators that has no place in the mockup
        first = owned.size();
        row (35, 500, 435, { { O2Key, "KEY FOLLOW 2" }, { VO1Shape, "VEL > SHAPE 1" }, { VO2Shape, "VEL > SHAPE 2" }, { VPW, "VEL > PW" }, { VFM, "VEL > FM" }, { FMEnv, "ENV > FM" }, { O2Env, "ENV > PITCH 2" } }, 15, 7.9f);
        row (35, 500, 489, { { FMMode, "FM MODE" }, { O2Sync, "OSC 2 SYNC" }, { SubShape, "SUB SHAPE" }, { NoiseCol, "NOISE COLOR" }, { InitPhase, "INIT PHASE" }, { Punch, "PUNCH" } }, 15, 7.9f);
        collect (1, first);
        for (int v = 0; v < 2; ++v)
        {
            lowerBtn[v] = &make<PushButton> (v ? "OSC DETAILS" : "ENV / LFO", [this, v] { proc.uiDetail = v == 1; showLower(); });
            place (*lowerBtn[v], v ? 414.0f : 349.0f, 393, v ? 82.0f : 63.0f, 14.5f);
        }
        showLower();
    }

private:
    void collect (int view, size_t first) { for (; first < owned.size(); ++first) lower[view].push_back (owned[first].get()); }
    void showLower()                                     // the bottom left panel shows the mockup's envelopes or the oscillator details
    {
        for (int v = 0; v < 2; ++v)
        {
            for (auto* c : lower[v]) c->setVisible (proc.uiDetail == (v == 1));
            lowerBtn[v]->setActive (proc.uiDetail == (v == 1));
        }
        panels[2].title = proc.uiDetail ? "OSCILLATOR DETAILS" : "ENVELOPES & LFOs";
        repaint();
    }
    void wave (int id, WaveBox::Kind k, float y, int shape = -1, int pw = -1)
    {
        make<WaveBox> (proc.param (id), "WAVE", k, shape < 0 ? nullptr : &proc.param (shape), pw < 0 ? nullptr : &proc.param (pw))
            .place ({ 100.0f - originX, y - 15.0f - pageTop, 53.5f, 31 }, y + 25.5f - pageTop);
    }
    void showFilter (int v)
    {
        for (int i = 0; i < 3; ++i) fsel[i]->setActive (i == v);
    }

    void paintPage (Graphics& g) override
    {
        for (auto [t, right] : { std::pair { "UNISON", 195.0f }, { "DETUNE", 299.0f }, { "SPREAD", 378.0f }, { "LFO PH.", 458.0f } })
            label (g, t, right, 158.5f, 8.4f, regular, text, J::right);
        label (g, "1", 686, 192, 11, semibold, redText); label (g, "2", 686, 241, 11, semibold, redText);
        vsep (g, 432.5f, 181, 216); vsep (g, 432.5f, 254, 289); vsep (g, 432.5f, 328, 363);
        hsep (g, 39.5f, 494, 235); hsep (g, 39.5f, 494, 308.5f);
        for (int i = 0; i < 3; ++i)                      // written upwards along the left edge of each row
        {
            const float x = 41, y = 203.0f + 73.7f * (float) i;
            const Graphics::ScopedSaveState state (g);
            g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, x, y));
            label (g, "OSC " + juce::String (i + 1), x, y, 10.4f, semibold);
        }

        if (! proc.uiDetail)
        {
            head (g, "FILTER ENV", 39.5f, 423.5f); head (g, "AMP ENV", 203, 423.5f); head (g, "LFO 1", 366.5f, 423.5f); head (g, "LFO 2", 440, 423.5f);
            vsep (g, 193.5f, 419, 511); vsep (g, 357, 419, 511); vsep (g, 430.5f, 419, 511);
        }
        head (g, "DELAY/REVERB", 521, 423.5f); head (g, "DISTORTION", 674, 423.5f); head (g, "CHORUS/PHASER", 823.5f, 423.5f);
        vsep (g, 665, 419, 511); vsep (g, 814.5f, 419, 511);
    }

    Knob* sel[2][3] {}; Knob* cut2 = nullptr; PushButton* fsel[3] {};
    std::vector<juce::Component*> lower[2]; PushButton* lowerBtn[2] {};
    std::unique_ptr<juce::ParameterAttachment> filterSel;
};

class EasyPage : public DetailPage
{
public:
    explicit EasyPage (Processor& pr) : DetailPage (pr)
    {
        panel (31, 148, 504, 382, "QUICK EDIT");
        const auto big = [&] (int id, const char* l, float x) { return &knob (id, l, x, 219, K::accent, 33); };
        big (Cut1, "CUTOFF", 96.9f); big (Res1, "RESONANCE", 210.6f); big (Env1, "ENVELOPE", 324.4f); big (OscVol, "SATURATION", 438.1f);   // above the four fields
        row (40, 495, 296, { { OscBal, "OSC BALANCE", K::centreDot }, { O2Detune, "DETUNE" }, { FxSend, "EFFECT SEND", K::accent }, { ChoMix, "CHORUS", K::accent }, { UniDet, "UNISON DET" }, { Porta, "GLIDE" } });
        row (40, 495, 351, { { UniMode, "UNISON" }, { KeyMode, "KEY MODE" }, { SatCurve, "SATURATION" }, { DlyMode, "DELAY/REVERB" } });

        panel (513, 148, 986, 382, "COMMON");
        row (520, 980, 192, { { PatchVol, "PATCH VOLUME", K::accent }, { ChanVol, "CHANNEL VOL" }, { Pan, "PANORAMA", K::centreDot }, { Transpose, "TRANSPOSE", K::centreDot }, { KeyBase, "KEYTRK BASE" }, { SecBal, "OUT 2 BAL" } });
        row (520, 980, 248, { { UniPan, "UNISON SPREAD" }, { UniLfo, "UNISON PHASE" }, { BendUp, "BEND UP" }, { BendDn, "BEND DOWN" }, { Punch, "PUNCH" }, { InitPhase, "INIT PHASE" } });
        row (520, 980, 300, { { BendScale, "BEND SCALE" }, { Smooth, "SMOOTH" }, { Cat1, "CATEGORY 1" }, { Cat2, "CATEGORY 2" } });
        for (int k = 0; k < 2; ++k)                      // what the two soft knobs of the synth control in this sound
        {
            const float x = k ? 754.0f : 524.0f;
            select (k ? SK2Dest : SK1Dest, k ? "SOFT KNOB 2" : "SOFT KNOB 1", x, 341, 104);
            select (k ? SK2Name : SK1Name, "NAME", x + 108, 341, 62);
            select (k ? SK2Mode : SK1Mode, "MODE", x + 174, 341, 50);
        }

        panel (31, 390, 504, 520, "ENVELOPES");
        const char* n[] { "ATTACK", "DECAY", "SUSTAIN", "S.TIME", "RELEASE" };
        const int fe[] { FA, FD, FS, FST, FR }, ae[] { AA, AD, AS, AST, AR };
        for (int i = 0; i < 5; ++i) { fader (fe[i], n[i], 60.0f + 44 * (float) i, 437); fader (ae[i], n[i], 298.0f + 44 * (float) i, 437); }

        panel (513, 390, 986, 520, "FILTER SETUP");
        row (520, 980, 437, { { FiltBal, "BALANCE", K::centreDot }, { Cut2, "CUTOFF 2" }, { Res2, "RESONANCE 2" }, { Env2, "ENV AMT 2" }, { Key1, "KEY FOLLOW 1" }, { Key2, "KEY FOLLOW 2" } });
        row (520, 980, 487, { { CutLink, "CUTOFF LINK" }, { F1Pol, "ENV 1 POLARITY" }, { F2Pol, "ENV 2 POLARITY" }, { Routing, "ROUTING" } });
    }
    void paintPage (Graphics& g) override
    {
        head (g, "FILTER ENV", 39.5f, 423.5f); head (g, "AMP ENV", 277, 423.5f); vsep (g, 267.5f, 419, 511);
        hsep (g, 521, 978, 335);
    }
};

class LfoPage : public DetailPage
{
public:
    explicit LfoPage (Processor& pr) : DetailPage (pr)
    {
        lfo (31, 344, "LFO 1", L1Shape, { { L1Rate, "RATE", K::accent }, { L1Sym, "SYMMETRY" }, { L1Key, "KEY FLW" }, { L1Trig, "TRIGGER" } },
             { { L1Clk, "CLOCK" }, { L1Mode, "MODE" }, { L1Env, "ENV MODE" } },
             { { L1Osc1, "OSC 1" }, { L1Osc2, "OSC 2" }, { L1PW, "PW" }, { L1Res, "RESO" }, { L1Gain, "GAIN" }, { L1AAmt, "ASSIGN", K::accent } }, L1ADst);
        lfo (352, 665, "LFO 2", L2Shape, { { L2Rate, "RATE", K::accent }, { L2Sym, "SYMMETRY" }, { L2Key, "KEY FLW" }, { L2Trig, "TRIGGER" } },
             { { L2Clk, "CLOCK" }, { L2Mode, "MODE" }, { L2Env, "ENV MODE" } },
             { { L2ShapeAmt, "SHAPE" }, { L2FM, "FM" }, { L2Cut1, "CUT 1" }, { L2Cut2, "CUT 2" }, { L2Pan, "PAN" }, { L2AAmt, "ASSIGN", K::accent } }, L2ADst);
        lfo (673, 986, "LFO 3", L3Shape, { { L3Rate, "RATE", K::accent }, { L3Key, "KEY FLW" }, { L3Fade, "FADE IN" }, { L3Amt, "AMOUNT", K::accent } },
             { { L3Clk, "CLOCK" }, { L3Mode, "MODE" }, { L3Dest, "DESTINATION" } }, {}, -1);

        panel (31, 365, 665, 520, "MOD MATRIX");
        // Slot 1 has one destination, slot 2 two, slot 3 three, slots 4-6 one each
        auto src = [&] (int id, float x, float y) { select (id, "", x, y, 80); };
        auto dst = [&] (int d, int a, float x, float y)
        {
            select (d, "", x, y, 110);
            knob (a, "", x + 132, y + 10, K::accent, 8.5f).labelText = false;
            make<ValueBox> (proc.param (a)).setBounds (juce::roundToInt (x) + 152 - originX, juce::roundToInt (y) - pageTop, 44, 20);
        };
        const float yy[] { 392, 416.5f, 441, 465.5f, 490 };
        src (M1Src, 56, yy[0]); dst (M1Dst, M1Amt, 141, yy[0]);
        src (M2Src, 56, yy[1]); dst (M2Dst1, M2Amt1, 141, yy[1]); dst (M2Dst2, M2Amt2, 141, yy[2]);
        src (M4Src, 56, yy[3]); dst (M4Dst, M4Amt, 141, yy[3]);
        src (M5Src, 56, yy[4]); dst (M5Dst, M5Amt, 141, yy[4]);
        src (M3Src, 376, yy[0]); dst (M3Dst1, M3Amt1, 461, yy[0]); dst (M3Dst2, M3Amt2, 461, yy[1]); dst (M3Dst3, M3Amt3, 461, yy[2]);
        src (M6Src, 376, yy[3]); dst (M6Dst, M6Amt, 461, yy[3]);

        panel (673, 365, 986, 520, "VELOCITY");
        row (678, 981, 415, { { VAmp, "VOLUME", K::accent }, { VPan, "PAN" }, { VEnv1, "FLT ENV 1" }, { VEnv2, "FLT ENV 2" } });
        row (678, 981, 478, { { VRes1, "RESO 1" }, { VRes2, "RESO 2" }, { VPW, "PW" }, { VFM, "FM" } });
    }
    /** One grid for all three panels: three fields side by side, with two knobs centred above each field. */
    void lfo (float x, float r, const char* t, int shape, std::initializer_list<Item> main, std::initializer_list<Item> fields, std::initializer_list<Item> amounts, int assign)
    {
        constexpr float fieldW = 95, pitch = 101;
        const float left = x + 8;
        auto knobs = [&] (std::initializer_list<Item> l, int column, float y)
        {
            for (auto& i : l) { knob (i.id, i.label, left + pitch * (float) (column / 2) + fieldW * (column % 2 ? 0.75f : 0.25f), y, i.style, 16).labelSize = 8.5f; ++column; }
        };
        panel (x, 148, r, 357, t);
        make<WaveBox> (proc.param (shape), "", WaveBox::lfo, shape == L1Shape ? &proc.param (L1Sym) : shape == L2Shape ? &proc.param (L2Sym) : nullptr).place ({ left - originX, 175.0f - pageTop, fieldW, 34 }, 217.5f - pageTop);
        knobs (main, 2, 194);
        float fx = left; for (auto& i : fields) { select (i.id, i.label, fx, 230, fieldW); fx += pitch; }
        knobs (amounts, 0, 288);
        if (assign >= 0) select (assign, "ASSIGN DESTINATION", left, 321, 2 * pitch + fieldW);
    }
    void paintPage (Graphics& g) override
    {
        const float yy[] { 402, 426.5f, 475.5f, 500 }; const char* n[] { "1", "2", "4", "5" };
        for (int i = 0; i < 4; ++i) label (g, n[i], 45, yy[i], 11, semibold, redText);
        label (g, "3", 365, 402, 11, semibold, redText); label (g, "6", 365, 475.5f, 11, semibold, redText);
        vsep (g, 350, 392, 512);
    }
};

class FxPage : public DetailPage
{
public:
    explicit FxPage (Processor& pr) : DetailPage (pr)
    {
        panel (31, 148, 504, 266, "DELAY / REVERB");
        row (36, 500, 197, { { FxSend, "SEND", K::accent }, { DlyTime, "TIME" }, { DlyFb, "FEEDBACK" }, { DlyRate, "RATE" }, { DlyDepth, "DEPTH" }, { DlyCol, "COLOR", K::centreDot } });
        depth = lastKnob (DlyDepth);
        select (DlyMode, "", 42, 238, 120); select (DlyClk, "", 236, 238, 84);
        shape = &select (DlyShape, "", 396, 238, 100);
        damping = &knob (DlyShape, "DAMPING", 446, 240, K::plain, 10); damping->labelGap = 17.5f; damping->labelSize = 8.0f;
        size = &select (DlyDepth, "SIZE", 0, 0, 72); size->setBounds (368 - originX, 190 - pageTop, 72, 33);
        size->toText = [] (int v) { const char* n[] { "Ambience", "Small Rm", "Large Rm", "Hall" }; return juce::String (n[juce::jlimit (0, 3, v)]); };
        shape->toText = [] (int v) { return items (Fmt::delayLfo)[juce::jlimit (0, 5, v)]; };
        modeAtt = std::make_unique<juce::ParameterAttachment> (proc.param (DlyMode), [this] (float v) { showMode ((int) v); });
        showMode (proc.param (DlyMode).get());

        panel (513, 148, 986, 266, "CHORUS");
        row (518, 982, 205, { { ChoMix, "MIX", K::accent }, { ChoRate, "RATE" }, { ChoDepth, "DEPTH" }, { ChoDelay, "DELAY" }, { ChoFb, "FEEDBACK", K::centreDot }, { ChoShape, "LFO SHAPE" } });
        panel (31, 275, 504, 393, "PHASER");
        row (36, 500, 332, { { PhMix, "MIX", K::accent }, { PhRate, "RATE" }, { PhDepth, "DEPTH" }, { PhFreq, "FREQ" }, { PhFb, "FEEDBACK", K::centreDot }, { PhSpread, "SPREAD" }, { PhStages, "STAGES" } });
        panel (513, 275, 742, 393, "DISTORTION");
        row (518, 738, 332, { { DistCurve, "CURVE" }, { DistInt, "INTENSITY", K::accent } });
        panel (751, 275, 986, 393, "ANALOG BOOST");
        row (756, 982, 332, { { BoostInt, "INTENSITY", K::accent }, { BoostTune, "TUNE" } });
        panel (31, 402, 504, 520, "EQUALIZER");
        row (36, 500, 459, { { EqLoG, "LOW GAIN", K::centreDot }, { EqLoF, "LOW FREQ" }, { EqMidG, "MID GAIN", K::centreDot }, { EqMidF, "MID FREQ" }, { EqMidQ, "MID Q" }, { EqHiG, "HIGH GAIN", K::centreDot }, { EqHiF, "HIGH FREQ" } });
        panel (513, 402, 986, 520, "INPUT & VOCODER");
        row (518, 982, 459, { { InMode, "INPUT MODE" }, { InSel, "INPUT" }, { Vocoder, "VOCODER" }, { Follow, "FOLLOWER" }, { RingIn, "RING MOD", K::accent } });
    }
private:
    Knob* lastKnob (int id) { for (auto& c : owned) if (auto* k = dynamic_cast<Knob*> (c.get()); k != nullptr && k->p.def.id == id) return k; return nullptr; }
    void showMode (int m)                                // the same three bytes mean different things for delay and reverb
    {
        const bool rev = m >= 2 && m <= 4;
        depth->setVisible (! rev); size->setVisible (rev); shape->setVisible (! rev); damping->setVisible (rev);
        isReverb = rev; repaint();
    }
    void paintPage (Graphics& g) override
    {
        label (g, isReverb ? "DAMPING" : "LFO", isReverb ? 0 : 384, 248, 8, regular, textDim, J::right);
        label (g, "CLOCK", 230, 248, 8, regular, textDim, J::right);
        if (isReverb) label (g, "(rate = decay)", 330, 248, 8, regular, textFaint, J::left);
    }
    Knob *depth = nullptr, *damping = nullptr; Selector *shape = nullptr, *size = nullptr; bool isReverb = false;
    std::unique_ptr<juce::ParameterAttachment> modeAtt;
};

class ArpPage : public DetailPage
{
public:
    explicit ArpPage (Processor& pr) : DetailPage (pr)
    {
        panel (31, 148, 986, 300, "ARPEGGIATOR");
        auto& modes = items (Fmt::arpMode);
        for (int i = 0; i < modes.size(); ++i) led (ArpMode, modes[i], 48.0f + 78 * (float) i, 188, 70, i);
        row (36, 620, 246, { { ArpPat, "PATTERN" }, { ArpClk, "CLOCK" }, { ArpOct, "OCTAVES" }, { ArpHold, "HOLD" } });
        row (620, 980, 232, { { ArpLen, "NOTE LENGTH", K::centreDot }, { ArpSwing, "SWING", K::accent }, { Tempo, "TEMPO", K::accent } });
        for (auto& c : owned) if (auto* k = dynamic_cast<Knob*> (c.get()); k != nullptr && k->p.def.id == Tempo) tempo = k;
        tempo->toText = [&pr = proc] (int v) { return (pr.followsHost() ? "Preset " : "") + valueText (Fmt::bpm, v); };
        sync = &make<PushButton> ("SYNC TO HOST", [this] { proc.cfg.syncHost = ! proc.cfg.syncHost; refresh(); });
        sync->setTooltip ("The Virus follows the DAW tempo (63 - 190 BPM); the tempo stored in the sound is kept");
        sync->setBounds (872 - originX, 270 - pageTop, 96, 18);
        panel (31, 309, 986, 520, "NOTE MONITOR", "velocity of notes sent and received");
        bars = &make<NoteBars> (proc);
        bars->setBounds (42 - originX, 340 - pageTop, 934, 168);
        refresh();
    }
    void refresh() override { bars->refresh(); sync->setActive (proc.cfg.syncHost); tempo->setAlpha (proc.followsHost() ? 0.5f : 1.0f); }
private:
    static const juce::StringArray& items (Fmt f) { static const auto l = vce::items (f); return l; }
    NoteBars* bars; Knob* tempo = nullptr; PushButton* sync = nullptr;
};

// ------------------------------------------------------------------------------------------------ hardware / config

class ConfigPage : public Page
{
public:
    explicit ConfigPage (Processor& pr) : Page (pr)
    {
        panel (31, 148, 504, 382, "MIDI CONNECTION");
        panel (513, 148, 986, 382, "TRANSFER");
        panel (31, 390, 504, 520, "STATUS");
        panel (513, 390, 986, 520, "MIDI MONITOR");
        auto choice = [&] (float y, std::function<void()> f) { auto& b = make<PushButton> ("", std::move (f)); b.setBounds (160 - originX, juce::roundToInt (y) - pageTop, 330, 22); return &b; };
        in = choice (181, [this] { ports (true); }); out = choice (209, [this] { ports (false); });
        dev = choice (237, [this] { juce::StringArray l; for (int i = 1; i <= 16; ++i) l.add (juce::String (i)); l.add ("Omni"); pick (dev, l, proc.cfg.device, [this] (int v) { proc.cfg.device = v; }); });
        chan = choice (265, [this] { juce::StringArray l; for (int i = 1; i <= 16; ++i) l.add (juce::String (i)); pick (chan, l, proc.cfg.channel, [this] (int v) { proc.cfg.channel = v; }); });
        part = choice (293, [this]
        {
            juce::StringArray l { "Single mode" }; for (int i = 1; i <= 16; ++i) l.add ("Multi part " + juce::String (i));
            pick (part, l, proc.cfg.part == sysex::singlePart ? 0 : proc.cfg.part + 1, [this] (int v) { proc.cfg.part = v == 0 ? sysex::singlePart : v - 1; proc.requestPatch(); });
        });
        fwd = choice (326, [this] { proc.cfg.forwardHost = ! proc.cfg.forwardHost; }); push = choice (352, [this] { proc.cfg.pushOnLoad = ! proc.cfg.pushOnLoad; });

        auto action = [&] (float x, float y, const char* t, const char* tip, std::function<void()> f)
        { auto& b = make<PushButton> (t, std::move (f)); b.setTooltip (tip); b.setBounds (juce::roundToInt (x) - originX, juce::roundToInt (y) - pageTop, 222, 26); };
        action (524, 181, "Get current sound from Virus", "Reads the edit buffer", [this] { proc.requestPatch(); });
        action (753, 181, "Send current sound to Virus", "Writes the edit buffer; stored sounds are untouched", [this] { proc.pushPatch(); proc.setStatus ("Sent the current sound to the edit buffer"); });
        action (524, 215, "Read RAM banks A + B", "About 25 seconds over MIDI", [this] { proc.fetchBanks (0, 1); });
        action (753, 215, "Read all banks A - H", "About two minutes over MIDI. Missing sounds are read automatically after connecting.", [this] { proc.fetchBanks (0, 7); });
        action (524, 249, "Stop reading", "", [this] { proc.cancelFetch(); });
        action (753, 249, "All notes off", "", [this] { proc.sendController (123, 0); proc.sendController (120, 0); for (auto& n : proc.engine.notes) n = 0; });
        { auto& b = make<PushButton> ("Color theme...", [this] { goTo (themeTab); }); b.setTooltip ("Choose, make, import or export a color theme"); b.setBounds (344 - originX, 490 - pageTop, 150, 22); }
        {
            auto& b = make<PushButton> ("Copy MIDI log", [this] { juce::SystemClipboard::copyTextToClipboard (proc.midiReport (portName (true), portName (false))); proc.setStatus ("The MIDI log is on the clipboard: paste it into a message or bug report"); });
            b.setTooltip ("Copies the settings on this page and the last 400 MIDI messages"); b.setBounds (826 - originX, 490 - pageTop, 150, 22);
        }
        refresh();
    }

    void refresh() override
    {
        in->setText (portName (true)); out->setText (portName (false));
        dev->setText (proc.cfg.device == 16 ? "Omni" : juce::String (proc.cfg.device + 1));
        chan->setText (juce::String (proc.cfg.channel + 1));
        part->setText (proc.cfg.part == sysex::singlePart ? "Single mode" : "Multi part " + juce::String (proc.cfg.part + 1));
        fwd->setText (proc.cfg.forwardHost ? "On" : "Off"); fwd->setActive (proc.cfg.forwardHost);
        push->setText (proc.cfg.pushOnLoad ? "Send project sound to Virus" : "Read sound from Virus"); push->setActive (proc.cfg.pushOnLoad);
        const auto s = proc.fetchStatus() + "|" + proc.status + "|" + proc.linkText() + "|" + juce::String (proc.engine.logged) + "|" + juce::String (juce::jmin (1, proc.engine.clocksIn.load()));
        if (s != last) { last = s; repaint(); }
    }

private:
    void pick (PushButton* b, juce::StringArray l, int current, std::function<void (int)> f)
    {
        juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel());
        for (int i = 0; i < l.size(); ++i) m.addItem (i + 1, l[i], true, i == current);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (b), [safe = SafePointer<ConfigPage> (this), f] (int r) { if (r > 0 && safe != nullptr) { f (r - 1); safe->refresh(); } });
    }
    void ports (bool input)
    {
        names.clear(); ids.clear();
        names.add ("None"); ids.add ("");
        names.add (input ? "Host track (plugin MIDI input)" : "Host track (plugin MIDI output)"); ids.add (MidiEngine::hostPort);
        for (auto& d : input ? juce::MidiInput::getAvailableDevices() : juce::MidiOutput::getAvailableDevices()) { names.add (d.name); ids.add (d.identifier); }
        pick (input ? in : out, names, ids.indexOf (input ? proc.engine.inputId() : proc.engine.outputId()),
              [this, input, list = ids] (int v) { proc.choosePort (input, list[v]); });
    }
    juce::String portName (bool input)
    {
        const auto id = input ? proc.engine.inputId() : proc.engine.outputId();
        if (id.isEmpty()) return "None - click to select";
        if (id == MidiEngine::hostPort) return "Host track";
        auto& c = cached[input ? 0 : 1];
        if (c.first != id)
        {
            c = { id, "Missing port" };
            for (auto& d : input ? juce::MidiInput::getAvailableDevices() : juce::MidiOutput::getAvailableDevices()) if (d.identifier == id) c.second = d.name;
        }
        return c.second;
    }
    void paintPage (Graphics& g) override
    {
        const std::pair<const char*, float> l[] { { "MIDI input", 192 }, { "MIDI output", 220 }, { "Device ID", 248 }, { "MIDI channel", 276 }, { "Edit target", 304 }, { "Forward host MIDI", 337 }, { "On project load", 363 } };
        for (auto& [t, y] : l) label (g, t, 42, y, 9.8f, regular, text, J::left);
        const char* help[] { "Connect both MIDI IN and MIDI OUT of the Virus: the editor needs the return cable to read sounds.",
                             "A MIDI port usually belongs to one program at a time: switch it off in the DAW.",
                             "For audio, route the Virus into this plugin's input: OUTPUT and the meters then act on it." };
        float y = 298; for (auto* h : help) { g.setFont (font (9.2f)); g.setColour (textDim); g.drawFittedText (h, Rectangle<float> (526, y - 10, 448, 26).toNearestInt(), J::topLeft, 2, 1.0f); y += 27; }

        const auto k = proc.link();
        theme::led (g, { 46, 428 }, k == Processor::Link::linked, 4.2f);
        auto fitted = [&g] (const juce::String& s, float x, float y, float w, float size, Weight weight, Colour c, int lines = 1)
        { g.setFont (font (size, weight)); g.setColour (c); g.drawFittedText (s, Rectangle<float> (x, y - size * (float) lines * 0.7f, w, size * (float) lines * 1.4f).toNearestInt(), J::centredLeft, lines, 0.75f); };
        fitted (proc.linkText(), 58, 428, 436, 12, medium, text);
        fitted (proc.fetchStatus().isNotEmpty() ? proc.fetchStatus() : proc.status, 42, 452, 452, 10.0f, regular, redText, 2);
        fitted ("Library: " + Processor::defaultCache().getFullPathName(), 42, 478, 452, 8.4f, regular, textFaint);

        // the newest messages at the bottom
        const auto log = proc.engine.recent (6);
        float ly = 484 - 10.5f * (float) log.size() + 1;
        for (auto& e : log)
        {
            label (g, e.out ? "OUT" : "IN", 526, ly, 8.2f, semibold, e.out ? textDim : redText, J::left);
            label (g, proc.describe (e), 552, ly, 8.6f, regular, e.out ? textDim : text, J::left);
            ly += 10.5f;
        }
        if (log.empty()) label (g, "Nothing sent or received yet", 526, 428, 9.4f, regular, textDim, J::left);
        label (g, proc.engine.clocksIn > 0 ? "MIDI clock or active sensing is coming in" : "", 526, 501, 8.4f, regular, textFaint, J::left);
    }
    PushButton *in, *out, *dev, *chan, *part, *fwd, *push;
    juce::StringArray names, ids; juce::String last;
    std::pair<juce::String, juce::String> cached[2];
};

// ------------------------------------------------------------------------------------------------ browser

class BrowserPage : public Page
{
public:
    explicit BrowserPage (Processor& pr) : Page (pr), bank (pr.bank)
    {
        panel (31, 148, 986, 520, "SOUND BROWSER");
        for (int i = 0; i < 8; ++i)
        {
            auto& b = make<PushButton> (juce::String (i < 2 ? "RAM " : "ROM ") + juce::String::charToString ((juce::juce_wchar) ('A' + i)), [this, i] { bank = i; refresh(); repaint(); });
            b.setBounds (40 - originX + i * 58, 174 - pageTop, 54, 20); tabs[i] = &b;
        }
        search.setFont (font (10.5f)); search.setTextToShowWhenEmpty ("Search all banks", redDim); search.setBounds (510 - originX, 174 - pageTop, 150, 20);
        search.onTextChange = [this] { repaint(); };
        addAndMakeVisible (search);
        category = &make<PushButton> ("All categories", [this]
        {
            juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel());
            const auto l = items (Fmt::category);
            for (int i = 0; i < l.size(); ++i) m.addItem (i + 1, i == 0 ? "All categories" : l[i], true, i == cat);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (category), [safe = SafePointer<BrowserPage> (this)] (int r)
            { if (r > 0 && safe != nullptr) { safe->cat = r - 1; safe->category->setText (r == 1 ? "All categories" : items (Fmt::category)[r - 1]); safe->repaint(); } });
        });
        category->setBounds (666 - originX, 174 - pageTop, 100, 20);
        read = &make<PushButton> ("", [this] { if (proc.fetching()) proc.cancelFetch(); else proc.fetchBanks (0, PatchLibrary::banks - 1); });
        read->setTooltip ("Reads all sounds of the synth again, about two minutes. Sounds that are missing here are read automatically.");
        read->setBounds (862 - originX, 174 - pageTop, 116, 20);
        auto action = [&] (float x, float w, const char* t, const char* tip, std::function<void()> f)
        { auto& b = make<PushButton> (t, std::move (f)); b.setTooltip (tip); b.setBounds (juce::roundToInt (x) - originX, 492 - pageTop, juce::roundToInt (w), 20); return &b; };
        action (40, 90, "Import file...", "Load a .syx or .mid into the visible bank", [this] { import(); });
        action (134, 90, "Export bank...", "Save the visible bank as .syx", [this] { exportBank(); });
        action (228, 90, "Init sound", "Start from a basic sound", [this] { proc.initPatch(); });
        action (322, 90, "Rename...", "Rename the current sound", [this] { rename(); });
        store = action (416, 150, "", "Click a slot first; stores in the library on this computer", [this] { confirmStore (false); });
        storeHw = action (570, 170, "", "Overwrites this slot in the memory of the synth. Memory Protect must be off.", [this] { confirmStore (true); });
        refresh();
    }

    void refresh() override
    {
        for (int i = 0; i < 8; ++i) tabs[i]->setActive (i == bank);
        const auto slot = juce::String::charToString ((juce::juce_wchar) ('A' + proc.bank)) + juce::String (proc.program);
        store->setText ("Store in library " + slot);
        read->setText (proc.fetching() ? "Stop reading" : "Read from Virus"); read->setActive (proc.fetching());
        storeHw->setText (proc.bank < 2 ? "Write to Virus RAM " + slot : "Write to Virus: pick RAM A/B");
        const int r = proc.library.revision * 4096 + proc.bank * 128 + proc.program;
        if (r != rev || st != proc.statusRevision) { rev = r; st = proc.statusRevision; repaint(); }
    }

    static constexpr int cols = 8, rows = 16;
    static constexpr float gx = 40, gy = 200, cw = 117.2f, ch = 17.9f;

    std::vector<std::pair<int, int>> visibleSlots() const
    {
        std::vector<std::pair<int, int>> v;
        const auto q = search.getText().trim();
        const bool all = q.isNotEmpty();
        for (int b = all ? 0 : bank; b < (all ? 8 : bank + 1); ++b)
            for (int p = 0; p < 128; ++p)
            {
                auto& s = proc.library.get (b, p);
                if (cat > 0 && ! (s.used && (s.patch[Cat1] == cat || s.patch[Cat2] == cat))) continue;
                if (all && ! (s.used && sysex::name (s.patch).containsIgnoreCase (q))) continue;
                v.push_back ({ b, p });
                if ((int) v.size() == cols * rows) return v;
            }
        return v;
    }

    void paintPage (Graphics& g) override
    {
        const auto list = visibleSlots();
        theme::lcd (g, { gx - 2, gy - 2, cw * cols + 4, ch * rows + 4 }, 3);
        for (size_t i = 0; i < list.size(); ++i)
        {
            const auto [b, p] = list[i];
            const Rectangle<float> r (gx + (float) (i / rows) * cw, gy + (float) (i % rows) * ch, cw, ch);
            const bool cur = b == proc.bank && p == proc.program;
            if (cur) { g.setColour (red.withAlpha (0.35f)); g.fillRoundedRectangle (r.reduced (1), 2); }
            else if ((int) i == over) { g.setColour (red.withAlpha (0.14f)); g.fillRoundedRectangle (r.reduced (1), 2); }
            auto& s = proc.library.get (b, p);
            label (g, juce::String::charToString ((juce::juce_wchar) ('A' + b)) + juce::String (p), r.getX() + 6, r.getCentreY(), 8.4f, regular, redDim.brighter (0.25f), J::left);
            label (g, s.used ? sysex::name (s.patch) : juce::String ("- empty -"), r.getX() + 34, r.getCentreY(), 9.4f, cur ? semibold : regular, s.used ? (cur ? juce::Colours::white : redText) : redDim.withAlpha (0.6f), J::left);
        }
        if (list.empty()) label (g, "No matching sounds", gx + cw * 4, gy + 120, 12, regular, redDim);
        label (g, proc.fetchStatus().isNotEmpty() ? proc.fetchStatus() : proc.status, 978, 502, 8.6f, regular, textDim, J::right);
    }

    int slotAt (juce::Point<float> p) const
    {
        const float x = p.x + originX - gx, y = p.y + pageTop - gy;
        if (x < 0 || y < 0 || x >= cw * cols || y >= ch * rows) return -1;
        return (int) (x / cw) * rows + (int) (y / ch);
    }
    void mouseMove (const juce::MouseEvent& e) override { const int s = slotAt (e.position); if (s != over) { over = s; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto l = visibleSlots(); const int i = slotAt (e.position);
        if (juce::isPositiveAndBelow (i, (int) l.size())) { proc.selectProgram (l[(size_t) i].first, l[(size_t) i].second); refresh(); }
    }

private:
    void import()
    {
        chooser = std::make_unique<juce::FileChooser> ("Import Virus sounds", juce::File(), "*.syx;*.mid;*.midi");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe = SafePointer<BrowserPage> (this)] (const juce::FileChooser& c)
        {
            if (safe == nullptr || c.getResult() == juce::File()) return;
            const auto r = safe->proc.library.importFile (c.getResult(), safe->bank, 0);
            safe->proc.setStatus (r.imported == 0 && r.bad == 0 ? juce::String ("No Virus sounds found in that file")
                                                         : juce::String (r.imported) + " sounds imported" + (r.bad > 0 ? ", " + juce::String (r.bad) + " skipped (bad checksum)" : juce::String()));
            safe->repaint();
        });
    }
    void exportBank()
    {
        chooser = std::make_unique<juce::FileChooser> ("Export bank", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Virus bank " + juce::String::charToString ((juce::juce_wchar) ('A' + bank)) + ".syx"), "*.syx");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [safe = SafePointer<BrowserPage> (this)] (const juce::FileChooser& c)
        { if (safe != nullptr && c.getResult() != juce::File()) safe->proc.setStatus (safe->proc.library.exportBank (c.getResult(), safe->bank) ? "Bank exported" : "Nothing exported: bank is empty or file not writable"); });
    }
    void rename()
    {
        dialog = std::make_unique<juce::AlertWindow> ("Rename sound", "Up to 10 characters", juce::MessageBoxIconType::NoIcon, getTopLevelComponent());
        dialog->setLookAndFeel (&getLookAndFeel());
        dialog->addTextEditor ("n", proc.patchName()); dialog->getTextEditor ("n")->setInputRestrictions (10);
        dialog->addButton ("Rename", 1, juce::KeyPress (juce::KeyPress::returnKey)); dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        dialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe = SafePointer<BrowserPage> (this)] (int r)
        { if (safe != nullptr) { if (r == 1) safe->proc.renamePatch (safe->dialog->getTextEditorContents ("n")); safe->dialog->setVisible (false); } }));
    }
    void confirmStore (bool hw)
    {
        if (hw && (proc.bank > 1 || ! proc.engine.outputActive())) { proc.setStatus (proc.bank > 1 ? "Only RAM banks A and B can be written" : "Select a MIDI output first"); return; }
        const auto slot = juce::String::charToString ((juce::juce_wchar) ('A' + proc.bank)) + juce::String (proc.program);
        if (! hw && ! proc.library.get (proc.bank, proc.program).used) { proc.storeToLibrary (proc.bank, proc.program); return; }
        dialog = std::make_unique<juce::AlertWindow> (hw ? "Write to Virus" : "Store in library", "Overwrite slot " + slot + (hw ? " in the memory of the synth?" : " in the library?"), juce::MessageBoxIconType::NoIcon, getTopLevelComponent());
        dialog->setLookAndFeel (&getLookAndFeel());
        dialog->addButton ("Overwrite", 1); dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        dialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe = SafePointer<BrowserPage> (this), hw, b = proc.bank, p = proc.program] (int r)
        {
            if (safe == nullptr) return;
            if (r == 1) { if (hw) safe->proc.storeToHardware (b, p); else safe->proc.storeToLibrary (b, p); }
            safe->dialog->setVisible (false);
        }));
    }

    int bank, cat = 0, over = -1, rev = -1, st = -1;
    PushButton* tabs[8] {}; PushButton *category = nullptr, *store = nullptr, *storeHw = nullptr, *read = nullptr;
    juce::TextEditor search;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<juce::AlertWindow> dialog;
};

std::unique_ptr<Page> makePage (int tab, Processor& p)
{
    switch (tab)
    {
        case easyTab: return std::make_unique<EasyPage> (p);
        case lfoTab: return std::make_unique<LfoPage> (p);
        case fxTab: return std::make_unique<FxPage> (p);
        case arpTab: return std::make_unique<ArpPage> (p);
        case configTab: return std::make_unique<ConfigPage> (p);
        case themeTab: return makeThemePage (p);
        case browserTab: return std::make_unique<BrowserPage> (p);
        default: return std::make_unique<MainPage> (p);
    }
}
}
