// Offline test for the Black Light Chorus engine (no JUCE).
//   g++ -O2 -std=c++17 -I Source tests/dsp_test.cpp -o dsp_test && ./dsp_test out
// Renders WAVs, checks stability / clicks / levels, measures pitch wobble and CPU.
#include "dsp/TapeChorusEngine.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>

static int failures = 0;
static void check (bool ok, const std::string& what)
{
    std::printf ("[%s] %s\n", ok ? " OK " : "FAIL", what.c_str());
    if (! ok) ++failures;
}

static void writeWav (const std::string& path, const std::vector<float>& l, const std::vector<float>& r, int sr)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (! f) return;
    const uint32_t n = (uint32_t) l.size(), dataBytes = n * 4;
    auto w32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto w16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); w32 (36 + dataBytes); std::fwrite ("WAVEfmt ", 1, 8, f);
    w32 (16); w16 (1); w16 (2); w32 ((uint32_t) sr); w32 ((uint32_t) sr * 4); w16 (4); w16 (16);
    std::fwrite ("data", 1, 4, f); w32 (dataBytes);
    for (uint32_t i = 0; i < n; ++i)
        for (float v : { l[i], r[i] })
        {
            const int16_t s = (int16_t) std::lrint (std::clamp (v, -1.0f, 1.0f) * 32767.0f);
            w16 ((uint16_t) s);
        }
    std::fclose (f);
}

// Test material -------------------------------------------------------------
static std::vector<float> sine (int sr, float secs, float hz, float amp)
{
    std::vector<float> v ((size_t) (sr * secs));
    for (size_t i = 0; i < v.size(); ++i) v[i] = amp * std::sin (blc::kTwoPi * hz * (float) i / (float) sr);
    return v;
}

// a little Rhodes-ish chord progression with soft attacks
static std::vector<float> chords (int sr, float secs)
{
    std::vector<float> v ((size_t) (sr * secs), 0.0f);
    const float prog[4][4] = { { 220.0f, 261.63f, 329.63f, 392.0f }, { 174.61f, 220.0f, 261.63f, 329.63f },
                               { 196.0f, 246.94f, 293.66f, 349.23f }, { 164.81f, 207.65f, 246.94f, 329.63f } };
    const float chordLen = 2.0f;
    for (size_t i = 0; i < v.size(); ++i)
    {
        const float t = (float) i / (float) sr;
        const int c = (int) (t / chordLen) % 4;
        const float tc = std::fmod (t, chordLen);
        const float env = std::min (tc * 40.0f, 1.0f) * std::exp (-tc * 0.9f);
        float s = 0.0f;
        for (float hz : prog[c])
            s += std::sin (blc::kTwoPi * hz * t) + 0.3f * std::sin (blc::kTwoPi * 2.0f * hz * t) + 0.12f * std::sin (blc::kTwoPi * 3.0f * hz * t);
        v[i] = 0.12f * env * s;
    }
    return v;
}

struct Result { std::vector<float> l, r; };

static Result run (const blc::Params& p, const std::vector<float>& inL, const std::vector<float>& inR, int sr, int block = 256)
{
    blc::TapeChorusEngine e;
    e.prepare (sr, block);
    e.setParams (p);
    Result res { inL, inR };
    for (size_t i = 0; i < inL.size(); i += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, inL.size() - i);
        e.process (res.l.data() + i, res.r.data() + i, n);
    }
    return res;
}

static float rms (const std::vector<float>& v, size_t from = 0)
{
    double s = 0; for (size_t i = from; i < v.size(); ++i) s += (double) v[i] * v[i];
    return (float) std::sqrt (s / (double) std::max<size_t> (1, v.size() - from));
}
static bool finite (const std::vector<float>& v) { for (float x : v) if (! std::isfinite (x)) return false; return true; }
static float peak (const std::vector<float>& v) { float m = 0; for (float x : v) m = std::max (m, std::abs (x)); return m; }
static float db (float g) { return 20.0f * std::log10 (std::max (g, 1e-9f)); }

// Instantaneous frequency of a sine via zero-crossing periods -> max deviation in cents
static float pitchWobbleCents (const std::vector<float>& v, int sr, float hz, size_t from)
{
    std::vector<double> crossings;
    for (size_t i = from + 1; i < v.size(); ++i)
        if (v[i - 1] < 0 && v[i] >= 0) crossings.push_back ((double) (i - 1) + v[i - 1] / (double) (v[i - 1] - v[i]));
    float worst = 0;
    for (size_t k = 4; k < crossings.size(); ++k)
    {
        const double f = 4.0 * sr / (crossings[k] - crossings[k - 4]);
        worst = std::max (worst, (float) std::abs (1200.0 * std::log2 (f / hz)));
    }
    return worst;
}

// Largest second difference (click detector) after a warm-up, relative to the signal
static float maxJerk (const std::vector<float>& v, size_t from)
{
    float m = 0;
    for (size_t i = from + 2; i < v.size(); ++i) m = std::max (m, std::abs (v[i] - 2 * v[i - 1] + v[i - 2]));
    return m;
}

static float correlation (const std::vector<float>& a, const std::vector<float>& b, size_t from)
{
    double ab = 0, aa = 0, bb = 0;
    for (size_t i = from; i < a.size(); ++i) { ab += a[i] * b[i]; aa += a[i] * a[i]; bb += b[i] * b[i]; }
    return (float) (ab / std::sqrt (aa * bb + 1e-20));
}

int main (int argc, char** argv)
{
    const std::string out = argc > 1 ? argv[1] : ".";
    const int sr = 48000;

    blc::Params def;
    const auto music = chords (sr, 8.0f);
    const auto tone  = sine (sr, 6.0f, 1000.0f, 0.3f);
    const size_t warm = (size_t) sr / 2;

    // 1. default settings on music --------------------------------------------
    {
        auto r = run (def, music, music, sr);
        check (finite (r.l) && finite (r.r), "default: output is finite");
        const float lvl = db (rms (r.l, warm)) - db (rms (music, warm));
        std::printf ("       level vs input %.2f dB (dry %.1f dBFS), peak %.3f\n", lvl, db (rms (music, warm)), peak (r.l));
        check (std::abs (lvl) < 2.5f, "default: output level within 2.5 dB of input");
        const float c = correlation (r.l, r.r, warm);
        std::printf ("       L/R correlation (mono in) %.3f\n", c);
        check (c < 0.98f && c > 0.3f, "default: mono input gets stereo width but stays mono-compatible");
        writeWav (out + "/default_chords.wav", r.l, r.r, sr);
    }

    // 2. bypass-equivalent: mix 0 is the dry signal ------------------------------
    {
        blc::Params p = def; p.mix = 0.0f;
        auto r = run (p, music, music, sr);
        float err = 0; for (size_t i = 0; i < music.size(); ++i) err = std::max (err, std::abs (r.l[i] - music[i]));
        check (err < 1e-6f, "mix 0: output equals input");
    }

    // 3. pitch wobble on a 1 kHz tone, wet only, one head -------------------------
    {
        struct Case { const char* name; float wow, flutter, drift; float minC, maxC; };
        const Case cases[] = {
            { "transport off", 0.0f, 0.0f, 0.0f, 0.0f, 1.0f },
            { "wow 35 %",      0.35f, 0.0f, 0.0f, 1.0f, 25.0f },
            { "flutter 25 %",  0.0f, 0.25f, 0.0f, 0.5f, 25.0f },
            { "all max",       1.0f, 1.0f, 1.0f, 15.0f, 120.0f },
        };
        for (auto& c : cases)
        {
            blc::Params p = def; p.mix = 1.0f; p.heads = 1; p.stereo = 0; p.saturation = 0; p.wear = 0; p.crosstalk = 0;
            p.wow = c.wow; p.flutter = c.flutter; p.drift = c.drift;
            auto r = run (p, tone, tone, sr);
            const float cents = pitchWobbleCents (r.l, sr, 1000.0f, warm);
            std::printf ("       %-14s max pitch deviation %.2f cents\n", c.name, cents);
            check (cents >= c.minC && cents <= c.maxC, std::string ("pitch: ") + c.name + " in expected range");
        }
    }

    // 4. saturation: harmonics and compression ------------------------------------
    {
        blc::Params p = def; p.mix = 1.0f; p.heads = 1; p.wow = p.flutter = p.drift = 0; p.stereo = 0; p.wear = 0; p.crosstalk = 0;
        const auto loud = sine (sr, 2.0f, 200.0f, 0.7f);
        p.saturation = 0.0f; auto a = run (p, loud, loud, sr);
        p.saturation = 1.0f; auto b = run (p, loud, loud, sr);
        const float lvlA = db (rms (a.l, warm)), lvlB = db (rms (b.l, warm));
        std::printf ("       200 Hz at -3 dBFS: clean %.2f dB, saturated %.2f dB\n", lvlA, lvlB);
        check (lvlB < lvlA && lvlB > lvlA - 6.0f, "saturation: compresses loud peaks gently");
        // 2nd harmonic via correlation with 400 Hz
        double s2 = 0, c2 = 0;
        for (size_t i = warm; i < b.l.size(); ++i) { const double ph = blc::kTwoPi * 400.0 * (double) i / sr; s2 += b.l[i] * std::sin (ph); c2 += b.l[i] * std::cos (ph); }
        const float h2 = (float) (2.0 * std::sqrt (s2 * s2 + c2 * c2) / (double) (b.l.size() - warm));
        std::printf ("       2nd harmonic %.1f dB below fundamental\n", db (h2) - db (rms (b.l, warm) * 1.414f));
        check (db (h2) - db (rms (b.l, warm) * 1.414f) > -60.0f, "saturation: asymmetric bias adds even harmonics");
    }

    // 5. clicks: sweep heads 1..4, spacing jumps, splice on, at the worst settings ----
    {
        blc::TapeChorusEngine e; e.prepare (sr, 128);
        blc::Params p = def;
        auto in = sine (sr, 8.0f, 330.0f, 0.4f);
        std::vector<float> l = in, r = in;
        float worstJump = 0; size_t n0 = 0;
        for (size_t i = 0; i < in.size(); i += 128)
        {
            const float t = (float) i / sr;
            p.heads = 1 + ((int) (t * 2.0f) % 4);
            p.spacingMs = ((int) (t * 1.5f) % 2) ? 18.0f : 1.0f;
            p.splice = t > 4.0f ? 1.0f : 0.0f;
            p.mix = 1.0f;
            e.setParams (p);
            const int n = (int) std::min<size_t> (128, in.size() - i);
            e.process (l.data() + i, r.data() + i, n);
        }
        (void) n0;
        worstJump = maxJerk (l, warm);
        const float ref = maxJerk (in, 0) * 6.0f;   // allow some pitch-modulation headroom
        std::printf ("       worst 2nd difference %.4f (clean sine %.4f)\n", worstJump, maxJerk (in, 0));
        check (finite (l) && worstJump < ref + 0.02f, "no clicks when heads / spacing / splice change");
        writeWav (out + "/param_sweep.wav", l, r, sr);
    }

    // 6. stress: random parameters, huge input, silence, sample rates -----------------
    {
        bool ok = true;
        for (int rate : { 22050, 44100, 96000, 192000 })
        {
            blc::TapeChorusEngine e; e.prepare (rate, 512);
            blc::Rng rng (rate);
            std::vector<float> l (512), r (512);
            for (int b = 0; b < rate / 512 * 4; ++b)
            {
                blc::Params p;
                p.wow = rng.unipolar(); p.wowRate = 0.1f + 2.9f * rng.unipolar();
                p.flutter = rng.unipolar(); p.flutterRate = 2.0f + 18.0f * rng.unipolar();
                p.drift = rng.unipolar(); p.splice = rng.unipolar(); p.heads = 1 + (int) (rng.unipolar() * 3.99f);
                p.spacingMs = 0.5f + 19.5f * rng.unipolar(); p.wear = rng.unipolar(); p.saturation = rng.unipolar();
                p.crosstalk = rng.unipolar(); p.stereo = rng.unipolar(); p.mix = rng.unipolar(); p.outputDb = -18.0f + 24.0f * rng.unipolar();
                e.setParams (p);
                for (int i = 0; i < 512; ++i) { l[(size_t) i] = (b % 7 == 0) ? 0.0f : 8.0f * rng.bipolar(); r[(size_t) i] = 8.0f * rng.bipolar(); }
                e.process (l.data(), r.data(), 512);
                for (int i = 0; i < 512; ++i) if (! std::isfinite (l[(size_t) i]) || std::abs (l[(size_t) i]) > 200.0f) ok = false;
            }
        }
        check (ok, "stress: random settings, +18 dB noise, 22-192 kHz stay finite and bounded");

        blc::TapeChorusEngine e; e.prepare (48000, 64);
        std::vector<float> z (48000, 0.0f), z2 = z;
        blc::Params p; p.wow = p.flutter = p.drift = p.splice = p.saturation = 1.0f;
        e.setParams (p);
        for (size_t i = 0; i < z.size(); i += 64) e.process (z.data() + i, z2.data() + i, 64);
        check (peak (z) == 0.0f, "silence in -> silence out (no hiss: this is not a degradation plugin)");
    }

    // 7. heads count keeps the level steady ------------------------------------------
    {
        float lv[5];
        for (int h = 1; h <= 4; ++h)
        {
            blc::Params p = def; p.mix = 1.0f; p.heads = h;
            auto r = run (p, music, music, sr);
            lv[h] = db (rms (r.l, warm));
            std::printf ("       heads %d wet level %.2f dB\n", h, lv[h]);
        }
        check (std::abs (lv[4] - lv[1]) < 3.0f, "wet level stays within 3 dB from 1 to 4 heads");
    }

    // 8. renders for listening ----------------------------------------------------------
    {
        struct R { const char* file; blc::Params p; };
        blc::Params a = def;
        blc::Params b = def; b.heads = 4; b.spacingMs = 11; b.wear = 0.7f; b.drift = 0.5f; b.stereo = 0.8f;
        blc::Params c = def; c.wow = 0.8f; c.wowRate = 0.3f; c.flutter = 0.6f; c.splice = 0.7f; c.saturation = 0.6f; c.mix = 0.6f;
        blc::Params d = def; d.heads = 2; d.spacingMs = 2.5f; d.wow = 0.15f; d.flutter = 0.1f; d.drift = 0.1f; d.stereo = 0.3f;
        for (auto& x : { R { "preset_default.wav", a }, R { "four_heads_worn.wav", b }, R { "broken_transport.wav", c }, R { "subtle_doubler.wav", d } })
        {
            auto r = run (x.p, music, music, sr);
            writeWav (out + "/" + x.file, r.l, r.r, sr);
        }
        writeWav (out + "/dry_chords.wav", music, music, sr);
    }

    // 9. CPU --------------------------------------------------------------------------------
    {
        blc::Params p = def; p.heads = 4;
        blc::TapeChorusEngine e; e.prepare (48000, 512);
        e.setParams (p);
        std::vector<float> l = music, r = music;
        const auto t0 = std::chrono::steady_clock::now();
        for (int rep = 0; rep < 4; ++rep)
            for (size_t i = 0; i + 512 <= l.size(); i += 512) e.process (l.data() + i, r.data() + i, 512);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        const double audio = 4.0 * (double) l.size() / 48000.0;
        std::printf ("       4 heads stereo @48k: %.0fx realtime on one core\n", audio / secs);
        check (audio / secs > 20.0, "CPU: more than 20x realtime (4 heads, stereo)");
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
