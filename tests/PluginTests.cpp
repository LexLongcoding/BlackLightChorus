// Plugin-level tests: parameters, presets, state, processing, and editor screenshots.
// Usage: BlackLightChorusTests [output-dir]
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    std::printf ("[%s] %s\n", ok ? " OK " : "FAIL", what.toRawUTF8());
    if (! ok) ++failures;
}

static void savePng (const juce::Image& img, const juce::File& f)
{
    f.deleteFile();
    if (auto os = f.createOutputStream())
    {
        juce::PNGImageFormat png;
        png.writeImageToStream (img, *os);
    }
}

static void feed (BlackLightChorusProcessor& p, int blocks)
{
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    static double ph = 0;
    for (int b = 0; b < blocks; ++b)
    {
        for (int i = 0; i < 512; ++i)
        {
            const float s = 0.25f * (float) (std::sin (ph) + 0.5 * std::sin (ph * 1.26) + 0.4 * std::sin (ph * 1.5));
            ph += juce::MathConstants<double>::twoPi * 220.0 / 48000.0;
            buf.setSample (0, i, s); buf.setSample (1, i, s);
        }
        p.processBlock (buf, midi);
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File dir = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]) : juce::File::getCurrentWorkingDirectory();
    dir.createDirectory();

    BlackLightChorusProcessor proc;
    proc.setPlayConfigDetails (2, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);

    check (proc.getParameters().size() == 14, "14 parameters");
    check (proc.getNumPrograms() == (int) factoryPresets().size(), "programs match factory presets");

    // every preset id must exist
    bool idsOk = true;
    for (auto& pr : factoryPresets())
        for (auto& [id, v] : pr.values)
            if (proc.apvts.getParameter (id) == nullptr) { idsOk = false; std::printf ("  unknown id %s in %s\n", id, pr.name); }
    check (idsOk, "preset parameter ids are valid");

    // processing every preset stays finite
    bool finite = true;
    for (int i = 0; i < proc.getNumPrograms(); ++i)
    {
        proc.setCurrentProgram (i);
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        for (int b = 0; b < 100; ++b)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int s = 0; s < 512; ++s) buf.setSample (ch, s, 0.5f * std::sin ((float) (b * 512 + s) * 0.05f));
            proc.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                for (int s = 0; s < 512; ++s) if (! std::isfinite (buf.getSample (ch, s)) || std::abs (buf.getSample (ch, s)) > 4.0f) finite = false;
        }
    }
    check (finite, "all presets produce finite, bounded audio");

    // state round trip
    proc.setCurrentProgram (5);
    proc.apvts.getParameter ("wow")->setValueNotifyingHost (0.123f);
    juce::MemoryBlock mb;
    proc.getStateInformation (mb);
    BlackLightChorusProcessor proc2;
    proc2.setStateInformation (mb.getData(), (int) mb.getSize());
    check (std::abs (proc2.apvts.getParameter ("wow")->getValue() - 0.123f) < 1e-4f && proc2.getCurrentProgram() == 5, "state round trip");

    // glow follows the amount of effect
    proc.setCurrentProgram (0);
    proc.apvts.getParameter ("mix")->setValueNotifyingHost (0.0f);
    const float g0 = proc.settingsGlow();
    proc.apvts.getParameter ("mix")->setValueNotifyingHost (0.5f);
    const float g1 = proc.settingsGlow();
    proc.setCurrentProgram (9);
    const float g2 = proc.settingsGlow();
    std::printf ("       glow: mix 0 -> %.2f, default -> %.2f, BROKEN TRANSPORT -> %.2f\n", g0, g1, g2);
    check (g0 == 0.0f && g1 > 0.3f && g2 > g1 && g2 <= 1.0f, "black light brightness rises with the effect amount");

    // editor screenshots at three UV levels
    {
        struct Shot { const char* file; int program; float mix; float scale; };
        const Shot shots[] = { { "editor.png", 0, -1, 1.0f }, { "editor@2x.png", 0, -1, 2.0f },
                               { "editor_dim.png", 7, 0.12f, 1.0f }, { "editor_full.png", 9, 1.0f, 1.0f },
                               { "editor_off.png", 0, 0.0f, 1.0f } };
        for (auto& s : shots)
        {
            proc.setCurrentProgram (s.program);
            if (s.mix >= 0.0f) proc.apvts.getParameter ("mix")->setValueNotifyingHost (s.mix);
            std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
            auto* e = dynamic_cast<BlackLightChorusEditor*> (ed.get());
            for (int f = 0; f < 45; ++f) { feed (proc, 3); e->refresh (1.0f / 30.0f); }
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, s.scale);
            savePng (img, dir.getChildFile (s.file));
            std::printf ("       %s: uv %.2f tube %.2f\n", s.file, e->currentUv(), e->currentTube());
            check (dir.getChildFile (s.file).existsAsFile(), juce::String ("screenshot ") + s.file);
        }
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
