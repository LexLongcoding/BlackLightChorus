#pragma once
#include <initializer_list>
#include <utility>
#include <vector>

// Factory presets. Each one starts from the defaults and changes only what is listed.
// Values are in parameter units (percent, Hz, ms, dB, heads).
struct FactoryPreset
{
    const char* name;
    const char* description;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> list = {
        { "BLACK LIGHT", "The default: three heads, gentle wow, a touch of flutter and drift.", {} },
        { "DUPLICATOR ROOM", "Two close heads and a hot copy, like a rack of cassette duplicators.",
          { { "heads", 2 }, { "spacing", 3.5f }, { "wow", 25 }, { "flutter", 30 }, { "drift", 15 }, { "wear", 35 },
            { "saturation", 35 }, { "crosstalk", 20 }, { "stereo", 50 }, { "mix", 50 } } },
        { "THREE HEAD SHIMMER", "Wide-spaced heads with lagging wow: a slow, swirling ensemble.",
          { { "heads", 3 }, { "spacing", 9 }, { "wow", 30 }, { "wow_rate", 0.8f }, { "flutter", 20 }, { "drift", 25 },
            { "wear", 45 }, { "saturation", 20 }, { "stereo", 75 }, { "mix", 55 } } },
        { "SEASICK REEL", "A badly warped reel: deep, slow pitch sway.",
          { { "heads", 2 }, { "spacing", 5 }, { "wow", 85 }, { "wow_rate", 0.28f }, { "flutter", 15 }, { "drift", 50 },
            { "stereo", 60 }, { "mix", 60 } } },
        { "WORN CAPSTAN", "A bent capstan shaft: fast, gritty flutter and dull heads.",
          { { "heads", 3 }, { "spacing", 4 }, { "wow", 20 }, { "flutter", 75 }, { "flutter_rate", 11.5f }, { "drift", 30 },
            { "wear", 60 }, { "saturation", 40 }, { "mix", 50 } } },
        { "SPLICE LOOP", "A tape loop with a bumpy splice every few seconds.",
          { { "heads", 3 }, { "spacing", 12 }, { "wow", 45 }, { "wow_rate", 0.35f }, { "flutter", 30 }, { "splice", 70 },
            { "wear", 50 }, { "stereo", 55 }, { "mix", 55 } } },
        { "HOT MASTER COPY", "Driven hard into the tape: thick, compressed and warm.",
          { { "heads", 2 }, { "spacing", 2 }, { "wow", 20 }, { "flutter", 20 }, { "wear", 25 }, { "saturation", 80 },
            { "crosstalk", 35 }, { "mix", 45 } } },
        { "SUBTLE DOUBLER", "Barely moving: thickens vocals and guitars without obvious wobble.",
          { { "heads", 2 }, { "spacing", 2.5f }, { "wow", 15 }, { "flutter", 10 }, { "drift", 10 }, { "stereo", 30 },
            { "saturation", 15 }, { "mix", 35 } } },
        { "FOUR HEAD SMEAR", "All four heads, far apart and mismatched: a wide, smeared wash.",
          { { "heads", 4 }, { "spacing", 14 }, { "wow", 50 }, { "wow_rate", 0.5f }, { "flutter", 35 }, { "drift", 45 },
            { "wear", 70 }, { "stereo", 85 }, { "mix", 60 } } },
        { "BROKEN TRANSPORT", "Everything wrong at once. Use on purpose.",
          { { "heads", 4 }, { "spacing", 7 }, { "wow", 80 }, { "wow_rate", 0.3f }, { "flutter", 60 }, { "flutter_rate", 13 },
            { "drift", 80 }, { "splice", 100 }, { "wear", 80 }, { "saturation", 60 }, { "stereo", 100 }, { "mix", 70 } } },
    };
    return list;
}
