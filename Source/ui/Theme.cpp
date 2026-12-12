#include "Theme.h"
#include "BinaryData.h"

namespace theme
{
using namespace juce;

static Assets* liveAssets = nullptr;   // message thread only

Assets::Assets()
{
    display = Typeface::createSystemTypefaceFor (BinaryData::ArchivoBlackRegular_ttf, BinaryData::ArchivoBlackRegular_ttfSize);
    mono    = Typeface::createSystemTypefaceFor (BinaryData::ShareTechMonoRegular_ttf, BinaryData::ShareTechMonoRegular_ttfSize);

    halo = Image (Image::ARGB, 160, 160, true);
    Graphics g (halo);
    ColourGradient grad (glowGreen.withAlpha (0.55f), 80, 80, glowGreen.withAlpha (0.0f), 80, 0, true);
    grad.addColour (0.45, glowGreen.withAlpha (0.22f));
    grad.addColour (0.75, glowGreen.withAlpha (0.06f));
    g.setGradientFill (grad);
    g.fillEllipse (0, 0, 160, 160);

    liveAssets = this;
}

Assets::~Assets()
{
    if (liveAssets == this) liveAssets = nullptr;
}

const Assets* assets() { return liveAssets; }

Font displayFont (float h)
{
    if (auto* a = assets()) return Font (FontOptions (a->display).withHeight (h));
    return Font (FontOptions (h, Font::bold));
}
Font monoFont (float h)
{
    if (auto* a = assets()) return Font (FontOptions (a->mono).withHeight (h));
    return Font (FontOptions (Font::getDefaultMonospacedFontName(), h, Font::plain));
}

void fluoroText (Graphics& g, const String& text, Rectangle<float> r, Justification j, const Font& f, Colour lit, float uv, float haloScale)
{
    g.setFont (f);
    const float a = ambient (uv);
    if (uv > 0.02f)
    {
        // halo: the text drawn faintly around itself, wider rings fainter
        const float glow = juce::jlimit (0.0f, 1.0f, uv) * haloScale;
        // one ring of offset copies (kept cheap: this text is drawn on the host's UI thread)
        g.setColour (lit.withAlpha (0.11f * glow));
        for (int k = 0; k < 8; ++k)
        {
            const float ang = MathConstants<float>::twoPi * (float) k / 8.0f;
            g.drawText (text, r.translated (2.2f * std::cos (ang), 2.2f * std::sin (ang)), j, false);
        }
    }
    g.setColour (unlitText.interpolatedWith (lit, a));
    g.drawText (text, r, j, false);
}

void sectionFrame (Graphics& g, Rectangle<float> r, const String& name, Colour accent, float uv)
{
    // matte black panel inset
    g.setColour (panel);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (r.translated (0, 1.5f), 10.0f, 2.0f);

    // UV paint outline: soft glow plus a thin line
    const Colour c = fluoro (accent, uv, Colour (0xff2c2833));
    if (uv > 0.02f)
    {
        g.setColour (accent.withAlpha (0.10f * uv));
        g.drawRoundedRectangle (r.reduced (1.0f), 10.0f, 5.0f);
    }
    g.setColour (c.withAlpha (0.85f));
    g.drawRoundedRectangle (r.reduced (1.0f), 10.0f, 1.3f);

    // name on a strip of fluorescent tape
    const auto f = displayFont (12.5f);
    const float w = GlyphArrangement::getStringWidth (f, name) + 22.0f;
    auto tag = Rectangle<float> (r.getX() + 16.0f, r.getY() - 9.0f, w, 18.0f);
    g.setColour (panel);
    g.fillRect (tag.expanded (4.0f, 0));
    g.setColour (c);
    g.fillRoundedRectangle (tag, 3.0f);
    if (uv > 0.02f)
    {
        g.setColour (accent.withAlpha (0.18f * uv));
        g.drawRoundedRectangle (tag.expanded (2.0f), 5.0f, 3.0f);
    }
    g.setFont (f);
    g.setColour (Colour (0xff0b0a10));
    g.drawText (name, tag, Justification::centred, false);
}

// ------------------------------------------------------------------ LookAndFeel
LookAndFeel::LookAndFeel()
{
    setColour (PopupMenu::backgroundColourId, panel);
    setColour (PopupMenu::textColourId, glowGreenHi);
    setColour (PopupMenu::highlightedBackgroundColourId, uvDeep);
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (PopupMenu::headerTextColourId, paintPink);
    setColour (ComboBox::textColourId, glowGreenHi);
    setColour (ComboBox::arrowColourId, glowGreen);
}

void LookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
    g.setColour (Colour (0xff09080d));
    g.fillRoundedRectangle (r, 5.0f);
    const auto c = fluoro (glowGreen, uv, Colour (0xff35303d));
    g.setColour (c.withAlpha (box.isMouseOver() ? 1.0f : 0.8f));
    g.drawRoundedRectangle (r, 5.0f, 1.3f);
    // arrow
    Path p;
    const float cx = (float) w - 15.0f, cy = (float) h * 0.5f;
    p.addTriangle (cx - 5.0f, cy - 2.5f, cx + 5.0f, cy - 2.5f, cx, cy + 3.5f);
    g.setColour (c);
    g.fillPath (p);
    box.setColour (ComboBox::textColourId, fluoro (glowGreenHi, uv));
}

void LookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (8, 1, box.getWidth() - 30, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

void LookAndFeel::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    g.fillAll (panel);
    g.setColour (uvViolet.withAlpha (0.6f));
    g.drawRect (0, 0, w, h, 1);
}

void LookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (down ? uvDeep.withAlpha (0.5f) : Colour (0xff09080d));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (fluoro (glowGreen, uv, Colour (0xff35303d)).withAlpha (over ? 1.0f : 0.8f));
    g.drawRoundedRectangle (r, 5.0f, 1.3f);
}

void LookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setFont (monoFont (16.0f));
    g.setColour (fluoro (glowGreenHi, uv));
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred, false);
}
} // namespace theme
