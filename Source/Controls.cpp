#include "Controls.h"

namespace vce
{
using namespace theme;

Bound::Bound (Param& param) : p (param), att (param, [this] (float) { repaint(); if (onValue) onValue(); }) {}

void Bound::showMenu (juce::Component* target)
{
    const auto list = menuItems();
    const int selected = juce::jmin (value(), list.size() - 1);
    juce::PopupMenu m;
    m.addSectionHeader (p.def.name);
    int shown = 0;
    for (int i = p.def.min; i <= juce::jmin (p.def.max, list.size() - 1); ++i)
    {
        if (shown > 0 && shown % 24 == 0) m.addColumnBreak();
        ++shown;
        m.addItem (i + 1, list[i], true, i == selected);
    }
    m.setLookAndFeel (&getLookAndFeel());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target != nullptr ? target : this),
                     [safe = SafePointer<Bound> (this)] (int r) { if (r > 0 && safe != nullptr) safe->set (r - 1); });
}

// ------------------------------------------------------------------------------------------------ Knob

static constexpr float sweep = 2.36f;                    // +-135 degrees

// The turned-metal cap is rendered once per size and reused
static juce::Image capImage (float r)
{
    juce::SharedResourcePointer<Assets> assets;
    const auto now = theme::palette()[Role::controls], ref = theme::builtIn()[1][Role::controls];
    const float tr = now.getFloatRed() / ref.getFloatRed(), tg = now.getFloatGreen() / ref.getFloatGreen(), tb = now.getFloatBlue() / ref.getFloatBlue();
    auto& img = assets->caps[juce::roundToInt (r * 10)];
    if (img.isNull())
    {
        const int n = juce::roundToInt (r * 2 * 5);
        img = juce::Image (juce::Image::ARGB, n, n, true);
        juce::Image::BitmapData px (img, juce::Image::BitmapData::writeOnly);
        const float c = (float) (n - 1) / 2;
        juce::Random rnd (3);
        std::vector<float> grain ((size_t) n);
        for (auto& v : grain) v = (rnd.nextFloat() - 0.5f) * 0.035f;
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x)
            {
                const float dx = (float) x - c, dy = (float) y - c, d = std::sqrt (dx * dx + dy * dy);
                const float edge = juce::jlimit (0.0f, 1.0f, c - d);
                if (edge <= 0) continue;
                const float a = std::atan2 (dy, dx), rel = d / c;
                float l = 0.27f + 0.13f * std::pow (std::abs (std::cos (a - 0.75f)), 3.0f) + 0.06f * std::pow (std::abs (std::cos (a + 0.75f)), 6.0f)
                          - 0.05f * dy / c + grain[(size_t) juce::jlimit (0, n - 1, (int) d)];
                if (rel > 0.93f) l += 0.13f * (dy < 0 ? 1.0f : 0.25f);
                px.setPixelColour (x, y, Colour::fromFloatRGBA (juce::jmin (1.0f, l * 0.97f * tr), juce::jmin (1.0f, l * tg), juce::jmin (1.0f, l * 1.01f * tb), edge));
            }
    }
    return img;
}

void Knob::draw (Graphics& g, Point<float> c, float r, float norm, Style style, bool bipolar, bool hot)
{
    const float big = r > 24 ? 1.0f : 0.0f, ang = (norm * 2 - 1) * sweep;
    auto circle = [&] (float rad) { return Rectangle<float> (rad * 2, rad * 2).withCentre (c); };

    // scale
    for (int i = 0; i <= 10; ++i)
    {
        const float a = juce::jmap ((float) i / 10.0f, -sweep, sweep);
        g.setColour (i == 5 && style == centreDot ? red : theme::tone (Role::text, 0xff7b8287));
        g.drawLine ({ c.getPointOnCircumference (r * 1.15f, a), c.getPointOnCircumference (r * (i == 5 ? 1.33f : 1.26f), a) }, i == 5 ? 1.1f : 0.75f);
    }
    if (style == centreDot) theme::led (g, c.getPointOnCircumference (r * 1.33f, 0.0f), true, 0.9f);

    // shadow, ring groove and value arc
    g.setGradientFill ({ Colour (0x90000000), c.translated (0, r * 0.18f), Colour (0x00000000), c.translated (0, r * 1.25f), true });
    g.fillEllipse (circle (r * 1.12f).translated (0, r * 0.14f));
    g.setColour (theme::tone (Role::controls, 0xff191c1e)); g.fillEllipse (circle (r * 1.02f));
    g.setColour (theme::tone (Role::controls, 0xff565c60)); g.drawEllipse (circle (r * 0.985f), 0.9f);

    const float from = bipolar ? 0.0f : -sweep;          // bipolar: the arc grows from the centre
    if (std::abs (ang - from) > 0.02f)
    {
        Path arc; arc.addCentredArc (c.x, c.y, r * 0.985f, r * 0.985f, 0, juce::jmin (from, ang), juce::jmax (from, ang), true);
        theme::glow (g, arc, 1.7f + big * 1.1f, style == accent || hot ? 1.0f : 0.55f);
    }

    // body and cap
    const float body = r * 0.87f, cap = r * 0.69f;
    g.setGradientFill ({ theme::tone (Role::controls, 0xff34383a), c.x, c.y - body, theme::tone (Role::controls, 0xff0c0e0f), c.x, c.y + body, false }); g.fillEllipse (circle (body));
    g.setColour (theme::tone (Role::controls, 0xff16191a)); g.fillEllipse (circle (body - 1.0f));
    if (big > 0)
        for (int i = 0; i < 72; ++i)
        {
            const float a = (float) i * juce::MathConstants<float>::twoPi / 72;
            g.setColour (Colour (0x30ffffff)); g.drawLine ({ c.getPointOnCircumference (body - 1.2f, a), c.getPointOnCircumference (cap + 1.0f, a) }, 0.45f);
        }
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.setOpacity (1.0f);
    g.drawImage (capImage (cap), circle (cap));

    // pointer
    const juce::Line<float> ptr (c.getPointOnCircumference (cap * 0.36f, ang), c.getPointOnCircumference (cap * 0.94f, ang));
    Path pp; pp.startNewSubPath (ptr.getStart()); pp.lineTo (ptr.getEnd());
    using S = juce::PathStrokeType;
    g.setColour (Colour (0x80000000)); g.strokePath (pp, S (2.6f + big, S::curved, S::rounded));
    g.setColour (theme::tone (Role::text, 0xfff2f4f5)); g.strokePath (pp, S (1.4f + big * 0.6f, S::curved, S::rounded));
}

/** Marks where the modulation is right now; the knob itself keeps showing the setting. */
static void dot (Graphics& g, Point<float> p, float r)
{
    auto disc = [&] (float rad, Colour c) { g.setColour (c); g.fillEllipse (Rectangle<float> (rad * 2, rad * 2).withCentre (p)); };
    disc (r * 1.9f, markColour.withAlpha (0.25f)); disc (r + 0.7f, Colour (0xff101214)); disc (r, markColour);
}

Knob::Knob (Param& pr, juce::String l, float r, Style s, bool inv)
    : Bound (pr), text (std::move (l)), radius (r), style (s), inverted (inv)
{
    labelGap = r > 24 ? r + 9.5f : r + 7.5f;
}

void Knob::place (float cx, float cy)
{
    const float w = juce::jmax (radius * 3.0f, 104.0f), up = radius * 1.5f;
    setBounds (juce::roundToInt (cx - w / 2), juce::roundToInt (cy - up), juce::roundToInt (w), juce::roundToInt (up + labelGap + 8));
}

bool Knob::hitTest (int x, int y)
{
    return Point<float> ((float) x, (float) y).getDistanceFrom ({ (float) getWidth() / 2, radius * 1.5f }) < radius * 1.25f;
}

void Knob::paint (Graphics& g)
{
    const Point<float> c ((float) getWidth() / 2, radius * 1.5f);
    float n = p.convertTo0to1 ((float) value());
    if (inverted) n = 1 - n;
    draw (g, c, radius, n, style, isBipolar (p.def.fmt) && p.def.id != OscVol && ! toText, hover || dragging);
    if (mod.active())                                    // outer ring: how far the modulation reaches
    {
        float a = juce::jlimit (0.0f, 1.0f, n + (inverted ? -mod.hi : mod.lo)), b = juce::jlimit (0.0f, 1.0f, n + (inverted ? -mod.lo : mod.hi));
        if (b - a < 0.02f) (a > 0.5f ? a : b) += a > 0.5f ? -0.02f : 0.02f;
        Path arc; arc.addCentredArc (c.x, c.y, radius * 1.13f, radius * 1.13f, 0, (a * 2 - 1) * sweep, (b * 2 - 1) * sweep, true);
        g.setColour (modColour.withAlpha (0.25f)); g.strokePath (arc, juce::PathStrokeType (3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (modColour);                   g.strokePath (arc, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    if (mod.live)                                        // where the modulation is right now
    {
        const float a = (juce::jlimit (0.0f, 1.0f, n + (inverted ? -mod.now : mod.now)) * 2 - 1) * sweep;
        dot (g, c.getPointOnCircumference (radius * 1.13f, a), radius > 20 ? 2.9f : radius < 12 ? 1.9f : 2.4f);
    }
    const bool live = hover || dragging;
    if (labelText && (text.isNotEmpty() || live))
        theme::label (g, live ? valueString() : text, c.x, c.y + labelGap, labelSize, live ? medium : regular, live ? redText : theme::text);
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() && ! items (p.def.fmt).isEmpty()) { showMenu(); return; }
    if (! e.mods.isLeftButtonDown()) return;
    dragging = true; dragValue = (float) value(); lastY = e.getScreenY();
    att.beginGesture();
}

void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float range = (float) (p.def.max - p.def.min);
    const float d = (float) (lastY - e.getScreenY()) * range / (e.mods.isShiftDown() ? 1200.0f : 200.0f) * (inverted ? -1.0f : 1.0f);
    lastY = e.getScreenY();
    dragValue = juce::jlimit ((float) p.def.min, (float) p.def.max, dragValue + d);
    att.setValueAsPartOfGesture (std::round (dragValue));
    if (onEdit) onEdit();
}

void Knob::mouseUp (const juce::MouseEvent&) { if (dragging) { dragging = false; att.endGesture(); repaint(); } }

void Knob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    wheel += w.deltaY * (inverted ? -1.0f : 1.0f) * (e.mods.isShiftDown() || p.def.max - p.def.min < 32 ? 4.0f : 12.0f);
    if (const int s = (int) wheel; s != 0) { wheel -= (float) s; set (value() + s); }
}

// ------------------------------------------------------------------------------------------------ Fader

Fader::Fader (Param& pr, juce::String l, float h) : Bound (pr), text (std::move (l)), track (h) {}
void Fader::place (float cx, float top) { setBounds (juce::roundToInt (cx - 21), juce::roundToInt (top - 8), 42, juce::roundToInt (track + 28)); }

static constexpr float thumbH = 11.5f, trackTop = 8.0f;

void Fader::paint (Graphics& g)
{
    const float x = (float) getWidth() / 2;
    for (int i = 0; i <= 8; ++i)
    {
        const float y = trackTop + 5 + (track - 10) * (float) i / 8, len = i % 4 == 0 ? 8.5f : 6.0f;
        g.setColour (theme::tone (Role::text, i % 4 == 0 ? 0xff767d82 : 0xff585e63));
        g.fillRect (x - 5.5f - len, y, len, 0.7f); g.fillRect (x + 5.5f, y, len, 0.7f);
    }
    g.setColour (theme::tone (Role::controls, 0xff0f1112)); g.fillRoundedRectangle (x - 2, trackTop, 4, track, 1.5f);
    g.setColour (Colour (0x26ffffff)); g.fillRect (x + 2, trackTop + 1, 0.6f, track - 2);

    const float n = p.convertTo0to1 ((float) value());
    const float ty = trackTop + thumbH / 2 + (1 - n) * (track - thumbH);
    const bool live = hover || dragging;
    if (value() > p.def.min)
    {
        Path f; f.startNewSubPath (x, trackTop + track - 1); f.lineTo (x, ty);
        theme::glow (g, f, 1.4f, live ? 1.0f : 0.55f);
    }
    if (mod.active())
    {
        const float a = juce::jlimit (0.0f, 1.0f, n + mod.lo), b = juce::jlimit (0.0f, 1.0f, n + mod.hi), len = track - thumbH;
        g.setColour (modColour); g.fillRoundedRectangle (x + 15.5f, trackTop + thumbH / 2 + (1 - b) * len, 1.6f, juce::jmax (2.0f, (b - a) * len), 0.8f);
    }
    if (mod.live)
    {
        const float y = trackTop + thumbH / 2 + (1 - juce::jlimit (0.0f, 1.0f, n + mod.now)) * (track - thumbH);
        dot (g, { x + 16.3f, y }, 1.9f);
    }
    auto t = Rectangle<float> (24, thumbH).withCentre ({ x, ty });
    g.setColour (Colour (0x60000000)); g.fillRoundedRectangle (t.expanded (1).translated (0, 1.8f), 2.5f);
    juce::ColourGradient cg (theme::tone (Role::controls, 0xff6d7376), 0, t.getY(), theme::tone (Role::controls, 0xff1d2022), 0, t.getBottom(), false);
    cg.addColour (0.30, theme::tone (Role::controls, 0xff43484b)); cg.addColour (0.48, theme::tone (Role::controls, 0xff2c3032));
    g.setGradientFill (cg); g.fillRoundedRectangle (t, 1.6f);
    g.setColour (live ? redHot : theme::tone (Role::text, 0xffd5d9db)); g.fillRect (t.getX() + 1, ty - 0.6f, t.getWidth() - 2, 1.2f);
    g.setColour (theme::tone (Role::controls, 0xff0d0f10)); g.drawRoundedRectangle (t, 1.6f, 0.6f);
    theme::label (g, live ? valueString() : text, x, trackTop + track + 12, 7.9f, live ? medium : regular, live ? redText : theme::text);
}

void Fader::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isLeftButtonDown()) return;
    dragging = true;
    const float ty = trackTop + thumbH / 2 + (1 - p.convertTo0to1 ((float) value())) * (track - thumbH);
    grab = std::abs (e.position.y - ty) < thumbH ? e.position.y - ty : 0.0f;
    att.beginGesture();
    mouseDrag (e);
}

void Fader::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float n = 1 - (e.position.y - grab - trackTop - thumbH / 2) / (track - thumbH);
    att.setValueAsPartOfGesture (std::round (p.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, n))));
}

// ------------------------------------------------------------------------------------------------ LED button

LedButton::LedButton (Param& pr, juce::String c, int onV, int offV) : Bound (pr), text (std::move (c)), on (onV), off (offV) {}
void LedButton::place (float x, float cy, float w) { setBounds (juce::roundToInt (x - 9), juce::roundToInt (cy - 8), juce::roundToInt (w + 9), 16); }

void LedButton::paint (Graphics& g)
{
    const bool lit = isLit ? isLit (value()) : value() == on;
    theme::led (g, { 9, 8 }, lit);
    theme::label (g, caption ? caption() : text, 19, 8, 8.8f, regular, hover ? redText : lit ? theme::text : theme::tone (Role::text, 0xffc3c8cb), juce::Justification::left);
}

void LedButton::mouseDown (const juce::MouseEvent&)
{
    if (menuOnClick) { showMenu(); return; }
    const bool lit = isLit ? isLit (value()) : value() == on;
    if (off >= 0 && lit) set (off); else set (on);
}

// ------------------------------------------------------------------------------------------------ Selector

Selector::Selector (Param& pr, juce::String l) : Bound (pr), text (std::move (l)) {}

// Some parameters are continuous in one effect mode and discrete in another.
void Selector::setChoices (juce::StringArray list)
{
    choices = std::move (list);
    toText = [this] (int v) { return choices.isEmpty() ? p.text() : choices[juce::jlimit (0, choices.size() - 1, v)]; };
    repaint();
}

void Selector::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (w.deltaY == 0.0f) return;
    const int last = choices.isEmpty() ? p.def.max : choices.size() - 1;
    const int current = juce::jmin (value(), last);
    const int next = juce::jlimit (p.def.min, last, current + (w.deltaY > 0 ? -1 : 1));
    if (next != current) set (next);
}

void Selector::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1);
    if (text.isNotEmpty()) theme::label (g, text, r.getCentreX(), r.getBottom() - 5, 8.4f);
    auto b = text.isNotEmpty() ? r.withTrimmedBottom (13) : r;
    theme::lcd (g, b, 2.5f, hover);
    g.setFont (font (9.4f, medium)); g.setColour (hover ? redHot : redText);
    g.drawFittedText (valueString(), b.reduced (6, 0).withTrimmedRight (8).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
    Path a; const float x = b.getRight() - 8, y = b.getCentreY();
    a.startNewSubPath (x - 2.6f, y - 1.4f); a.lineTo (x, y + 1.4f); a.lineTo (x + 2.6f, y - 1.4f);
    g.strokePath (a, juce::PathStrokeType (1.1f));
    if (mod.active()) { g.setColour (modColour); g.fillEllipse (b.getRight() - 6, b.getY() + 2.5f, 3, 3); }
}

// ------------------------------------------------------------------------------------------------ ValueBox

void ValueBox::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1);
    const bool live = hover || dragging;
    theme::lcd (g, r, 2.5f, live);
    g.setFont (font (9.4f, medium)); g.setColour (live ? redHot : value() == p.def.def ? redDim : redText);   // dim while it does nothing
    g.drawText (valueString(), r, juce::Justification::centred, false);
}

void ValueBox::mouseDrag (const juce::MouseEvent& e)
{
    att.setValueAsPartOfGesture ((float) juce::jlimit (p.def.min, p.def.max, start - juce::roundToInt ((float) e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.15f : 0.6f))));
}

// ------------------------------------------------------------------------------------------------ WaveBox

WaveBox::WaveBox (Param& pr, juce::String l, Kind k, Param* s, Param* w)
    : Bound (pr), text (std::move (l)), kind (k), shape (s), pw (w)
{
    for (auto* e : { s, w }) if (e != nullptr) extra.push_back (std::make_unique<juce::ParameterAttachment> (*e, [this] (float) { repaint(); }));
}

void WaveBox::place (Rectangle<float> b, float ly)
{
    const float w = juce::jmax (b.getWidth(), 58.0f);
    const auto r = Rectangle<float> (b.getCentreX() - w / 2, b.getY() - 2, w, ly - b.getY() + 10).toNearestInt();
    setBounds (r);
    box = b.translated ((float) -r.getX(), (float) -r.getY()); labelY = ly - (float) r.getY();
}

void WaveBox::paint (Graphics& g)
{
    if (kind != line) theme::lcd (g, box, 2.5f, hover);
    const auto in = box.reduced (kind == line ? 0.0f : box.getWidth() * 0.11f, kind == line ? 0.0f : box.getHeight() * 0.25f);
    const int v = value();

    auto oscShape = [&] (float x)
    {
        const float ph = x * 2 - std::floor (x * 2), saw = 2 * ph - 1;
        const float width = pw != nullptr ? 0.5f - 0.45f * juce::jlimit (0.0f, 1.0f, (float) pw->get() / 127.0f + shift[1]) : 0.5f;
        const float pulse = ph < width ? 1.0f : -1.0f, s = shape != nullptr ? juce::jlimit (0.0f, 127.0f, (float) shape->get() + 127.0f * shift[0]) : 0.0f;
        return s <= 64 ? juce::jmap (s / 64.0f, theme::oscWave (v, ph), saw) : juce::jmap ((s - 64.0f) / 63.0f, saw, pulse);
    };
    auto osc3Shape = [&] (float x)
    {
        const float ph = x * 2 - std::floor (x * 2);
        return v == 0 ? 0.0f : v <= 2 ? 2 * ph - 1 : v == 3 ? (ph < 0.5f ? 1.0f : -1.0f) : theme::oscWave (v - 4, ph);
    };
    const float contour = kind == lfo && shape != nullptr ? juce::jlimit (-1.0f, 1.0f, ((float) shape->get() + 127.0f * shift[0] - 64.0f) / 63.0f) : 0.0f;
    Path w = theme::wavePath (in, kind == osc  ? std::function<float (float)> (oscShape)
                                : kind == osc3 ? std::function<float (float)> (osc3Shape)
                                               : std::function<float (float)> ([v, k = kind, contour] (float x) { return theme::lfoWave (v, x * (k == line ? 1.0f : 2.0f), contour); }), 180);
    if (kind == line) { g.setColour (hover ? redText : theme::tone (Role::text, 0xffa9afb3)); g.strokePath (w, juce::PathStrokeType (1.3f)); }
    else theme::glow (g, w, 1.25f, kind == osc3 && v == 0 ? 0.35f : 0.9f);

    if (mod.active()) { g.setColour (modColour); g.fillEllipse (box.getRight() - 6, box.getY() + 2.5f, 3, 3); }
    const bool names = hover || text.isEmpty();
    theme::label (g, names ? p.text() : text, box.getCentreX(), labelY, kind == lfo || kind == line ? 8.2f : 9.0f, regular, hover ? redText : theme::text);
}

// ------------------------------------------------------------------------------------------------ button

void PushButton::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    theme::button (g, r, isMouseOver(), isMouseButtonDown(), active);
    g.setFont (font (juce::jmin (9.4f, r.getHeight() * 0.52f), medium)); g.setColour (active ? juce::Colours::white : theme::text);
    g.drawFittedText (text, getLocalBounds().reduced (4, 0), juce::Justification::centred, 1, 0.8f);
}
}
