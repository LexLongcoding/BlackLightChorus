#include "BlackLightBar.h"
#include "Theme.h"

using namespace juce;

BlackLightBar::BlackLightBar()
{
    setOpaque (true);
    setInterceptsMouseClicks (false, false);
}

Rectangle<float> BlackLightBar::tubeRect (Rectangle<float> b)
{
    const float w = b.getWidth() * 0.76f;
    return { b.getCentreX() - w * 0.5f, b.getY() + 74.0f, w, 22.0f };
}

void BlackLightBar::resized() { renderStatic(); bakeBase(); }

void BlackLightBar::bakeBase()
{
    const int w = getWidth(), h = getHeight();
    if (w <= 0 || h <= 0) return;
    const float s = jmax (1.0f, backdropScale);
    base = Image (Image::RGB, roundToInt ((float) w * s), roundToInt ((float) h * s), false);
    Graphics g (base);
    if (backdrop != nullptr && backdrop->isValid())
        g.drawImage (*backdrop, 0, 0, base.getWidth(), base.getHeight(), 0, 0,
                     roundToInt ((float) w * backdropScale), roundToInt ((float) h * backdropScale));
    else
        g.fillAll (theme::wall);
    g.addTransform (AffineTransform::scale (s));
    g.drawImage (fixture, getLocalBounds().toFloat(), RectanglePlacement::stretchToFit);
}

void BlackLightBar::setLevel (float b)
{
    b = std::round (jlimit (0.0f, 1.0f, b) * 64.0f) / 64.0f;
    if (b == level) return;
    level = b;
    repaint();
}

void BlackLightBar::renderStatic()
{
    const int w = getWidth(), h = getHeight();
    if (w <= 0 || h <= 0) return;
    const auto tube = tubeRect (getLocalBounds().toFloat());
    const float scale = 2.0f;   // render the fixture at 2x so it stays sharp when the window is enlarged

    // --- bloom: violet light spreading over the wall (drawn at full strength; painted with opacity)
    bloom = Image (Image::ARGB, w, h, true);
    {
        Graphics g (bloom);
        auto ellipseGlow = [&g] (Point<float> c, float rx, float ry, Colour col, float alpha)
        {
            Graphics::ScopedSaveState s (g);
            g.addTransform (AffineTransform::scale (rx, ry).translated (c));
            ColourGradient grad (col.withAlpha (alpha), 0, 0, col.withAlpha (0.0f), 1, 0, true);
            grad.addColour (0.35, col.withAlpha (alpha * 0.45f));
            grad.addColour (0.7, col.withAlpha (alpha * 0.12f));
            g.setGradientFill (grad);
            g.fillEllipse (-1, -1, 2, 2);
        };
        const auto c = tube.getCentre();
        ellipseGlow (c.translated (0, -10), tube.getWidth() * 0.66f, 80.0f, theme::uvDeep, 0.55f);
        ellipseGlow (c, tube.getWidth() * 0.58f, 52.0f, theme::uvViolet, 0.55f);
        ellipseGlow (c, tube.getWidth() * 0.54f, 24.0f, Colour (0xffc77dff), 0.5f);
    }

    // --- fixture: brushed aluminium channel with end tabs, sockets and two screws (like a real UV bar)
    fixture = Image (Image::ARGB, (int) (w * scale), (int) (h * scale), true);
    {
        Graphics g (fixture);
        g.addTransform (AffineTransform::scale (scale));
        auto br = Rectangle<float> (tube.getX() - 24.0f, tube.getY() - 16.0f, tube.getWidth() + 48.0f, 40.0f);

        // end tabs angled up, as on the photo
        for (int side = 0; side < 2; ++side)
        {
            Path tab;
            const float x = side == 0 ? br.getX() : br.getRight();
            const float dir = side == 0 ? -1.0f : 1.0f;
            tab.startNewSubPath (x, br.getY() + 4);
            tab.lineTo (x + dir * 10.0f, br.getY() - 4);
            tab.lineTo (x + dir * 12.0f, br.getY());
            tab.lineTo (x + dir * 3.0f, br.getBottom() - 6);
            tab.lineTo (x, br.getBottom() - 6);
            tab.closeSubPath();
            g.setColour (Colour (0xff3a3842));
            g.fillPath (tab);
        }

        ColourGradient metal (Colour (0xff4a4852), br.getX(), br.getY(), Colour (0xff17161c), br.getX(), br.getBottom(), false);
        metal.addColour (0.25, Colour (0xff5d5b66));
        metal.addColour (0.55, Colour (0xff2a2930));
        g.setGradientFill (metal);
        g.fillRoundedRectangle (br, 3.0f);
        // brushed lines
        Random rnd (7);
        for (int i = 0; i < 70; ++i)
        {
            const float y = br.getY() + 2 + rnd.nextFloat() * (br.getHeight() - 4);
            g.setColour (Colours::white.withAlpha (0.015f + 0.02f * rnd.nextFloat()));
            g.drawHorizontalLine ((int) y, br.getX() + 3, br.getRight() - 3);
        }
        g.setColour (Colours::white.withAlpha (0.12f));
        g.drawLine (br.getX() + 3, br.getY() + 1, br.getRight() - 3, br.getY() + 1, 1.0f);

        // two mounting screws
        for (float sx : { br.getCentreX() - 46.0f, br.getCentreX() + 46.0f })
        {
            const Point<float> sc (sx, br.getY() + 7.5f);
            g.setColour (Colour (0xff0c0b10));
            g.fillEllipse (Rectangle<float> (9, 9).withCentre (sc));
            g.setColour (Colour (0xff6a6873));
            g.drawEllipse (Rectangle<float> (9, 9).withCentre (sc), 1.0f);
            g.drawLine (sc.x - 3, sc.y, sc.x + 3, sc.y, 1.2f);
        }

        // tube sockets
        for (float sx : { tube.getX() - 10.0f, tube.getRight() - 4.0f })
        {
            auto sock = Rectangle<float> (sx, tube.getY() - 4.0f, 14.0f, tube.getHeight() + 8.0f);
            ColourGradient sg (Colour (0xff8a8893), sock.getX(), sock.getY(), Colour (0xff2b2a31), sock.getX(), sock.getBottom(), false);
            g.setGradientFill (sg);
            g.fillRoundedRectangle (sock, 3.0f);
            g.setColour (Colours::black.withAlpha (0.5f));
            g.drawRoundedRectangle (sock, 3.0f, 1.0f);
        }
    }
}

void BlackLightBar::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto tube = tubeRect (b);
    const float L = level;

    if (base.isValid()) g.drawImage (base, b, RectanglePlacement::stretchToFit);
    else g.fillAll (theme::wall);

    if (L > 0.003f)
    {
        g.setOpacity (jlimit (0.0f, 1.0f, 0.12f + 0.88f * L) * jmin (1.0f, L * 6.0f));
        g.drawImageAt (bloom, 0, 0);
        g.setOpacity (1.0f);
    }

    // the bracket catches the violet light
    if (L > 0.003f)
    {
        auto br = Rectangle<float> (tube.getX() - 24.0f, tube.getY() - 16.0f, tube.getWidth() + 48.0f, 40.0f);
        g.setColour (theme::uvViolet.withAlpha (0.35f * L));
        g.fillRoundedRectangle (br, 3.0f);
    }

    // the tube: dark violet glass when off, a glowing lavender core when on
    const Colour glassOff (0xff1d1528);
    const Colour edge  = glassOff.interpolatedWith (Colour (0xffa24bff), jmin (1.0f, L * 1.4f));
    const Colour mid   = glassOff.brighter (0.15f).interpolatedWith (Colour (0xffd38cff), L);
    const Colour core  = glassOff.brighter (0.3f).interpolatedWith (theme::tubeCore, std::pow (L, 1.3f));

    // halo right around the glass
    if (L > 0.003f)
        for (int i = 4; i >= 1; --i)
        {
            g.setColour (Colour (0xffb560ff).withAlpha (0.07f * L));
            g.fillRoundedRectangle (tube.expanded ((float) i * 3.0f, (float) i * 2.2f), tube.getHeight() * 0.5f + (float) i * 2.0f);
        }

    ColourGradient tg (edge, 0, tube.getY(), edge, 0, tube.getBottom(), false);
    tg.addColour (0.32, mid);
    tg.addColour (0.48, core);
    tg.addColour (0.62, mid);
    g.setGradientFill (tg);
    g.fillRoundedRectangle (tube, tube.getHeight() * 0.5f);

    // specular line on the glass
    g.setColour (Colours::white.withAlpha (0.10f + 0.25f * L));
    g.fillRoundedRectangle (tube.getX() + 8, tube.getY() + 3.5f, tube.getWidth() - 16, 1.6f, 0.8f);
    g.setColour (Colours::black.withAlpha (0.35f * (1.0f - L)));
    g.drawRoundedRectangle (tube, tube.getHeight() * 0.5f, 1.0f);
}
