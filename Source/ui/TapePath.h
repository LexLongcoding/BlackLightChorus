#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// A side view of the transport: supply reel, record head, the playback heads at their
// real spacing, capstan + pinch roller, take-up reel. The tape moves and shakes with the
// same wow / flutter the audio hears. Repaints only its own small area.
class TapePath : public juce::Component
{
public:
    struct State
    {
        int heads = 3;
        float spacingMs = 6.0f;
        float transportMs = 0.0f;   // live transport offset
        float flutterRate = 7.5f;
        float flutter = 0.25f;
        float wow = 0.35f;
        float uv = 0.5f;
    };

    void update (const State&, float dtSeconds);
    void paint (juce::Graphics&) override;
    void resized() override { staticKey = -1; }

private:
    State st;
    float tapePos = 0.0f, reelAngle = 0.0f, capAngle = 0.0f, lastTransport = 0.0f, speedDev = 0.0f;
    juce::Image still;           // housing, labels, heads: redrawn only when heads / spacing / UV change
    int staticKey = -1;
    void renderStill();
};
