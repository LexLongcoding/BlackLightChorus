#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace ids
{
inline constexpr const char* wow         = "wow";
inline constexpr const char* wowRate     = "wow_rate";
inline constexpr const char* flutter     = "flutter";
inline constexpr const char* flutterRate = "flutter_rate";
inline constexpr const char* drift       = "drift";
inline constexpr const char* splice      = "splice";
inline constexpr const char* heads       = "heads";
inline constexpr const char* spacing     = "spacing";
inline constexpr const char* wear        = "wear";
inline constexpr const char* saturation  = "saturation";
inline constexpr const char* crosstalk   = "crosstalk";
inline constexpr const char* stereo      = "stereo";
inline constexpr const char* mix         = "mix";
inline constexpr const char* output      = "output";
}

namespace params
{
using namespace juce;

inline NormalisableRange<float> skewed (float lo, float hi, float centre)
{
    NormalisableRange<float> r (lo, hi);
    r.setSkewForCentre (centre);
    return r;
}

inline std::unique_ptr<AudioParameterFloat> percent (const char* id, const char* name, float def)
{
    return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 100.0f, 0.1f), def,
        AudioParameterFloatAttributes().withLabel ("%")
            .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " %"; }));
}

inline std::unique_ptr<AudioParameterFloat> hz (const char* id, const char* name, float lo, float hi, float centre, float def)
{
    return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, skewed (lo, hi, centre), def,
        AudioParameterFloatAttributes().withLabel ("Hz")
            .withStringFromValueFunction ([] (float v, int) { return String (v, v < 1.0f ? 2 : (v < 10.0f ? 2 : 1)) + " Hz"; }));
}

inline AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    // TRANSPORT
    l.add (percent (ids::wow, "Wow", 35.0f));
    l.add (hz (ids::wowRate, "Wow Rate", 0.1f, 3.0f, 0.6f, 0.55f));
    l.add (percent (ids::flutter, "Flutter", 25.0f));
    l.add (hz (ids::flutterRate, "Flutter Rate", 2.0f, 20.0f, 7.0f, 7.5f));
    l.add (percent (ids::drift, "Drift", 20.0f));
    l.add (percent (ids::splice, "Splice", 0.0f));
    // HEADS
    l.add (std::make_unique<AudioParameterInt> (ParameterID { ids::heads, 1 }, "Heads", 1, 4, 3));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::spacing, 1 }, "Head Spacing", skewed (0.5f, 20.0f, 5.0f), 6.0f,
        AudioParameterFloatAttributes().withLabel ("ms")
            .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " ms"; })));
    l.add (percent (ids::wear, "Head Wear", 30.0f));
    // TAPE
    l.add (percent (ids::saturation, "Saturation", 25.0f));
    l.add (percent (ids::crosstalk, "Crosstalk", 15.0f));
    l.add (percent (ids::stereo, "Stereo Instability", 45.0f));
    // OUTPUT
    l.add (percent (ids::mix, "Mix", 50.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::output, 1 }, "Output", NormalisableRange<float> (-18.0f, 6.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")
            .withStringFromValueFunction ([] (float v, int) { return (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; })));
    return l;
}
} // namespace params
