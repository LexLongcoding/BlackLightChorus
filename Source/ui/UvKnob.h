#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Theme.h"

// A glow-in-the-dark knob cap: scalloped skirt, smooth top, a dark pointer slot.
// It is drawn in UV-reactive paint, so it lights up green as the black light gets brighter.
class UvKnob : public juce::Component, private juce::Slider::Listener
{
public:
    UvKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& name, juce::Colour accent);
    ~UvKnob() override;

    void setUv (float newUv);
    void paint (juce::Graphics&) override;
    void resized() override;

    juce::Slider slider;

    // drawn by the editor too (for the manual's close-up); exposed for that reason
    static void drawCap (juce::Graphics&, juce::Point<float> centre, float radius, float angle, float uv);

private:
    void sliderValueChanged (juce::Slider*) override { repaint(); }

    struct NoDraw : juce::LookAndFeel_V4
    {
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {}
    } noDraw;

    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::String name;
    juce::Colour accent;
    float uv = 0.5f;
    juce::Rectangle<float> knobArea;
};
