#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "ui/Theme.h"
#include "ui/UvKnob.h"
#include "ui/BlackLightBar.h"
#include "ui/TapePath.h"

class BlackLightChorusEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int kW = 1000, kH = 660;

    explicit BlackLightChorusEditor (BlackLightChorusProcessor&);
    ~BlackLightChorusEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // advance the animation by dt seconds (the timer calls this; tests call it directly)
    void refresh (float dt);
    float currentUv() const { return uv; }
    float currentTube() const { return bar.getLevel(); }
    bool animateWhenHidden = false;   // tests render the editor without putting it on screen

private:
    void timerCallback() override
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        const float dt = lastTick > 0.0 ? (float) juce::jlimit (0.005, 0.25, (now - lastTick) * 0.001) : 1.0f / 30.0f;
        lastTick = now;
        refresh (dt);
    }
    double lastTick = 0.0;
    void renderBackground();
    void syncPresetBox();
    void layoutCanvas();

    theme::Assets::Holder assets;   // first: fonts and shared images outlive everything that draws with them
    BlackLightChorusProcessor& proc;
    theme::LookAndFeel lnf;

    // everything lives on a fixed 1000x660 canvas that is scaled to the window size
    struct Canvas : juce::Component
    {
        std::function<void (juce::Graphics&)> painter;
        void paint (juce::Graphics& g) override { if (painter) painter (g); }
    } canvas;
    BlackLightBar bar;
    TapePath tapePath;
    std::vector<std::unique_ptr<UvKnob>> knobs;
    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" };

    juce::Image background;
    float uv = -1.0f;            // UV level used for the paint (settings driven, quantised)
    float pendingUv = -1.0f;     // a new UV level waiting for the next allowed full redraw
    double lastFullRedraw = 0.0; // ms
    float tubeSmooth = 0.0f, activitySmooth = 0.0f;
    float bgScale = 1.0f;

    // frame-rate governor: if drawing gets slow on this machine, animate less often
    double paintMsAvg = 0.0;
    int currentHz = 30;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BlackLightChorusEditor)
};
