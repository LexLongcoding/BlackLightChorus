# Black Light Chorus

A tape chorus (VST3 + Standalone, JUCE) built from a slightly unstable multi-head tape machine instead of an LFO.
A black-light tube across the top of the window glows brighter the more effect you apply, and the glow-in-the-dark
knobs and lettering are drawn in UV-reactive paint that lights up with it.

![Black Light Chorus](docs/editor.png)

**[Download](https://github.com/LexLongcoding/BlackLightChorus/releases/latest)** (Windows, macOS, Linux) ·
**[User manual (PDF)](docs/BlackLightChorus-User-Manual.pdf)**

## The sound

Your audio is recorded onto a virtual stereo tape and read back by **up to four playback heads** that all ride on
**one mechanical transport**. A speed wobble reaches the first head, then the next a moment later, so the voices
move together but never in step, the way copies from one machine do. That makes it mechanical and imperfect, not
another even, glassy Juno-style sweep.

- **Wow**: an eccentric reel, not a sine. Its rate wanders by about ±12% as the tape winds on.
- **Flutter**: a slightly bent capstan (1st-3rd harmonics) plus a pinch roller at a non-integer ratio, so the pattern
  never repeats, plus *scrape flutter* (a tiny band of noise from the tape guides).
- **Drift**: the motor servo hunting, plus each head's own guide jitter.
- **Splice**: an optional tape-loop splice that jolts the pitch and dips the level every ~2.9 s, head after head.
- **Head spacing**: real timing offsets between heads (0.5-20 ms apart), and the transport reaches each head later.
- **Head wear**: each head has its own gap loss, head bump and low cut; Head Wear sets how mismatched they are.
- **Tape saturation**: pre-emphasis, asymmetric soft clip (even harmonics), de-emphasis, gentle compression and
  self-erasure on loud passages. Only the tape path is driven; the dry stays clean.
- **Crosstalk** between the two tape tracks, and **stereo instability**: tape skew delays the transport on one side and
  slides the tracks against each other under each head.

It is not a degradation effect: no hiss, no dropouts, no head-switching noise. Silence in, silence out.

## Controls

| Section | Controls |
|---|---|
| Transport | **Wow**, **Wow Rate** (0.1-3 Hz), **Flutter**, **Flutter Rate** (2-20 Hz), **Drift**, **Splice** |
| Heads | **Heads** (1-4), **Spacing** (0.5-20 ms), **Head Wear** |
| Tape | **Saturation**, **Crosstalk**, **Stereo** |
| Output | **Mix** (constant-power dry/wet), **Output** (-18 to +6 dB), and the **UV** readout |

The live transport display shows the tape running past the record head and the playback heads at their real
spacing, shaking with the same wow and flutter you hear. Double-click a knob to reset it; the window is resizable.

**Presets**: BLACK LIGHT, DUPLICATOR ROOM, THREE HEAD SHIMMER, SEASICK REEL, WORN CAPSTAN, SPLICE LOOP, HOT MASTER COPY,
SUBTLE DOUBLER, FOUR HEAD SMEAR, BROKEN TRANSPORT.

## Installing

Download the zip for your system from [Releases](https://github.com/LexLongcoding/BlackLightChorus/releases/latest) and copy
`Black Light Chorus.vst3` to your VST3 folder:

- **Windows**: `C:\Program Files\Common Files\VST3\`
- **macOS**: `~/Library/Audio/Plug-Ins/VST3/`
- **Linux**: `~/.vst3/`

The macOS build is not notarised: if macOS refuses to load it, run
`xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Black Light Chorus.vst3"`.

## Building

CMake 3.22+ and a C++17 compiler (Visual Studio 2022, Xcode, GCC/Clang). JUCE 8.0.9 downloads automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

The plugin ends up in `build/BlackLightChorus_artefacts/Release/VST3/Black Light Chorus.vst3`.
To use a JUCE checkout you already have: `cmake -B build -DJUCE_DIR=/path/to/JUCE`.

Linux packages (Debian/Ubuntu): `libasound2-dev libfreetype-dev libfontconfig1-dev libx11-dev libxcomposite-dev
libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libgl1-mesa-dev`

**No compiler?** The workflow in `.github/workflows/build.yml` builds Windows, macOS (universal) and Linux on every
push; pushing a tag like `v1.0.0` publishes a release.

### Tests
```bash
# DSP only, no JUCE: stability, clicks, levels, pitch wobble, saturation, CPU; renders WAVs
g++ -O2 -std=c++17 -I Source tests/dsp_test.cpp -o dsp_test && mkdir -p out && ./dsp_test out

# plugin: parameters, presets, state, glow, and the editor screenshots in docs/images
cmake -B build -DBLC_BUILD_TESTS=ON && cmake --build build --target BlackLightChorusTests
./build/BlackLightChorusTests_artefacts/Release/BlackLightChorusTests docs/images
```

## Source map

| File | What it does |
|---|---|
| `Source/dsp/TapeChorusEngine.h` | The whole DSP: transport, record chain, tape, heads, crosstalk, mix (header-only, no JUCE) |
| `Source/Parameters.h` / `Presets.h` | Parameter layout and factory presets |
| `Source/PluginProcessor.*` | Parameters to engine, programs, state, the glow amount and live values for the UI |
| `Source/PluginEditor.*` | 1000x660 canvas scaled to the window; draws its still parts once |
| `Source/ui/BlackLightBar.*` | The UV fixture and tube |
| `Source/ui/UvKnob.*` | Glow-in-the-dark scalloped knob cap with UV scale dots |
| `Source/ui/TapePath.*` | Live transport display |
| `Source/ui/Theme.*` | Colours, fonts, UV-reactive paint helpers, LookAndFeel |
| `docs/manual/make_manual.py` | Builds the PDF manual (`pip install reportlab pillow`) |

## License

AGPL-3.0-or-later (see `LICENSE`), because it is built with JUCE under the AGPLv3. See `THIRD-PARTY-NOTICES.md`.
VST is a registered trademark of Steinberg Media Technologies GmbH.
