#include "PluginEditor.h"
#include "Parameters.h"
#include "Presets.h"

using namespace juce;

namespace
{
struct KnobDef { const char* id; const char* name; int row; };
const KnobDef kKnobs[] = {
    { ids::wow, "WOW", 0 }, { ids::wowRate, "WOW RATE", 0 }, { ids::flutter, "FLUTTER", 0 },
    { ids::flutterRate, "FLUTTER RATE", 0 }, { ids::drift, "DRIFT", 0 }, { ids::splice, "SPLICE", 0 },
    { ids::heads, "HEADS", 1 }, { ids::spacing, "SPACING", 1 }, { ids::wear, "HEAD WEAR", 1 },
    { ids::saturation, "SATURATION", 2 }, { ids::crosstalk, "CROSSTALK", 2 }, { ids::stereo, "STEREO", 2 },
    { ids::mix, "MIX", 3 }, { ids::output, "OUTPUT", 3 },
};

// section frames on the canvas
const Rectangle<float> kTransportFrame { 24, 284, 580, 182 };
const Rectangle<float> kHeadsFrame     { 620, 284, 356, 182 };
const Rectangle<float> kTapeFrame      { 24, 488, 480, 160 };
const Rectangle<float> kOutputFrame    { 520, 488, 456, 160 };
const Rectangle<int>   kTapePath       { 24, 176, 952, 88 };

Colour sectionColour (int row)
{
    switch (row)
    {
        case 0: return theme::paintPink;
        case 1: return theme::paintOrange;
        case 2: return theme::paintYellow;
        default: return theme::paintCyan;
    }
}
}

BlackLightChorusEditor::BlackLightChorusEditor (BlackLightChorusProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (canvas);
    canvas.setOpaque (true);
    canvas.painter = [this] (Graphics& g)
    {
        if (background.isValid()) g.drawImage (background, canvas.getLocalBounds().toFloat(), RectanglePlacement::stretchToFit);
        else g.fillAll (theme::wall);
    };

    for (auto& k : kKnobs)
    {
        knobs.push_back (std::make_unique<UvKnob> (proc.apvts, k.id, k.name, sectionColour (k.row)));
        canvas.addAndMakeVisible (*knobs.back());
    }

    tapePath.setOpaque (true);
    canvas.addAndMakeVisible (tapePath);
    canvas.addAndMakeVisible (bar);

    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setTitle ("Preset");
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedItemIndex();
        if (idx >= 0 && idx != proc.getCurrentProgram()) proc.setCurrentProgram (idx);
    };
    prevButton.onClick = [this] { presetBox.setSelectedItemIndex ((proc.getCurrentProgram() + proc.getNumPrograms() - 1) % proc.getNumPrograms()); };
    nextButton.onClick = [this] { presetBox.setSelectedItemIndex ((proc.getCurrentProgram() + 1) % proc.getNumPrograms()); };
    canvas.addAndMakeVisible (presetBox);
    canvas.addAndMakeVisible (prevButton);
    canvas.addAndMakeVisible (nextButton);
    syncPresetBox();

    layoutCanvas();

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) kW / (double) kH);
    setResizeLimits (kW * 6 / 10, kH * 6 / 10, kW * 2, kH * 2);
    setSize (kW, kH);

    refresh (0.0f);
    startTimerHz (30);
}

BlackLightChorusEditor::~BlackLightChorusEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BlackLightChorusEditor::syncPresetBox()
{
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void BlackLightChorusEditor::layoutCanvas()
{
    canvas.setBounds (0, 0, kW, kH);
    bar.setBounds (0, 0, kW, 172);
    tapePath.setBounds (kTapePath);

    prevButton.setBounds (690, 118, 30, 28);
    presetBox.setBounds (724, 118, 216, 28);
    nextButton.setBounds (944, 118, 30, 28);

    int i0 = 0;
    auto place = [&] (Rectangle<float> frame, int count, int startIndex, float knobH)
    {
        const float w = (frame.getWidth() - 16.0f) / (float) count;
        for (int i = 0; i < count; ++i)
            knobs[(size_t) (startIndex + i)]->setBounds (Rectangle<float> (frame.getX() + 8.0f + w * (float) i, frame.getY() + 14.0f, w, knobH).toNearestInt());
    };
    place (kTransportFrame, 6, i0, 164.0f);  i0 += 6;
    place (kHeadsFrame, 3, i0, 164.0f);      i0 += 3;
    place (kTapeFrame, 3, i0, 142.0f);       i0 += 3;
    // output: MIX and OUTPUT on the left two thirds, the UV readout on the right
    {
        const float w = (kOutputFrame.getWidth() - 16.0f) / 3.0f;
        for (int i = 0; i < 2; ++i)
            knobs[(size_t) (i0 + i)]->setBounds (Rectangle<float> (kOutputFrame.getX() + 8.0f + w * (float) i, kOutputFrame.getY() + 14.0f, w, 142.0f).toNearestInt());
    }
}

void BlackLightChorusEditor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    canvas.setTransform (AffineTransform::scale (s));
    renderBackground();
    bar.setBackdrop (&background, bgScale);
    canvas.repaint();
}

void BlackLightChorusEditor::paint (Graphics& g) { g.fillAll (theme::wall); }

void BlackLightChorusEditor::renderBackground()
{
    // render at the real pixel size of the window (no bigger): this runs on the host's UI thread
    const float display = jlimit (1.0f, 3.0f, (float) Component::getApproximateScaleFactorForComponent (this));
    const float s = jlimit (1.0f, 3.0f, display * (float) getWidth() / (float) kW);
    bgScale = s;
    background = Image (Image::RGB, roundToInt ((float) kW * s), roundToInt ((float) kH * s), false);
    Graphics g (background);
    g.addTransform (AffineTransform::scale (s));
    const float u = jmax (0.0f, uv);

    // the wall, faintly lit violet from above
    g.fillAll (theme::wall);
    {
        ColourGradient wallLight (theme::uvDeep.withAlpha (0.28f * u), (float) kW * 0.5f, 60.0f,
                                  theme::uvDeep.withAlpha (0.0f), (float) kW * 0.5f, 420.0f, true);
        g.setGradientFill (wallLight);
        g.fillRect (0, 0, kW, kH);
    }

    // the main panel
    auto panel = Rectangle<float> (10, 164, (float) kW - 20, (float) kH - 172);
    g.setColour (Colour (0xff0a0910));
    g.fillRoundedRectangle (panel, 12.0f);
    {
        // light falling on the top of the panel from the tube
        ColourGradient pool (theme::uvViolet.withAlpha (0.20f * u), (float) kW * 0.5f, panel.getY(),
                             theme::uvViolet.withAlpha (0.0f), (float) kW * 0.5f, panel.getY() + 180.0f, false);
        g.setGradientFill (pool);
        g.fillRoundedRectangle (panel, 12.0f);
    }
    // fine speckle texture (black crinkle paint)
    Random rnd (42);
    for (int i = 0; i < 1400; ++i)
    {
        g.setColour (Colours::white.withAlpha (0.018f + 0.02f * rnd.nextFloat()));
        g.fillRect (panel.getX() + rnd.nextFloat() * panel.getWidth(), panel.getY() + rnd.nextFloat() * panel.getHeight(), 1.0f, 1.0f);
    }
    g.setColour (theme::panelEdge);
    g.drawRoundedRectangle (panel, 12.0f, 1.0f);

    // title in UV paint
    const auto title = theme::displayFont (30.0f);
    theme::fluoroText (g, "BLACK LIGHT", { 30, 114, 260, 36 }, Justification::left, title, theme::glowGreenHi, u, 1.2f);
    const float w1 = GlyphArrangement::getStringWidth (title, "BLACK LIGHT ");
    theme::fluoroText (g, "CHORUS", { 30 + w1, 114, 200, 36 }, Justification::left, title, theme::paintPink, u, 1.2f);
    theme::fluoroText (g, "TAPE TRANSPORT CHORUS", { 34, 146, 400, 16 }, Justification::left, theme::monoFont (13.0f), theme::paintCyan, u, 0.6f);

    // sections
    theme::sectionFrame (g, kTransportFrame, "TRANSPORT", theme::paintPink, u);
    theme::sectionFrame (g, kHeadsFrame, "HEADS", theme::paintOrange, u);
    theme::sectionFrame (g, kTapeFrame, "TAPE", theme::paintYellow, u);
    theme::sectionFrame (g, kOutputFrame, "OUTPUT", theme::paintCyan, u);

    // UV readout: how much effect is applied, as the black light sees it
    {
        const float w = (kOutputFrame.getWidth() - 16.0f) / 3.0f;
        auto r = Rectangle<float> (kOutputFrame.getX() + 8.0f + 2.0f * w, kOutputFrame.getY() + 20.0f, w - 10.0f, 112.0f);
        g.setColour (Colour (0xff07060a));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (theme::fluoro (theme::uvViolet, u, Colour (0xff2c2833)));
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
        theme::fluoroText (g, "UV", r.withHeight (26.0f).translated (0, 8.0f), Justification::centred, theme::displayFont (14.0f), theme::paintWhite, u, 0.8f);
        theme::fluoroText (g, String (roundToInt (u * 100.0f)) + "%", r.withHeight (40.0f).translated (0, 34.0f), Justification::centred,
                           theme::monoFont (34.0f), Colour (0xffc77dff), u, 1.0f);
        // segment strip
        const int segs = 12;
        auto strip = Rectangle<float> (r.getX() + 12.0f, r.getBottom() - 24.0f, r.getWidth() - 24.0f, 10.0f);
        const float sw = strip.getWidth() / (float) segs;
        for (int i = 0; i < segs; ++i)
        {
            const bool lit = (float) (i + 1) / (float) segs <= u + 0.02f;
            g.setColour (lit ? Colour (0xffc77dff).interpolatedWith (theme::tubeCore, (float) i / (float) segs * 0.5f) : Colour (0xff1e1a26));
            g.fillRoundedRectangle (strip.getX() + sw * (float) i + 1.0f, strip.getY(), sw - 2.0f, strip.getHeight(), 2.0f);
        }
        theme::fluoroText (g, "EFFECT APPLIED", r.withHeight (14.0f).withY (r.getBottom() - 12.0f).translated (0, 15.0f).withY (r.getBottom() + 1.0f),
                           Justification::centred, theme::monoFont (11.0f), theme::paintWhite, u * 0.6f, 0.0f);
    }
}

void BlackLightChorusEditor::refresh (float dt)
{
    // Everything here runs on the host's UI thread, so it only repaints what actually changed:
    //  * the still background and the knobs only when the UV level changes (at most ~7 times a second),
    //  * the tube only when its brightness changes visibly,
    //  * the transport display every frame, but its still parts come from a cached image.
    const bool test = dt <= 0.0f;
    if (! test && ! animateWhenHidden && ! isShowing()) return;
    const double now = Time::getMillisecondCounterHiRes();
    const double t0 = now;

    const float q = std::round (proc.settingsGlow() * 32.0f) / 32.0f;
    if (q != uv) pendingUv = q;
    if (pendingUv >= 0.0f && (uv < 0.0f || now - lastFullRedraw > 150.0 || test))
    {
        uv = pendingUv;
        pendingUv = -1.0f;
        lastFullRedraw = now;
        lnf.uv = uv;
        renderBackground();
        bar.setBackdrop (&background, bgScale);
        for (auto& k : knobs) k->setUv (uv);
        canvas.repaint();
    }

    if (presetBox.getSelectedItemIndex() != proc.getCurrentProgram()) syncPresetBox();

    // the tube: the settings set its brightness; the audio makes it breathe (slowly, so it does not repaint all the time)
    const float act = proc.uiActivity.load (std::memory_order_relaxed);
    const float k = test ? 1.0f : 1.0f - std::exp (-dt / 0.3f);
    activitySmooth += (act - activitySmooth) * k;
    tubeSmooth += (uv * (0.82f + 0.18f * activitySmooth) - tubeSmooth) * (test ? 1.0f : 1.0f - std::exp (-dt / 0.1f));
    bar.setLevel (tubeSmooth);

    const auto p = proc.readParams();
    TapePath::State s;
    s.heads = p.heads; s.spacingMs = p.spacingMs; s.transportMs = proc.uiTransport.load (std::memory_order_relaxed);
    s.flutterRate = p.flutterRate; s.flutter = p.flutter; s.wow = p.wow; s.uv = uv;
    tapePath.update (s, test ? 1.0f / 30.0f : dt);

    if (! test)
    {
        // governor: how long our own work took this tick (the paint itself is measured by the host's
        // frame timing; a slow machine shows up as late timer callbacks too)
        const double late = jmax (0.0, (double) dt * 1000.0 - 1000.0 / currentHz);
        paintMsAvg = 0.9 * paintMsAvg + 0.1 * ((Time::getMillisecondCounterHiRes() - t0) + late);
        const int wantHz = paintMsAvg > 20.0 ? 12 : (paintMsAvg > 10.0 ? 20 : 30);
        if (wantHz != currentHz) { currentHz = wantHz; startTimerHz (currentHz); }
    }
}
