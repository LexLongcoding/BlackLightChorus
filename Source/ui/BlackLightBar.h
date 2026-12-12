#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// The UV fixture across the top: an aluminium bracket holding a black-light tube.
// Its brightness follows how much effect is applied (MIX and the transport / tape amounts),
// and it shimmers a little with the live transport.
class BlackLightBar : public juce::Component
{
public:
    BlackLightBar();
    void setLevel (float brightness);       // 0..1 (quantised: repaints only when the change is visible)
    // the editor's still background (canvas coordinates x scale), so the bar can be opaque and never makes
    // the window behind it repaint
    void setBackdrop (const juce::Image* image, float scale) { backdrop = image; backdropScale = scale; bakeBase(); repaint(); }
    float getLevel() const { return level; }
    void paint (juce::Graphics&) override;
    void resized() override;

    static juce::Rectangle<float> tubeRect (juce::Rectangle<float> bounds);

private:
    void renderStatic();
    void bakeBase();               // backdrop slice + fixture in one image: one blit per repaint
    juce::Image base;
    float level = 0.0f;
    const juce::Image* backdrop = nullptr;
    float backdropScale = 1.0f;
    juce::Image bloom, fixture;
};
