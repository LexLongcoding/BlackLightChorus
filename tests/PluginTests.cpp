// Plugin-level tests: parameters, presets, state, processing, and editor screenshots.
// Usage: BlackLightChorusTests [output-dir]
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"
#include <thread>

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
            e->animateWhenHidden = true;
            for (int f = 0; f < 45; ++f) { feed (proc, 3); e->refresh (1.0f / 30.0f); }
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, s.scale);
            savePng (img, dir.getChildFile (s.file));
            std::printf ("       %s: uv %.2f tube %.2f\n", s.file, e->currentUv(), e->currentTube());
            check (dir.getChildFile (s.file).existsAsFile(), juce::String ("screenshot ") + s.file);
        }
    }

    // paint cost: what one timer tick repaints (tube + transport display), and the whole window
    {
        proc.setCurrentProgram (0);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto* e = dynamic_cast<BlackLightChorusEditor*> (ed.get());
        e->animateWhenHidden = true;
        for (float scale : { 1.0f, 2.0f })
        {
            double full = 0, tick = 0, bg = 0; const int frames = 40;
            float lastTube = -1.0f; int tubeRepaints = 0;
            for (int f = 0; f < frames + 5; ++f)
            {
                feed (proc, 3); e->refresh (1.0f / 30.0f);
                auto t0 = juce::Time::getMillisecondCounterHiRes();
                auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
                const double tf = juce::Time::getMillisecondCounterHiRes() - t0;
                t0 = juce::Time::getMillisecondCounterHiRes();
                const float before = e->currentTube();
                (void) before;
                auto part = ed->createComponentSnapshot ({ 24, 176, 952, 88 }, true, scale);   // repainted every tick
                if (e->currentTube() != lastTube) { auto bar = ed->createComponentSnapshot ({ 0, 0, 1000, 172 }, true, scale); ++tubeRepaints; }
                lastTube = e->currentTube();
                const double tt = juce::Time::getMillisecondCounterHiRes() - t0;
                if (f >= 5) { full += tf; tick += tt; }
            }
            auto t0 = juce::Time::getMillisecondCounterHiRes();
            ed->setSize (1000, 660); ed->resized();
            bg = juce::Time::getMillisecondCounterHiRes() - t0;
            std::printf ("       paint %.0fx: tick %.1f ms, whole window %.1f ms, background re-render %.1f ms, tube repainted in %d of %d ticks\n",
                         scale, tick / frames, full / frames, bg, tubeRepaints, frames + 5);
            for (auto [nm, r] : { std::pair<const char*, juce::Rectangle<int>> { "tube", { 0, 0, 1000, 172 } }, { "transport", { 24, 176, 952, 88 } } })
            {
                auto t1 = juce::Time::getMillisecondCounterHiRes();
                for (int i = 0; i < 20; ++i) auto part = ed->createComponentSnapshot (r, true, scale);
                std::printf ("         %s %.1f ms\n", nm, (juce::Time::getMillisecondCounterHiRes() - t1) / 20.0);
            }
            if (scale == 1.0f)
                check (tick / frames < 4.0, "a timer tick's repaint is cheap (" + juce::String (tick / frames, 1) + " ms, frame budget 33 ms)");
            else
                check (tick / frames < 6.0, "a timer tick's repaint at 2x is cheap (" + juce::String (tick / frames, 1) + " ms)");
        }
    }

    // a 2000 px window (what a 200% HiDPI screen draws): images are rendered at that size, no upscaling
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto* e = dynamic_cast<BlackLightChorusEditor*> (ed.get());
        e->animateWhenHidden = true;
        auto t0 = juce::Time::getMillisecondCounterHiRes();
        ed->setSize (2000, 1320);
        const double resize = juce::Time::getMillisecondCounterHiRes() - t0;
        for (int f = 0; f < 5; ++f) { feed (proc, 3); e->refresh (1.0f / 30.0f); }
        double tube = 0, tp = 0, full = 0;
        for (int i = 0; i < 10; ++i)
        {
            t0 = juce::Time::getMillisecondCounterHiRes();
            auto a = ed->createComponentSnapshot ({ 0, 0, 2000, 344 }, true, 1.0f);
            tube += juce::Time::getMillisecondCounterHiRes() - t0;
            t0 = juce::Time::getMillisecondCounterHiRes();
            auto b = ed->createComponentSnapshot ({ 48, 352, 1904, 176 }, true, 1.0f);
            tp += juce::Time::getMillisecondCounterHiRes() - t0;
            t0 = juce::Time::getMillisecondCounterHiRes();
            auto c = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            full += juce::Time::getMillisecondCounterHiRes() - t0;
        }
        std::printf ("       2000 px window: resize %.1f ms, tube %.1f ms, transport %.1f ms, whole window %.1f ms\n", resize, tube / 10, tp / 10, full / 10);
        check (tp / 10 < 6.0 && tube / 10 < 12.0, "2000 px window: per-tick repaints stay small");
    }

    // shutdown: fonts and images must be released when the last editor closes (not at DLL unload)
    {
        check (theme::assets() == nullptr, "no shared assets alive with no editor open");
        for (int round = 0; round < 3; ++round)
        {
            std::unique_ptr<juce::AudioProcessorEditor> a (proc.createEditor());
            std::unique_ptr<juce::AudioProcessorEditor> b (proc.createEditor());   // two windows share one set
            auto snap = a->createComponentSnapshot (a->getLocalBounds(), true, 1.0f);
            b.reset();
            if (theme::assets() == nullptr) { check (false, "assets kept while one editor is still open"); break; }
        }
        check (theme::assets() == nullptr, "shared fonts and images released when the last editor closes");

        // processor teardown with a preset change still queued from the "audio thread"
        auto p2 = std::make_unique<BlackLightChorusProcessor>();
        std::thread t ([&] { p2->setCurrentProgram (4); });
        t.join();
        p2.reset();
        check (true, "processor deleted with a queued preset change: no crash or hang");
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
