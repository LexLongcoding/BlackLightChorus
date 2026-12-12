#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// The UV fixture across the top: an aluminium bracket holding a black-light tube.
// Its brightness follows how much effect is applied (MIX and the transport / tape amounts),
// and it shimmers a little with the live transport.
class BlackLightBar : public juce::Component
{
public:
    BlackLightBar();
    void setLevel (float brightness);       // 0..1
    float getLevel() const { return level; }
    void paint (juce::Graphics&) override;
    void resized() override;

    static juce::Rectangle<float> tubeRect (juce::Rectangle<float> bounds);

private:
    void renderStatic();
    float level = 0.0f;
    juce::Image bloom, fixture;
};
