#include "TapePath.h"
#include "Theme.h"

using namespace juce;

void TapePath::update (const State& s, float dt)
{
    // speed deviation from the change in transport offset (more delay = tape slower)
    const float d = (s.transportMs - lastTransport) / jmax (dt * 1000.0f, 1.0f);
    lastTransport = s.transportMs;
    speedDev += 0.3f * (jlimit (-0.05f, 0.05f, -d) - speedDev);

    const float speed = 1.0f + speedDev * 6.0f;
    tapePos += dt * 38.0f * speed;
    reelAngle += dt * 1.6f * speed;
    capAngle += dt * MathConstants<float>::twoPi * 1.2f * speed;
    st = s;
    repaint();
}

void TapePath::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float uv = st.uv;

    // housing
    g.setColour (Colour (0xff08070c));
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (theme::fluoro (theme::paintPink, uv, Colour (0xff2c2833)).withAlpha (0.55f));
    g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);

    const float cy = b.getCentreY() + 4.0f;
    const float reelR = b.getHeight() * 0.36f;
    const Point<float> supply (b.getX() + 18.0f + reelR, cy), takeup (b.getRight() - 18.0f - reelR, cy);

    // reels (dark, with UV-painted spokes)
    auto drawReel = [&] (Point<float> c, float ang)
    {
        g.setColour (Colour (0xff1a1720));
        g.fillEllipse (Rectangle<float> (reelR * 2, reelR * 2).withCentre (c));
        g.setColour (Colour (0xff2b1c12));   // wound tape
        g.fillEllipse (Rectangle<float> (reelR * 1.5f, reelR * 1.5f).withCentre (c));
        g.setColour (theme::fluoro (theme::paintOrange, uv, Colour (0xff3a3540)));
        for (int k = 0; k < 3; ++k)
        {
            const float a = ang + MathConstants<float>::twoPi * (float) k / 3.0f;
            g.drawLine (c.x, c.y, c.x + reelR * 0.95f * std::cos (a), c.y + reelR * 0.95f * std::sin (a), 2.0f);
        }
        g.fillEllipse (Rectangle<float> (7, 7).withCentre (c));
    };
    drawReel (supply, reelAngle);
    drawReel (takeup, reelAngle * 0.82f + 1.0f);

    // head positions: record head, then playback heads at their spacing (scaled for display)
    const float x0 = supply.x + reelR + 40.0f;
    const float x1 = takeup.x - reelR - 90.0f;
    const float recX = x0;
    const float maxSpan = 3.2f + 3.0f * 20.0f;
    auto headX = [&] (int h) { return recX + 40.0f + (x1 - recX - 40.0f) * ((float) h * st.spacingMs + 3.2f) / maxSpan; };
    const float tapeY = cy - 2.0f;

    // tape ribbon (shakes with flutter: a travelling ripple whose size follows the transport)
    const float shake = jlimit (0.0f, 3.5f, std::abs (speedDev) * 220.0f + st.flutter * 0.8f);
    Path tape;
    const float tx0 = supply.x, tx1 = takeup.x;
    for (int i = 0; i <= 120; ++i)
    {
        const float x = tx0 + (tx1 - tx0) * (float) i / 120.0f;
        const float ripple = shake * std::sin (x * 0.11f - tapePos * 0.6f * st.flutterRate * 0.13f) * std::sin ((x - tx0) / (tx1 - tx0) * MathConstants<float>::pi);
        if (i == 0) tape.startNewSubPath (x, tapeY + ripple); else tape.lineTo (x, tapeY + ripple);
    }
    g.setColour (Colour (0xff3a2616));
    g.strokePath (tape, PathStrokeType (5.0f));
    g.setColour (Colour (0xff6b4a2c).withAlpha (0.5f));
    g.strokePath (tape, PathStrokeType (1.0f));

    // moving oxide marks on the tape
    g.setColour (theme::fluoro (theme::paintYellow, uv, Colour (0xff3a3540)).withAlpha (0.6f));
    const float gap = 26.0f;
    for (float x = tx0 + std::fmod (tapePos, gap); x < tx1; x += gap)
        g.fillRect (x, tapeY - 1.0f, 6.0f, 2.0f);

    // heads
    auto drawHead = [&] (float x, const String& label, bool active, Colour paint)
    {
        auto hr = Rectangle<float> (16.0f, 22.0f).withCentre ({ x, tapeY + 13.0f });
        ColourGradient chrome (Colour (active ? 0xffb9b7c2 : 0xff4a4852), hr.getX(), hr.getY(),
                               Colour (active ? 0xff3c3a44 : 0xff1c1b21), hr.getRight(), hr.getBottom(), false);
        g.setGradientFill (chrome);
        g.fillRoundedRectangle (hr, 3.0f);
        g.setColour (Colours::black.withAlpha (0.7f));
        g.drawLine (x, hr.getY() + 1, x, hr.getY() + 6, 1.2f);   // head gap
        theme::fluoroText (g, label, { x - 26.0f, hr.getBottom() + 2.0f, 52.0f, 14.0f }, Justification::centred,
                           theme::monoFont (12.0f), active ? paint : Colour (0xff3a3540), active ? uv : 0.0f, 0.6f);
    };
    drawHead (recX, "REC", true, theme::paintPink);
    for (int h = 0; h < 4; ++h)
        drawHead (headX (h), "PB" + String (h + 1), h < st.heads, theme::glowGreen);

    // capstan + pinch roller
    const Point<float> cap (x1 + 46.0f, tapeY + 9.0f), roll (x1 + 46.0f, tapeY - 13.0f);
    g.setColour (Colour (0xff9a98a3));
    g.fillEllipse (Rectangle<float> (12, 12).withCentre (cap));
    g.setColour (Colour (0xff141318));
    g.fillEllipse (Rectangle<float> (22, 22).withCentre (roll));
    g.setColour (theme::fluoro (theme::paintCyan, uv, Colour (0xff3a3540)));
    g.drawLine (roll.x, roll.y, roll.x + 9.0f * std::cos (capAngle * 0.413f), roll.y + 9.0f * std::sin (capAngle * 0.413f), 2.0f);
    g.drawLine (cap.x, cap.y, cap.x + 5.0f * std::cos (capAngle), cap.y + 5.0f * std::sin (capAngle), 1.5f);

    // labels
    theme::fluoroText (g, "TRANSPORT", { b.getX() + 14.0f, b.getY() + 6.0f, 200.0f, 14.0f }, Justification::left,
                       theme::monoFont (12.0f), theme::paintPink, uv, 0.6f);
    const float pct = speedDev * 100.0f;
    theme::fluoroText (g, String::formatted ("SPEED %+.2f%%", pct), { b.getRight() - 214.0f, b.getY() + 6.0f, 200.0f, 14.0f },
                       Justification::right, theme::monoFont (12.0f), theme::paintCyan, uv, 0.6f);
}
