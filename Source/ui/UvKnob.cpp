#include "UvKnob.h"

using namespace juce;

namespace
{
constexpr float kStart = -2.36f, kEnd = 2.36f;   // rotary range, radians from 12 o'clock

// soft radial halo, rendered once and drawn at any size with any opacity
const Image& haloSprite()
{
    static Image img = []
    {
        Image im (Image::ARGB, 160, 160, true);
        Graphics g (im);
        ColourGradient grad (theme::glowGreen.withAlpha (0.55f), 80, 80, theme::glowGreen.withAlpha (0.0f), 80, 0, true);
        grad.addColour (0.45, theme::glowGreen.withAlpha (0.22f));
        grad.addColour (0.75, theme::glowGreen.withAlpha (0.06f));
        g.setGradientFill (grad);
        g.fillEllipse (0, 0, 160, 160);
        return im;
    }();
    return img;
}
}

UvKnob::UvKnob (AudioProcessorValueTreeState& apvts, const String& paramId, const String& displayName, Colour accentColour)
    : name (displayName), accent (accentColour)
{
    param = apvts.getParameter (paramId);
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::twoPi + kStart, MathConstants<float>::twoPi + kEnd, true);
    slider.setLookAndFeel (&noDraw);
    slider.setMouseDragSensitivity (220);
    slider.setVelocityBasedMode (false);
    slider.addListener (this);
    addAndMakeVisible (slider);
    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);
    if (param != nullptr)
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    slider.setPopupDisplayEnabled (false, false, nullptr);
    setTitle (displayName);
}

UvKnob::~UvKnob()
{
    slider.removeListener (this);
    slider.setLookAndFeel (nullptr);
}

void UvKnob::setUv (float newUv)
{
    if (std::abs (newUv - uv) < 1.0e-4f) return;
    uv = newUv;
    repaint();
}

void UvKnob::resized()
{
    auto b = getLocalBounds().toFloat();
    // knob + scale dots + name + value must fit: 10 + 1.26 d + 38 <= height
    const float d = jmin (b.getWidth() * 0.62f, (b.getHeight() - 48.0f) / 1.26f);
    knobArea = Rectangle<float> (d, d).withCentre ({ b.getCentreX(), b.getY() + 10.0f + d * 0.62f });
    slider.setBounds (knobArea.expanded (d * 0.2f).toNearestInt());
}

void UvKnob::drawCap (Graphics& g, Point<float> c, float R, float angle, float uv)
{
    const float a = theme::ambient (uv);
    const Colour body = theme::knobUnlit.interpolatedWith (theme::glowGreen, a);
    const Colour light = theme::knobUnlit.brighter (0.25f).interpolatedWith (theme::glowGreenHi, a);

    // halo: the pigment glows into the dark around it
    if (uv > 0.02f)
    {
        const float hs = R * 3.0f;
        g.setOpacity (jlimit (0.0f, 1.0f, uv * 0.9f));
        g.drawImage (haloSprite(), Rectangle<float> (hs, hs).withCentre (c), RectanglePlacement::stretchToFit);
        g.setOpacity (1.0f);
    }

    // drop shadow on the panel
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillEllipse (Rectangle<float> (R * 2.08f, R * 2.08f).withCentre (c.translated (0, R * 0.08f)));

    // scalloped skirt (rotates with the knob)
    Path skirt;
    const int scallops = 14, pts = 224;
    for (int i = 0; i <= pts; ++i)
    {
        const float t = MathConstants<float>::twoPi * (float) i / (float) pts;
        const float notch = std::pow (0.5f + 0.5f * std::cos ((float) scallops * t), 5.0f);
        const float r = R * (1.0f - 0.085f * notch);
        const Point<float> p (c.x + r * std::sin (t + angle), c.y - r * std::cos (t + angle));
        if (i == 0) skirt.startNewSubPath (p); else skirt.lineTo (p);
    }
    skirt.closeSubPath();
    ColourGradient sg (light, c.x - R * 0.4f, c.y - R * 0.5f, body.darker (0.35f), c.x + R * 0.6f, c.y + R * 0.8f, true);
    g.setGradientFill (sg);
    g.fillPath (skirt);
    g.setColour (body.darker (0.6f).withAlpha (0.6f));
    g.strokePath (skirt, PathStrokeType (1.0f));

    // smooth top cap, slightly raised
    const float rc = R * 0.74f;
    auto cap = Rectangle<float> (rc * 2.0f, rc * 2.0f).withCentre (c);
    g.setColour (body.darker (0.45f).withAlpha (0.7f));
    g.drawEllipse (cap.expanded (1.2f), 1.6f);
    ColourGradient cg (light.brighter (0.1f), c.x - rc * 0.3f, c.y - rc * 0.45f, body, c.x + rc * 0.5f, c.y + rc * 0.7f, true);
    g.setGradientFill (cg);
    g.fillEllipse (cap);

    // phosphor grain: tiny brighter specks in the pigment
    Random rnd (1234);
    g.setColour (light.brighter (0.4f).withAlpha (0.35f * a));
    for (int i = 0; i < 46; ++i)
    {
        const float ang = rnd.nextFloat() * MathConstants<float>::twoPi + angle;
        const float rr = std::sqrt (rnd.nextFloat()) * R * 0.92f;
        const float s = R * (0.02f + 0.025f * rnd.nextFloat());
        g.fillEllipse (c.x + rr * std::sin (ang) - s, c.y - rr * std::cos (ang) - s, 2 * s, 2 * s);
    }

    // pointer slot: a dark groove that does not glow
    const float w = jmax (2.2f, R * 0.11f);
    Path slot;
    slot.addRoundedRectangle (-w * 0.5f, -R * 0.78f, w, R * 0.5f, w * 0.5f);
    slot.applyTransform (AffineTransform::rotation (angle).translated (c));
    g.setColour (Colour (0xff0a110b));
    g.fillPath (slot);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.strokePath (slot, PathStrokeType (1.0f));
}

void UvKnob::paint (Graphics& g)
{
    if (param == nullptr) return;
    const float v = param->getValue();
    const float angle = kStart + v * (kEnd - kStart);
    const auto c = knobArea.getCentre();
    const float R = knobArea.getWidth() * 0.5f;

    // scale dots in UV paint around the knob (lit up to the current value)
    const auto steps = param->getNumSteps();
    const int ticks = steps > 1 && steps <= 8 ? steps : 11;
    for (int i = 0; i < ticks; ++i)
    {
        const float t = (float) i / (float) (ticks - 1);
        const float ang = kStart + t * (kEnd - kStart);
        const Point<float> p (c.x + R * 1.24f * std::sin (ang), c.y - R * 1.24f * std::cos (ang));
        const bool lit = t <= v + 1.0e-3f;
        const float s = lit ? 3.0f : 2.2f;
        if (lit && uv > 0.02f)
        {
            g.setColour (accent.withAlpha (0.22f * uv));
            g.fillEllipse (Rectangle<float> (s * 3.2f, s * 3.2f).withCentre (p));
        }
        g.setColour (lit ? theme::fluoro (accent, uv) : Colour (0xff302b38));
        g.fillEllipse (Rectangle<float> (s, s).withCentre (p));
    }

    drawCap (g, c, R, angle, uv);

    // name and value
    auto b = getLocalBounds().toFloat();
    const float ty = knobArea.getBottom() + R * 0.32f + 4.0f;
    theme::fluoroText (g, name, { b.getX(), ty, b.getWidth(), 16.0f }, Justification::centred,
                       theme::displayFont (jmin (12.5f, b.getWidth() * 0.13f)), theme::paintWhite, uv, 0.8f);
    theme::fluoroText (g, param->getCurrentValueAsText(), { b.getX(), ty + 16.0f, b.getWidth(), 16.0f }, Justification::centred,
                       theme::monoFont (14.0f), accent, uv, 0.6f);
}
