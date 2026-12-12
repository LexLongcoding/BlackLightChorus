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

private:
    void timerCallback() override { refresh (1.0f / 30.0f); }
    void renderBackground();
    void syncPresetBox();
    void layoutCanvas();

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
    float tubeSmooth = 0.0f;
    float glowSmooth = -1.0f;
    float flickerPhase = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BlackLightChorusEditor)
};
