#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <optional>

namespace vce::theme
{
using juce::Colour; using juce::Graphics; using juce::Rectangle; using juce::Point; using juce::Path;

/** The colours a theme consists of; everything on screen is derived from them. */
enum class Role { accent, background, panel, controls, display, text, modulation, marker };
constexpr size_t numRoles = 8;
struct Palette
{
    juce::String name; std::array<Colour, numRoles> colours;
    Colour operator[] (Role r) const { return colours[(size_t) r]; }
    bool operator== (const Palette& o) const { return name == o.name && colours == o.colours; }
};

const std::vector<Palette>& builtIn();                                   // the first is the default
const Palette& palette();                                                // current theme, shared by all open editors
void use (const Palette&);
inline int revision = 0;                                                 // changes with every use()
const char* roleName (int);

juce::String toJson (const Palette&);
std::optional<Palette> fromJson (const juce::String&);                   // empty when it is not a valid theme
std::optional<Palette> load (const juce::File&);
bool save (const juce::File&, const Palette&);
constexpr const char* extension = ".VCtheme";
void open (const juce::File& dataFolder);                                // loads the theme that was last in use
void remember();                                                         // makes the current theme the one to start with
juce::File folder();                                                     // the user's own themes
juce::File fileFor (const juce::String& name);

Colour tone (Role, juce::uint32 mockupColour);                           // the same shade within the current theme
Colour dark (float brightness);                                          // darkened accent

// Set by use(). "red" is the accent colour, whatever the theme makes of it.
inline Colour red, redHot, redText, redDim, text, textDim, textFaint, modColour, markColour;

enum Weight { regular, medium, semibold, bold };

/** Fonts and pre-rendered images. Held by every open editor through a SharedResourcePointer: these own
    graphics-system resources and must be gone before the DLL unloads, so they can't be plain statics. */
struct Assets
{
    Assets();
    juce::Typeface::Ptr faces[4];
    std::map<int, juce::Image> caps;
    std::vector<juce::Image> emblem;                     // Access logo (trademark of Access Music), each half the size of the previous
};

juce::Font font (float emSize, Weight = regular, float widthScale = 1.0f);

/** Text around a point; y is the vertical centre. */
void label (Graphics&, const juce::String&, float x, float y, float size, Weight = regular, Colour = text,
            juce::Justification = juce::Justification::centred, float widthScale = 1.0f);

void panel (Graphics&, Rectangle<float>, float headerHeight);            // bevelled section with lighter header strip
void lcd (Graphics&, Rectangle<float>, float corner = 2.5f, bool hot = false);
void led (Graphics&, Point<float>, bool on, float radius = 3.6f);
void glow (Graphics&, const Path&, float thickness, float strength = 1.0f, Colour = red);
void separator (Graphics&, float x1, float y1, float x2, float y2);
void button (Graphics&, Rectangle<float>, bool over, bool down, bool active);

Path wavePath (Rectangle<float>, const std::function<float (float)>& f, int points = 96);   // f: 0..1 -> -1..1
float oscWave (int wave, float phase);                                   // Sine, Triangle, and an impression of the spectral waves
float lfoWave (int shape, float phase, float contour = 0);     // contour -1..1: the symmetry setting, which bends every shape in its own way

struct Look : juce::LookAndFeel_V4
{
    Look() { apply(); }
    void apply();                                        // after a change of theme
    juce::Font getPopupMenuFont() override { return font (13.0f); }
    void drawPopupMenuBackground (Graphics&, int, int) override;
    void drawTooltip (Graphics&, const juce::String&, int, int) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    void drawCornerResizer (Graphics&, int, int, bool, bool) override;
};
}
