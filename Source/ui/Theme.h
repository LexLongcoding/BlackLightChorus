#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Colours, fonts and the "UV-reactive paint" helpers.
// Everything printed on the panel is fluorescent paint: in the dark it is a dull grey,
// and the brighter the black light (uv 0..1), the more it glows.
namespace theme
{
using juce::Colour;

inline const Colour wall      { 0xff07040c };
inline const Colour panel     { 0xff0c0a12 };
inline const Colour panelEdge { 0xff1b1726 };
inline const Colour uvViolet  { 0xff8f3dff };
inline const Colour uvDeep    { 0xff4a12b8 };
inline const Colour tubeCore  { 0xfff1e0ff };

// fluorescent paints (lit) and how they look with no UV (unlit)
inline const Colour glowGreen   { 0xff4dff74 };   // glow-in-the-dark knob caps
inline const Colour glowGreenHi { 0xffc4ffcf };
inline const Colour knobUnlit   { 0xff3f4a41 };
inline const Colour paintWhite  { 0xffe9ffe9 };
inline const Colour paintPink   { 0xffff3fc8 };
inline const Colour paintOrange { 0xffff8a1e };
inline const Colour paintYellow { 0xffecff3a };
inline const Colour paintCyan   { 0xff3ff5ff };
inline const Colour unlitText   { 0xff47434f };

// the room is never pitch black: a little ambient light keeps the panel readable at MIX 0
inline float ambient (float uv) { return 0.2f + 0.8f * juce::jlimit (0.0f, 1.0f, uv); }

// a fluorescent paint as seen under the current UV level
inline Colour fluoro (Colour lit, float uv, Colour unlit = unlitText)
{
    return unlit.interpolatedWith (lit, ambient (uv));
}

// Fonts and shared images live here, NOT in static variables: a static font or image is only released when the
// host unloads the plugin's DLL, after the host has shut down its graphics system, which can hang the host on exit
// (seen in Cubase). Every editor holds an Assets::Holder; the assets are freed when the last editor closes.
struct Assets
{
    Assets();
    ~Assets();
    juce::Typeface::Ptr display, mono;
    juce::Image halo;                     // soft green glow drawn behind the knobs
    using Holder = juce::SharedResourcePointer<Assets>;
};
const Assets* assets();                  // nullptr when no editor is open

juce::Font displayFont (float height);   // Archivo Black
juce::Font monoFont (float height);      // Share Tech Mono

// Text in UV paint: a soft halo (stronger with more UV), then the letters.
void fluoroText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Justification,
                 const juce::Font&, Colour lit, float uv, float haloScale = 1.0f);

// A painted section frame with its name on a strip of fluorescent tape.
void sectionFrame (juce::Graphics&, juce::Rectangle<float>, const juce::String& name, Colour accent, float uv);

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    float uv = 0.5f;

    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return monoFont (15.0f); }
    juce::Font getPopupMenuFont() override { return monoFont (15.0f); }
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
};
} // namespace theme
