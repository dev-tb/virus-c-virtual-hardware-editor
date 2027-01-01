#include "ModDrag.h"

namespace vce
{
using namespace theme;
using J = juce::Justification;

static void sourceMenu (juce::Component& c, int current, std::function<void (int)> f)
{
    juce::PopupMenu m; m.setLookAndFeel (&c.getLookAndFeel());
    const int order[] { Motion::lfo1, Motion::lfo2, Motion::lfo3, Motion::filterEnv, Motion::ampEnv, Motion::velocity, Motion::releaseVelocity, Motion::keyFollow, Motion::random, Motion::bend, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18 };
    for (int s : order) { if (s == Motion::bend) m.addColumnBreak(); m.addItem (s, sourceLabel (s), true, s == current); }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&c), [f] (int r) { if (r > 0) f (r); });
}

// ------------------------------------------------------------------------------------------------ source

SourceChip::SourceChip (Processor& p, int s, juce::String t) : proc (p), fixed (s), text (std::move (t))
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTooltip (s != 0 ? "Drag onto a knob to modulate it" : "Drag onto a knob to modulate it.  Click to choose another source");
}

void SourceChip::refresh()
{
    const float v = std::round (proc.motion.value (source()) * 64) / 64;
    if (! juce::exactlyEqual (v, level) || shown != source()) { level = v; shown = source(); repaint(); }
}

void SourceChip::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool over = isMouseOverOrDragging();
    g.setColour (theme::tone (Role::controls, over ? 0xff4a5054 : 0xff33383b)); g.fillRoundedRectangle (r, 3);
    g.setColour (modColour.withAlpha (over ? 1.0f : 0.55f)); g.drawRoundedRectangle (r.reduced (0.4f), 3, 0.8f);
    const auto name = fixed != 0 ? text : sourceLabel (source()).toUpperCase();
    g.setFont (font (7.6f, medium)); g.setColour (over ? juce::Colours::white : theme::text);
    g.drawFittedText (name, getLocalBounds().reduced (4, 0).withTrimmedRight (fixed != 0 ? 0 : 6), J::centred, 1, 0.75f);
    if (fixed == 0) { Path a; const float x = r.getRight() - 6.5f, y = r.getCentreY(); a.startNewSubPath (x - 2, y - 1); a.lineTo (x, y + 1.2f); a.lineTo (x + 2, y - 1); g.strokePath (a, juce::PathStrokeType (0.9f)); }
    const float w = (r.getWidth() - 8) / 2, x = r.getCentreX();      // from the middle: negative to the left
    if (! juce::exactlyEqual (level, 0.0f)) { g.setColour (markColour); g.fillRect (level > 0 ? x : x + w * level, r.getBottom() - 2.4f, w * std::abs (level), 1.3f); }
}

void SourceChip::mouseDrag (const juce::MouseEvent& e)
{
    if (! e.mods.isLeftButtonDown()) return;
    if (! moving && e.getDistanceFromDragStart() < 4) return;
    moving = true; onDrag (e.position);
}

void SourceChip::mouseUp (const juce::MouseEvent&)
{
    if (moving) { moving = false; onDrop(); repaint(); }
    else if (fixed == 0) sourceMenu (*this, source(), [safe = SafePointer<SourceChip> (this)] (int s) { if (safe != nullptr) { safe->proc.uiSource = s; safe->repaint(); } });
}

// ------------------------------------------------------------------------------------------------ layer

void ModLayer::collect()
{
    targets.clear();
    std::function<void (juce::Component&)> visit = [&] (juce::Component& c)
    {
        for (auto* k : c.getChildren())
        {
            if (! k->isVisible()) continue;
            if (auto* b = dynamic_cast<Bound*> (k); b != nullptr && dynamic_cast<LedButton*> (k) == nullptr && page->canModulate (b->p.def.id)) targets.push_back (b);
            visit (*k);
        }
    };
    if (page != nullptr) visit (*page);
}

void ModLayer::drag (int s, Point<float> p)
{
    const bool fresh = src == 0;
    src = s; pos = p; message.clear(); ticks = 0;
    if (fresh) { setBounds (getParentComponent()->getLocalBounds()); collect(); setVisible (true); toFront (false); }
    hot = nullptr;
    for (auto& t : targets) if (t != nullptr && getLocalArea (t.getComponent(), t->dropArea()).contains (pos)) hot = t;
    repaint();
}

Bound* ModLayer::drop()
{
    auto* b = hot.getComponent();
    src = 0; hot = nullptr; targets.clear(); setVisible (false);
    return b;
}

void ModLayer::say (const juce::String& s) { message = s; ticks = 75; setVisible (true); toFront (false); repaint(); }

void ModLayer::paint (Graphics& g)
{
    for (auto& t : targets)
    {
        if (t == nullptr) continue;
        const bool on = t == hot;
        const auto r = getLocalArea (t.getComponent(), t->dropArea());
        g.setColour (modColour.withAlpha (on ? 0.30f : 0.07f)); t->isRound() ? g.fillEllipse (r) : g.fillRoundedRectangle (r, 3);
        g.setColour (modColour.withAlpha (on ? 1.0f : 0.45f));  t->isRound() ? g.drawEllipse (r, on ? 1.8f : 0.9f) : g.drawRoundedRectangle (r, 3, on ? 1.8f : 0.9f);
    }
    const auto s = src == 0 ? message : hot != nullptr ? sourceLabel (src) + "  >  " + hot->p.def.name : sourceLabel (src);
    if (s.isEmpty()) return;
    const float w = juce::GlyphArrangement::getStringWidth (font (9.6f, medium), s) + 16;
    const Rectangle<float> r (juce::jlimit (2.0f, (float) getWidth() - w - 2, pos.x - w / 2), juce::jmax (2.0f, pos.y - 27), w, 17);
    g.setColour (Colour (0xf0101214)); g.fillRoundedRectangle (r, 4); g.setColour (modColour); g.drawRoundedRectangle (r, 4, 1);
    label (g, s, r.getCentreX(), r.getCentreY(), 9.6f, medium, juce::Colours::white);
    if (src != 0) { g.setColour (markColour); g.fillEllipse (Rectangle<float> (6, 6).withCentre (pos)); }
}

// ------------------------------------------------------------------------------------------------ popup

ModPopup::ModPopup (Processor& p) : proc (p) { setTooltip ("Drag an amount up or down, Shift for small steps"); }

void ModPopup::load (int highlight)
{
    routes = routesTo (proc, target->def.id); values.clear();
    for (auto& r : routes) values.push_back (r.value (proc));
    lit = over = active = -1; note.clear();
    for (size_t i = 0; i < routes.size(); ++i) if (routes[i].src == highlight) lit = (int) i;
    const int w = 190, h = 20 + 21 * (int) routes.size() + 21;
    const auto area = getParentComponent()->getLocalBounds().reduced (4);
    const int y = anchor.getBottom() + 3 + h <= area.getBottom() ? anchor.getBottom() + 3 : anchor.getY() - 3 - h;
    setBounds (Rectangle<int> (anchor.getCentreX() - w / 2, y, w, h).constrainedWithin (area));
    repaint();
}

void ModPopup::open (Param& p, Rectangle<float> besides, int highlight) { target = &p; anchor = besides.toNearestInt(); load (highlight); setVisible (true); toFront (false); }

void ModPopup::refresh()
{
    if (! isVisible()) return;
    for (size_t i = 0; i < routes.size(); ++i)
    {
        if (! routes[i].valid (proc)) { close(); return; }          // another sound was loaded, or the matrix was changed
        if (const int v = routes[i].value (proc); v != values[i]) { values[i] = v; repaint(); }
    }
}

int ModPopup::rowAt (Point<float> p) const
{
    for (int i = 0; i <= (int) routes.size(); ++i) if (rowArea (i).contains (p)) return i;
    return -1;
}

void ModPopup::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (theme::tone (Role::panel, 0xff24282b)); g.fillRoundedRectangle (r, 5);
    g.setColour (modColour.withAlpha (0.8f)); g.drawRoundedRectangle (r, 5, 1);
    label (g, juce::String (target->def.name).toUpperCase(), 9, 11, 8.8f, semibold, text, J::left);

    for (int i = 0; i < (int) routes.size(); ++i)
    {
        const auto& t = routes[(size_t) i]; const auto row = rowArea (i), a = amountArea (i), x = removeArea (i);
        const int v = t.value (proc); const bool hotRow = i == active || i == lit || i == over;
        label (g, sourceLabel (t.src), row.getX() + 4, row.getCentreY() - (t.second != 0 ? 3.0f : 0.0f), 9.2f, medium, hotRow ? juce::Colours::white : text, J::left);
        if (t.second != 0) label (g, "moves both", row.getX() + 4, row.getCentreY() + 5.5f, 6.4f, regular, textDim, J::left);
        theme::lcd (g, a, 2.5f, hotRow);
        const auto in = a.reduced (3, 4); const float zero = t.lowest() < 0 ? in.getCentreX() : in.getX(), size = (t.lowest() < 0 ? in.getWidth() / 2 : in.getWidth()) * (float) v / (float) t.highest();
        g.setColour (modColour.withAlpha (hotRow ? 0.75f : 0.5f)); g.fillRect (Rectangle<float>::leftTopRightBottom (juce::jmax (in.getX(), juce::jmin (zero, zero + size)), in.getY(), juce::jmin (in.getRight(), juce::jmax (zero, zero + size)), in.getBottom()));
        label (g, (v > 0 ? "+" : "") + juce::String (v), a.getCentreX(), a.getCentreY(), 9.4f, semibold, juce::Colours::white);
        g.setColour (textDim); const auto c = x.getCentre();
        g.drawLine (c.x - 3, c.y - 3, c.x + 3, c.y + 3, 1.2f); g.drawLine (c.x - 3, c.y + 3, c.x + 3, c.y - 3, 1.2f);
    }
    const auto last = rowArea ((int) routes.size());
    label (g, note.isNotEmpty() ? note : juce::String ("+ Add source"), last.getX() + 4, last.getCentreY(), 9.0f, medium, over == (int) routes.size() ? juce::Colours::white : textDim, J::left);
}

void ModPopup::mouseMove (const juce::MouseEvent& e)
{
    const int r = rowAt (e.position);
    setMouseCursor (r >= 0 && r < (int) routes.size() && amountArea (r).contains (e.position) ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
    if (r != over) { over = r; repaint(); }
}

void ModPopup::mouseDown (const juce::MouseEvent& e)
{
    const int r = rowAt (e.position);
    if (r < 0 || ! e.mods.isLeftButtonDown()) return;
    if (r == (int) routes.size()) { addMenu(); return; }
    if (removeArea (r).contains (e.position))
    {
        routes[(size_t) r].remove (proc); load (0);
        if (routes.empty()) close();
        return;
    }
    active = r; start = (float) routes[(size_t) r].value (proc);
    proc.param (routes[(size_t) r].amountId).beginChangeGesture();
}

void ModPopup::mouseDrag (const juce::MouseEvent& e)
{
    if (active < 0) return;
    const auto& r = routes[(size_t) active];
    const float d = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) * (e.mods.isShiftDown() ? 0.15f : 0.7f);       // up or to the right is more
    r.move (proc, juce::roundToInt (start + d));
    repaint();
}

void ModPopup::endDrag() { if (active >= 0) { proc.param (routes[(size_t) active].amountId).endChangeGesture(); active = -1; repaint(); } }

void ModPopup::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (const int r = rowAt (e.position); r >= 0 && r < (int) routes.size()) { auto& t = routes[(size_t) r]; t.set (proc, t.value (proc) + (w.deltaY > 0 ? 1 : -1)); repaint(); }
}

void ModPopup::addMenu()
{
    sourceMenu (*this, 0, [safe = SafePointer<ModPopup> (this)] (int s)
    {
        if (safe == nullptr || ! safe->isVisible()) return;
        if (assign (safe->proc, s, safe->target->def.id)) safe->load (s);
        else { safe->note = "All six matrix slots are in use"; safe->repaint(); }
    });
}
}
