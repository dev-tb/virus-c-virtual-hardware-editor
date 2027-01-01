#include "Theme.h"
#include "BinaryData.h"
#include <juce_gui_extra/juce_gui_extra.h>

namespace vce::theme
{
// ------------------------------------------------------------------------------------------------ palette

static constexpr size_t index (Role r) { return (size_t) r; }
static const char* const keys[numRoles] { "accent", "background", "panel", "controls", "display", "text", "modulation", "marker" };

const std::vector<Palette>& builtIn()
{
    auto make = [] (const char* n, std::array<juce::uint32, numRoles> c) { Palette p; p.name = n; for (size_t i = 0; i < numRoles; ++i) p.colours[i] = Colour (c[i]); return p; };
    static const std::vector<Palette> list {
        //                 accent      background  panel       controls    display     text        modulation  marker
        make ("Virus C", { 0xffee3a42, 0xff1c1f22, 0xff25292c, 0xff2c3033, 0xff210d0f, 0xffe0e3e5, 0xffffb454, 0xfffff1dc }),
        make ("Mockup",  { 0xfff4484f, 0xff2a2e32, 0xff33383c, 0xff3b4044, 0xff2a1315, 0xffe4e7e9, 0xffffb454, 0xfffff1dc }),
        make ("Indigo",  { 0xff4b9dff, 0xff1b1e26, 0xff242934, 0xff2d323c, 0xff0b1526, 0xffe0e5ec, 0xffffb454, 0xfffff1dc }),
        make ("Amber",   { 0xffff9a2e, 0xff1f1c19, 0xff2a2622, 0xff322e2a, 0xff231405, 0xffebe5dc, 0xff62cfff, 0xfffff1dc }),
        make ("Acid Phosphor",     { 0xff39ff88, 0xff0a0c0e, 0xff13181d, 0xff232b33, 0xff060908, 0xffdce6e2, 0xffd946ef, 0xfff0abfc }),
        make ("Brass",             { 0xffe05a47, 0xff1a1512, 0xff29211c, 0xffd8cfc2, 0xff14110f, 0xfff3ece1, 0xff4ea8de, 0xff72efdd }),
        make ("Darkstar",          { 0xffff000b, 0xff171819, 0xff1f2224, 0xff1d1e20, 0xff29191a, 0xffe0e3e5, 0xffaa0c0c, 0xfffff1dc }),
        make ("Dont use at night", { 0xff2563eb, 0xffe5e8ec, 0xfff4f6f8, 0xffcfd6df, 0xff181c22, 0xff1a1f26, 0xffea580c, 0xffff7a1a }),
        make ("Millenium Falcon",  { 0xff5ce1e6, 0xff1c1f22, 0xff2b3036, 0xffc8c4b8, 0xff0e1113, 0xffebe8df, 0xffd95338, 0xfff59e0b }),
        make ("Neon Magenta",      { 0xffff2a85, 0xff120c12, 0xff1e1520, 0xff332536, 0xff09060a, 0xfffce7f3, 0xff00f0ff, 0xff7df9ff }),
        make ("Nocturne Violet",   { 0xffa855f7, 0xff110e1a, 0xff1b1629, 0xff2f2746, 0xff0c0914, 0xffede9fe, 0xff14b8a6, 0xff2dd4bf }),
        make ("Studio Slate",      { 0xff38bdf8, 0xff121417, 0xff1c2026, 0xff2e3540, 0xff0b0d10, 0xffe6e9ef, 0xfff59e0b, 0xfffbbf24 }),
        make ("Toxic Waste",       { 0xff00ff0c, 0xff0e0e0e, 0xff111112, 0xff171717, 0xff041700, 0xff525252, 0xff00ff1a, 0xff5dff65 }),
    };
    return list;
}

static Palette live;
static juce::File dataFolder;

const Palette& palette() { return live; }
const char* roleName (int r) { static const char* const n[] { "Accent", "Background", "Panels", "Knobs / buttons", "Displays", "Text", "Modulation", "Modulation dot" }; return n[r]; }

Colour tone (Role r, juce::uint32 original)
{
    // The drawing code is written in the colours of the "Mockup" theme; other themes keep the same proportions
    const Colour o (original), ref = builtIn()[1][r], now = live[r];
    auto ch = [] (int v, int from, int to) { return (juce::uint8) juce::jlimit (0, 255, juce::roundToInt ((float) v * (float) to / (float) juce::jmax (1, from))); };
    return { ch (o.getRed(), ref.getRed(), now.getRed()), ch (o.getGreen(), ref.getGreen(), now.getGreen()), ch (o.getBlue(), ref.getBlue(), now.getBlue()) };
}
Colour dark (float brightness) { return red.withMultipliedBrightness (brightness); }

void use (const Palette& p)
{
    live = p;
    red = p[Role::accent];
    redHot = red.interpolatedWith (juce::Colours::white, 0.30f); redText = red.interpolatedWith (juce::Colours::white, 0.10f); redDim = red.withMultipliedBrightness (0.57f);
    text = p[Role::text]; textDim = tone (Role::text, 0xffa3a9ad); textFaint = tone (Role::text, 0xff757c81);
    modColour = p[Role::modulation]; markColour = p[Role::marker];
    juce::SharedResourcePointer<Assets> assets; assets->caps.clear();
    ++revision;
}

juce::String toJson (const Palette& p)
{
    auto* c = new juce::DynamicObject(); auto* o = new juce::DynamicObject();
    for (size_t i = 0; i < numRoles; ++i) c->setProperty (keys[i], "#" + p.colours[i].toDisplayString (false));
    o->setProperty ("format", "VCtheme"); o->setProperty ("name", p.name); o->setProperty ("colours", juce::var (c));
    return juce::JSON::toString (juce::var (o));
}

std::optional<Palette> fromJson (const juce::String& s)
{
    const auto v = juce::JSON::parse (s);
    if (! v["colours"].isObject()) return {};
    Palette p = builtIn()[0];                            // colours that are missing keep the default
    p.name = v["name"].toString().trim().substring (0, 40);
    if (p.name.isEmpty()) p.name = "Untitled";
    for (size_t i = 0; i < numRoles; ++i)
    {
        const auto c = v["colours"][keys[i]].toString();
        if (c.isEmpty()) continue;
        if (c.length() != 7 || c[0] != '#' || ! c.substring (1).containsOnly ("0123456789abcdefABCDEF")) return {};
        p.colours[i] = Colour ((juce::uint32) c.substring (1).getHexValue32() | 0xff000000);
    }
    return p;
}

std::optional<Palette> load (const juce::File& f) { return f.existsAsFile() && f.getSize() < 65536 ? fromJson (f.loadFileAsString()) : std::nullopt; }
bool save (const juce::File& f, const Palette& p) { return f.getParentDirectory().createDirectory().wasOk() && f.replaceWithText (toJson (p)); }

juce::File folder() { return dataFolder.getChildFile ("themes"); }
juce::File fileFor (const juce::String& name) { return folder().getChildFile (juce::File::createLegalFileName (name) + extension); }

void open (const juce::File& f)
{
    if (f == dataFolder) return;
    dataFolder = f;
    use (load (f.getChildFile ("theme.json")).value_or (builtIn()[0]));
}
void remember() { save (dataFolder.getChildFile ("theme.json"), live); }

// ------------------------------------------------------------------------------------------------ drawing

Assets::Assets()
    : faces { juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_ttf, BinaryData::InterRegular_ttfSize),
              juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_ttf, BinaryData::InterMedium_ttfSize),
              juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_ttf, BinaryData::InterSemiBold_ttfSize),
              juce::Typeface::createSystemTypefaceFor (BinaryData::InterBold_ttf, BinaryData::InterBold_ttfSize) }
{
    emblem.push_back (juce::ImageFileFormat::loadFrom (BinaryData::accessemblem_png, BinaryData::accessemblem_pngSize));
    while (emblem.size() < 4) { const auto i = emblem.back(); emblem.push_back (i.rescaled (i.getWidth() / 2, i.getHeight() / 2, Graphics::highResamplingQuality)); }
}

juce::Font font (float em, Weight w, float widthScale)
{
    juce::SharedResourcePointer<Assets> assets;
    return juce::Font (juce::FontOptions (assets->faces[w]).withPointHeight (em).withHorizontalScale (widthScale));
}

void label (Graphics& g, const juce::String& s, float x, float y, float size, Weight w, Colour c, juce::Justification j, float ws)
{
    g.setFont (font (size, w, ws));
    g.setColour (c);
    constexpr float W = 600;
    const float left = j.testFlags (juce::Justification::left) ? x : j.testFlags (juce::Justification::right) ? x - W : x - W / 2;
    g.drawText (s, Rectangle<float> (left, y - size, W, size * 2), j.getOnlyHorizontalFlags() | juce::Justification::verticallyCentred, false);
}

void panel (Graphics& g, Rectangle<float> r, float hh)
{
    for (int i = 4; i > 0; --i) { g.setColour (Colour (0xff000000).withAlpha (0.07f)); g.fillRoundedRectangle (r.expanded ((float) i * 0.7f).translated (0, 1.2f), 4.0f + (float) i); }

    Path p; p.addRoundedRectangle (r, 4.0f);
    g.setGradientFill ({ tone (Role::panel, 0xff373b40), 0, r.getY() + hh, tone (Role::panel, 0xff292d30), 0, r.getBottom(), false });
    g.fillPath (p);

    if (hh > 0)
    {
        Path h; h.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), hh, 4, 4, true, true, false, false);
        g.setGradientFill ({ tone (Role::panel, 0xff4a5053), 0, r.getY(), tone (Role::panel, 0xff474c50), 0, r.getY() + hh, false });
        g.fillPath (h);
        g.setColour (Colour (0x30000000)); g.fillRect (r.getX(), r.getY() + hh, r.getWidth(), 0.7f);
    }
    g.setColour (Colour (0x24ffffff)); g.drawLine (r.getX() + 4, r.getY() + 0.4f, r.getRight() - 4, r.getY() + 0.4f, 0.7f);
    g.setColour (Colour (0x60101214)); g.drawRoundedRectangle (r, 4.0f, 0.6f);
}

void lcd (Graphics& g, Rectangle<float> r, float c, bool hot)
{
    g.setColour (Colour (0x28ffffff)); g.drawRoundedRectangle (r.translated (0, 0.8f), c, 0.8f);
    g.setGradientFill ({ tone (Role::display, hot ? 0xff4a1a1c : 0xff2e1719), 0, r.getY(), tone (Role::display, 0xff1c0c0e), 0, r.getBottom(), false });
    g.fillRoundedRectangle (r, c);
    juce::ColourGradient halo (red.withAlpha (hot ? 0.22f : 0.12f), r.getCentre(), red.withAlpha (0.0f), r.getCentre().translated (r.getWidth() * 0.6f, 0), true);
    g.setGradientFill (halo); g.fillRoundedRectangle (r, c);
    g.setColour (Colour (0xc0080506)); g.drawRoundedRectangle (r.reduced (0.4f), c, 1.1f);
}

void led (Graphics& g, Point<float> p, bool on, float r)
{
    auto dot = [&] (float rad, Colour c) { g.setColour (c); g.fillEllipse (Rectangle<float> (rad * 2, rad * 2).withCentre (p)); };
    if (on)
    {
        g.setGradientFill ({ red.withAlpha (0.55f), p, red.withAlpha (0.0f), p.translated (r * 2.4f, 0), true });
        g.fillEllipse (Rectangle<float> (r * 4.8f, r * 4.8f).withCentre (p));
        dot (r + 0.9f, dark (0.3f)); dot (r, red);
        g.setGradientFill ({ red.interpolatedWith (juce::Colours::white, 0.5f), p.translated (-r * 0.25f, -r * 0.3f), redHot.withAlpha (0.0f), p.translated (r, r), true });
        g.fillEllipse (Rectangle<float> (r * 2, r * 2).withCentre (p));
    }
    else
    {
        dot (r + 0.9f, tone (Role::background, 0xff15181a)); dot (r, tone (Role::background, 0xff2a2e32).interpolatedWith (red, 0.12f));
        g.setColour (Colour (0x18ffffff)); g.drawEllipse (Rectangle<float> (r * 2, r * 2).withCentre (p).reduced (0.6f), 0.6f);
    }
}

void glow (Graphics& g, const Path& p, float t, float strength, Colour c)
{
    using S = juce::PathStrokeType;
    for (auto [w, a] : { std::pair { 7.0f, 0.05f }, { 4.4f, 0.09f }, { 2.6f, 0.17f } })
    { g.setColour (c.withAlpha (a * strength)); g.strokePath (p, S (t + w * juce::jmax (0.7f, t * 0.5f), S::curved, S::rounded)); }
    g.setColour (c.interpolatedWith (redHot, 0.45f).withMultipliedAlpha (juce::jmin (1.0f, 0.35f + strength * 0.65f)));
    g.strokePath (p, S (t, S::curved, S::rounded));
}

void separator (Graphics& g, float x1, float y1, float x2, float y2)
{
    const bool v = juce::approximatelyEqual (x1, x2);
    g.setColour (Colour (0x70101315)); g.drawLine (x1 - (v ? 0.6f : 0), y1 - (v ? 0 : 0.6f), x2 - (v ? 0.6f : 0), y2 - (v ? 0 : 0.6f), 0.7f);
    g.setColour (tone (Role::panel, 0xff4b5056)); g.drawLine (x1, y1, x2, y2, 0.8f);
}

void button (Graphics& g, Rectangle<float> r, bool over, bool down, bool active)
{
    g.setColour (tone (Role::background, 0xff14171a)); g.fillRoundedRectangle (r, 3.0f);
    auto in = r.reduced (0.8f);
    const auto lift = over ? 0.08f : 0.0f;
    g.setGradientFill (active ? juce::ColourGradient { dark (0.36f).brighter (lift), 0, in.getY(), dark (0.21f), 0, in.getBottom(), false }
                              : juce::ColourGradient { tone (Role::controls, down ? 0xff26292c : 0xff3b4044).brighter (lift), 0, in.getY(), tone (Role::controls, 0xff2b2f32).brighter (lift), 0, in.getBottom(), false });
    g.fillRoundedRectangle (in, 2.5f);
    g.setColour (active ? red.withAlpha (0.6f) : Colour (0x1cffffff)); g.drawRoundedRectangle (in.reduced (0.3f), 2.5f, 0.6f);
}

Path wavePath (Rectangle<float> r, const std::function<float (float)>& f, int n)
{
    Path p;
    for (int i = 0; i <= n; ++i)
    {
        const float x = (float) i / (float) n, y = juce::jlimit (-1.0f, 1.0f, f (x));
        const Point<float> pt (r.getX() + x * r.getWidth(), r.getCentreY() - y * r.getHeight() * 0.5f);
        i == 0 ? p.startNewSubPath (pt) : p.lineTo (pt);
    }
    return p;
}

static float frac (float x) { return x - std::floor (x); }
static float tri (float p) { p = frac (p + 0.25f); return p < 0.5f ? 4 * p - 1 : 3 - 4 * p; }

float oscWave (int w, float p)
{
    if (w <= 0) return std::sin (p * juce::MathConstants<float>::twoPi);
    if (w == 1) return tri (p);
    // The ROM waves are not published; draw a distinct, stable harmonic shape per number.
    juce::Random rnd (w * 7919);
    float s = 0, norm = 0;
    for (int h = 1; h <= 7; ++h)
    {
        const float a = (h == 1 ? 1.0f : rnd.nextFloat()) / std::sqrt ((float) h);
        s += a * std::sin (juce::MathConstants<float>::twoPi * ((float) h * p + (h == 1 ? 0.0f : rnd.nextFloat())));
        norm += a;
    }
    return s / norm * 1.7f;
}

float lfoWave (int s, float p, float c)
{
    static const float steps[] { 0.3f, -0.7f, 0.9f, -0.2f, 0.5f, -0.9f, 0.1f, 0.7f };
    const float q = frac (p), square = q < 0.5f ? 1.0f : -1.0f;
    // What the contour does to each shape follows the Virus C manual; how strongly along the way is an estimate
    switch (s)
    {
        case 0:                                          // to a triangle or a square
        {
            const float sine = std::sin (q * juce::MathConstants<float>::twoPi);
            return juce::jmap (std::abs (c), sine, c < 0 ? tri (q) : square);
        }
        case 1:                                          // to a falling or a rising sawtooth
        {
            const float rise = juce::jlimit (0.001f, 0.999f, 0.5f + 0.5f * c), x = frac (q + rise / 2);
            return x < rise ? 2 * x / rise - 1 : 1 - 2 * (x - rise) / (1 - rise);
        }
        case 2:                                          // to an exponential decay or a square
        {
            if (c >= 0) return juce::jmap (c, 1 - 2 * q, square);
            const float k = juce::jmax (0.01f, -6 * c), end = std::exp (-k);
            return 2 * (std::exp (-k * q) - end) / (1 - end) - 1;
        }
        case 3: return q < 0.5f + 0.48f * c ? 1.0f : -1.0f;      // pulse width
        case 4: return steps[(int) (p * 4) & 7];
        case 5: { const int i = (int) (p * 4); const float t = p * 4 - (float) i; return juce::jmap (t * t * (3 - 2 * t), steps[i & 7], steps[(i + 1) & 7]); }
        default: return oscWave (s - 4, q * (1 - 0.9f * juce::jmax (0.0f, c)));       // a shorter loop
    }
}

void Look::apply()
{
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::headerTextColourId, redText);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, dark (0.5f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TextEditor::backgroundColourId, tone (Role::display, 0xff24100f));
    setColour (juce::TextEditor::textColourId, redText);
    setColour (juce::TextEditor::outlineColourId, Colour (0xff101010));
    setColour (juce::TextEditor::focusedOutlineColourId, red.withAlpha (0.6f));
    setColour (juce::TextEditor::highlightColourId, red.withAlpha (0.35f));
    setColour (juce::TextEditor::highlightedTextColourId, juce::Colours::white);
    setColour (juce::CaretComponent::caretColourId, red);
    setColour (juce::AlertWindow::backgroundColourId, tone (Role::background, 0xff2b2f33));
    setColour (juce::AlertWindow::textColourId, text);
    setColour (juce::AlertWindow::outlineColourId, tone (Role::background, 0xff15181a));
    setColour (juce::TextButton::buttonColourId, tone (Role::controls, 0xff3b4044));
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::ColourSelector::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ColourSelector::labelTextColourId, text);
    setColour (juce::Label::textColourId, text);
}

void Look::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    g.fillAll (tone (Role::panel, 0xff25292c));
    g.setColour (tone (Role::panel, 0xff4a5055)); g.drawRect (0, 0, w, h);
}

juce::Rectangle<int> Look::getTooltipBounds (const juce::String& s, Point<int> pos, Rectangle<int> area)
{
    const int w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (font (12.5f), s)) + 18;
    return Rectangle<int> (pos.x + 12, pos.y + 18, w, 24).constrainedWithin (area);
}

void Look::drawTooltip (Graphics& g, const juce::String& s, int w, int h)
{
    g.fillAll (tone (Role::display, 0xff24100f)); g.setColour (redDim); g.drawRect (0, 0, w, h);
    g.setFont (font (12.5f)); g.setColour (redText); g.drawText (s, 0, 0, w, h, juce::Justification::centred);
}

void Look::drawCornerResizer (Graphics& g, int w, int h, bool over, bool)
{
    g.setColour (over ? red : textFaint);
    for (float i : { 0.4f, 0.65f }) g.drawLine ((float) w * i, (float) h * 0.9f, (float) w * 0.9f, (float) h * i, 1.2f);
}
}
