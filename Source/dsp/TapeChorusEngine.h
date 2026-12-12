// Black Light Chorus - tape chorus engine.
// Header-only, no framework dependency (the offline test builds it with plain g++).
//
//   input -> RECORD  (pre-emphasis -> asymmetric tape saturation -> de-emphasis -> self-erasure LP)
//         -> TAPE    (one stereo tape, two tracks, written once)
//         -> TRANSPORT  one capstan/reel model: wow + flutter + drift + scrape + splice
//                       each playback head feels the same transport a moment later (the
//                       disturbance travels along the tape path), plus its own guide jitter
//         -> HEADS   1-4 playback heads at fixed spacing, Hermite-interpolated reads,
//                    each with its own gap loss / head bump / low cut and L/R azimuth error
//         -> crosstalk between tracks -> dry/wet -> output
//
// What makes it different from an LFO chorus: every voice is driven by ONE mechanical
// transport, so voices are correlated but lag each other, flutter is a non-sinusoidal
// capstan + pinch-roller waveform, and the wow rate itself wanders as a reel would.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace blc
{
constexpr int   kMaxHeads   = 4;
constexpr int   kCtrl       = 8;          // control-rate interval in samples
constexpr float kPi         = 3.14159265358979f;
constexpr float kTwoPi      = 6.28318530717959f;

struct Params
{
    float wow          = 0.35f;   // 0..1
    float wowRate      = 0.55f;   // Hz
    float flutter      = 0.25f;   // 0..1
    float flutterRate  = 7.5f;    // Hz (capstan rotation)
    float drift        = 0.20f;   // 0..1
    float splice       = 0.0f;    // 0..1
    int   heads        = 3;       // 1..4
    float spacingMs    = 6.0f;    // gap between heads
    float wear         = 0.30f;   // 0..1, how different / worn the heads are
    float saturation   = 0.25f;   // 0..1
    float crosstalk    = 0.15f;   // 0..1
    float stereo       = 0.45f;   // 0..1, stereo instability
    float mix          = 0.5f;    // 0..1
    float outputDb     = 0.0f;
};

// ---------------------------------------------------------------- small helpers
struct Rng
{
    uint32_t s = 0x9E3779B9u;
    explicit Rng (uint32_t seed = 1) : s (seed * 2654435761u + 0x6D2B79F5u) {}
    float bipolar() { s = s * 1664525u + 1013904223u; return (float) (int32_t) s * (1.0f / 2147483648.0f); }
    float unipolar() { return 0.5f * (bipolar() + 1.0f); }
};

// Bounded smooth random: new target every 1/rate seconds, cosine-interpolated. Output -1..1.
struct SmoothRandom
{
    Rng rng;
    float a = 0, b = 0, phase = 0;
    explicit SmoothRandom (uint32_t seed = 1) : rng (seed) { a = rng.bipolar(); b = rng.bipolar(); }
    float tick (float inc) // inc = rate / tickRate
    {
        phase += inc;
        while (phase >= 1.0f) { phase -= 1.0f; a = b; b = rng.bipolar(); }
        const float t = 0.5f - 0.5f * std::cos (kPi * phase);
        return a + (b - a) * t;
    }
};

struct OnePole
{
    float a = 1, z = 0;
    void setHz (float hz, float sr) { a = 1.0f - std::exp (-kTwoPi * std::min (hz, 0.45f * sr) / sr); }
    float lp (float x) { z += a * (x - z); return z; }
    void reset (float v = 0) { z = v; }
};

// Cytomic TPT state-variable filter
struct Svf
{
    float a1 = 0, a2 = 0, a3 = 0, k = 1, ic1 = 0, ic2 = 0;
    void set (float fc, float q, float sr)
    {
        fc = std::clamp (fc, 10.0f, 0.47f * sr);
        const float g = std::tan (kPi * fc / sr);
        k  = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    inline void tick (float v0, float& lp, float& bp)
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2; bp = v1;
    }
    float lowpass (float x) { float l, b; tick (x, l, b); return l; }
    void reset() { ic1 = ic2 = 0; }
};

inline float hermite (const float* buf, int mask, int i, float f)
{
    const float xm1 = buf[(i - 1) & mask], x0 = buf[i & mask], x1 = buf[(i + 1) & mask], x2 = buf[(i + 2) & mask];
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
}

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }

// ---------------------------------------------------------------- transport
// One capstan / reel system. Produces a delay offset (seconds; + = tape behind)
// and a head-contact factor (1 = full contact, < 1 while a splice passes).
class Transport
{
public:
    void prepare (float sampleRate)
    {
        ctrlRate = sampleRate / (float) kCtrl;
        scrapeBp.set (95.0f, 0.8f, ctrlRate);
        reset();
    }
    void reset()
    {
        wowPh = 0.13f; capPh = 0.41f; rollPh = 0.77f;
        spliceClock = 0.35f; spliceEnv = 0; spliceT = 1e3f;
        scrapeBp.reset();
    }

    struct Out { float delay; float contact; };

    Out tick (const Params& p) // once per control interval
    {
        const float dt = 1.0f / ctrlRate;

        // WOW: reel eccentricity. The reel's speed slowly changes as tape winds on, so the
        // rate itself wanders (+-12 %), and the eccentric reel is not a pure sine.
        const float wobbleRate = p.wowRate * (1.0f + 0.12f * wowWander.tick (0.07f * dt));
        wowPh += wobbleRate * dt; wowPh -= std::floor (wowPh);
        const float w  = kTwoPi * wowPh;
        const float wowShape = (std::sin (w) + 0.22f * std::sin (2.0f * w + 0.7f)) / 1.12f;
        const float wowAmt   = std::pow (p.wow, 1.5f) * 0.0040f;            // up to 4 ms

        // FLUTTER: capstan shaft (fundamental + 2nd/3rd harmonic from a slightly bent shaft)
        // plus the pinch roller turning at a non-integer ratio, so the pattern never repeats exactly.
        capPh  += p.flutterRate * dt;           capPh  -= std::floor (capPh);
        rollPh += p.flutterRate * 0.413f * dt;  rollPh -= std::floor (rollPh);
        const float c = kTwoPi * capPh;
        const float capstan = std::sin (c) + 0.45f * std::sin (2.0f * c + 1.1f) + 0.2f * std::sin (3.0f * c + 2.3f);
        const float roller  = std::sin (kTwoPi * rollPh);
        const float flutAm  = 1.0f + 0.3f * flutWander.tick (0.9f * dt);
        const float flutAmt = std::pow (p.flutter, 1.5f) * 0.00022f;        // up to 0.22 ms
        const float flutterV = flutAmt * flutAm * (0.75f * capstan + 0.35f * roller) / 1.35f;

        // SCRAPE: tape rubbing on the guides, a band of noise around 100 Hz. Tiny, but it smears
        // the sidebands so the chorus sounds rough instead of glassy.
        float sl, sb;
        scrapeBp.tick (rng.bipolar(), sl, sb);
        const float scrape = sb * p.flutter * 0.0000035f;

        // DRIFT: the motor servo hunting, slow and random.
        const float driftV = std::pow (p.drift, 1.5f) * 0.0026f * (0.7f * driftA.tick (0.35f * dt) + 0.3f * driftB.tick (0.11f * dt));

        // SPLICE: a tape loop's splice passes the heads about every 2.9 s. A short jolt and a
        // brief loss of head contact.
        float spliceV = 0.0f, contact = 1.0f;
        if (p.splice > 0.0005f)
        {
            spliceClock += dt / 2.9f;
            if (spliceClock >= 1.0f) { spliceClock -= 1.0f + 0.04f * rng.bipolar(); spliceT = 0.0f; }
        }
        if (spliceT < 0.25f)
        {
            // smooth attacks so the jolt bends the pitch instead of clicking
            const float att = 1.0f - std::exp (-spliceT / 0.004f);
            const float env = att * std::exp (-spliceT / 0.045f);
            spliceV = p.splice * 0.0007f * env * (std::sin (kTwoPi * 17.0f * spliceT) + 0.6f);
            contact = 1.0f - p.splice * 0.55f * (1.0f - std::exp (-spliceT / 0.003f)) * std::exp (-spliceT / 0.018f) * 1.6f;
            spliceT += dt;
        }

        lastWow = wowAmt * wowShape;
        return { lastWow + flutterV + scrape + driftV + spliceV, contact };
    }

    float lastWow = 0;

private:
    float ctrlRate = 44100.0f / kCtrl;
    float wowPh = 0, capPh = 0, rollPh = 0;
    float spliceClock = 0, spliceEnv = 0, spliceT = 1e3f;
    SmoothRandom wowWander { 11 }, flutWander { 23 }, driftA { 37 }, driftB { 41 };
    Svf scrapeBp;
    Rng rng { 99 };
};

// ---------------------------------------------------------------- engine
class TapeChorusEngine
{
public:
    void prepare (double sampleRate, int /*maxBlock*/)
    {
        sr = (float) sampleRate;
        ctrlRate = sr / (float) kCtrl;

        int len = 1;
        while (len < (int) (sr * 0.25f)) len <<= 1;   // 250 ms of tape
        mask = len - 1;
        for (auto& t : tape) t.assign ((size_t) len, 0.0f);

        int hl = 1;
        while (hl < (int) (ctrlRate * 3.0f) + 8) hl <<= 1; // >3 s of transport history
        histMask = hl - 1;
        histDelay.assign ((size_t) hl, 0.0f);
        histContact.assign ((size_t) hl, 1.0f);

        transport.prepare (sr);
        for (int ch = 0; ch < 2; ++ch)
        {
            preLp[ch].setHz (2200.0f, sr);
            ctLp[ch].setHz (2400.0f, sr);
            envAtt[ch] = 1.0f - std::exp (-1.0f / (0.004f * sr));
            envRel[ch] = 1.0f - std::exp (-1.0f / (0.090f * sr));
        }
        reset();
        first = true;
    }

    void reset()
    {
        for (auto& t : tape) std::fill (t.begin(), t.end(), 0.0f);
        std::fill (histDelay.begin(), histDelay.end(), 0.0f);
        std::fill (histContact.begin(), histContact.end(), 1.0f);
        writePos = 0; histPos = 0; ctrlCount = 0;
        transport.reset();
        for (auto& h : heads) h = HeadState{};
        for (int ch = 0; ch < 2; ++ch) { preLp[ch].reset(); ctLp[ch].reset(); env[ch] = 0; erase[ch].reset(); }
        lastTone = -1;
        meterDiff = meterDry = 0;
    }

    void setParams (const Params& p) { target = p; }

    // Info for the UI (written on the audio thread, read by the UI through the processor).
    float lastTransport() const { return histDelay.empty() ? 0.0f : histDelay[(size_t) histPos]; }
    float headDelayMs (int h) const { return heads[(size_t) h].curDelay[0] * 1000.0f / sr; }
    float meterDiffRms() const { return std::sqrt (meterDiff); }
    float meterDryRms()  const { return std::sqrt (meterDry); }

    void process (float* left, float* right, int numSamples)
    {
        if (first) { cur = target; first = false; for (int i = 0; i < kMaxHeads; ++i) headOn[(size_t) i] = i < target.heads ? 1.0f : 0.0f; }
        float* io[2] = { left, right != nullptr ? right : left };
        const int nCh = right != nullptr ? 2 : 1;

        for (int n = 0; n < numSamples; ++n)
        {
            if (ctrlCount == 0) controlTick();
            ctrlCount = (ctrlCount + 1) % kCtrl;

            // --- record side -------------------------------------------------
            float dry[2], wetOut[2] = { 0, 0 };
            for (int ch = 0; ch < 2; ++ch)
            {
                const float x = io[ch < nCh ? ch : 0][n];
                dry[ch] = x;

                // pre-emphasis: highs hit the tape harder, so they saturate first
                const float lo = preLp[ch].lp (x);
                const float pre = lo + (x - lo) * emph;
                // asymmetric saturation (bias gives even harmonics); unity gain at low level,
                // gentle compression on peaks
                const float y = (std::tanh (drive * pre + bias) - tanhBias) * satNorm;
                // de-emphasis (approximate inverse)
                const float lo2 = deLp[ch].lp (y);
                float rec = lo2 + (y - lo2) * deemph;
                // self-erasure: loud passages lose top end when the tape is driven
                const float a = std::abs (rec);
                env[ch] += (a > env[ch] ? envAtt[ch] : envRel[ch]) * (a - env[ch]);
                rec = erase[ch].lowpass (rec);
                tape[(size_t) ch][(size_t) writePos] = rec;
            }

            // --- playback heads ---------------------------------------------
            const float frac = (float) ctrlCount / (float) kCtrl;
            for (int h = 0; h < kMaxHeads; ++h)
            {
                auto& hs = heads[(size_t) h];
                if (hs.gain < 1.0e-5f && headOn[(size_t) h] == 0.0f) continue;
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float d = hs.prevDelay[ch] + (hs.curDelay[ch] - hs.prevDelay[ch]) * frac;
                    const float rp = (float) writePos - d;
                    const float fl = std::floor (rp);
                    float s = hermite (tape[(size_t) ch].data(), mask, (int) fl, rp - fl);

                    // head response: bump (bell) -> gap loss LP -> low cut
                    float l, b;
                    hs.bump[ch].tick (s, l, b);
                    s += hs.bumpGain * b;
                    s = hs.gap[ch].lowpass (s);
                    hs.lowcut[ch] += hs.lowcutA * (s - hs.lowcut[ch]);
                    s -= hs.lowcut[ch];

                    wetOut[ch] += s * hs.gain * hs.panGain[ch] * hs.contact;
                }
            }

            // --- crosstalk between tracks -----------------------------------
            const float xl = ctLp[0].lp (wetOut[1]);
            const float xr = ctLp[1].lp (wetOut[0]);
            const float wl = (wetOut[0] + crossAmt * xl) * wetNorm;
            const float wr = (wetOut[1] + crossAmt * xr) * wetNorm;

            // constant-power dry/wet: the wet voices are decorrelated from the dry, so this keeps
            // the level steady across the whole MIX range
            const float og = outS;
            const float ol  = (dry[0] * dryG + wl * wetG) * og;
            const float orr = (dry[1] * dryG + wr * wetG) * og;

            // meter: how much the effect changes the signal
            const float diff = 0.5f * ((ol - dry[0] * og) + (orr - dry[1] * og));
            meterDiff += meterA * (diff * diff - meterDiff);
            const float dm = 0.5f * (dry[0] + dry[1]);
            meterDry += meterA * (dm * dm - meterDry);

            io[0][n] = ol;
            if (nCh > 1) io[1][n] = orr;

            writePos = (writePos + 1) & mask;
        }
    }

private:
    struct HeadState
    {
        float prevDelay[2] { 0, 0 }, curDelay[2] { 0, 0 };
        float baseSmooth = -1.0f, baseSmooth1 = -1.0f;
        float gain = 0, panGain[2] { 1, 1 }, contact = 1;
        float bumpGain = 0, lowcutA = 0.001f, lowcut[2] { 0, 0 };
        Svf bump[2], gap[2];
        SmoothRandom jitter[2] { SmoothRandom (0), SmoothRandom (0) };
        SmoothRandom azimuth[2] { SmoothRandom (0), SmoothRandom (0) };
        SmoothRandom level { 0 };
        bool seeded = false;
    };

    // Each head has a fixed personality (like real heads from different batches).
    struct HeadPersonality { float gapC, bumpHz, bumpDb, lowcutHz, q, gainTrim, pan, az; };
    static constexpr HeadPersonality personality[kMaxHeads] = {
        { 0.15f,  92.0f, 2.0f, 28.0f, 0.72f, 1.00f,  0.00f,  1.0f },
        { 0.55f, 118.0f, 1.2f, 40.0f, 0.90f, 0.90f, -0.80f, -0.7f },
        { 0.35f,  76.0f, 2.8f, 34.0f, 0.66f, 0.84f,  0.80f,  0.8f },
        { 0.85f, 135.0f, 1.6f, 48.0f, 1.05f, 0.76f, -0.30f, -1.0f },
    };

    static float smooth (float cur, float tgt, float a) { return cur + a * (tgt - cur); }

    void controlTick()
    {
        // parameter smoothing (~25 ms)
        const float a = 1.0f - std::exp (-1.0f / (0.025f * ctrlRate));
        cur.wow        = smooth (cur.wow, target.wow, a);
        cur.wowRate    = smooth (cur.wowRate, target.wowRate, a);
        cur.flutter    = smooth (cur.flutter, target.flutter, a);
        cur.flutterRate= smooth (cur.flutterRate, target.flutterRate, a);
        cur.drift      = smooth (cur.drift, target.drift, a);
        cur.splice     = smooth (cur.splice, target.splice, a);
        cur.spacingMs  = target.spacingMs;  // heads glide on their own (below)
        cur.wear       = smooth (cur.wear, target.wear, a);
        cur.saturation = smooth (cur.saturation, target.saturation, a);
        cur.crosstalk  = smooth (cur.crosstalk, target.crosstalk, a);
        cur.stereo     = smooth (cur.stereo, target.stereo, a);
        cur.mix        = smooth (cur.mix, target.mix, a);
        cur.outputDb   = smooth (cur.outputDb, target.outputDb, a);
        cur.heads      = target.heads;

        mixS = cur.mix;
        dryG = mixS <= 0.0f ? 1.0f : std::cos (mixS * kPi * 0.5f);
        wetG = mixS <= 0.0f ? 0.0f : std::sin (mixS * kPi * 0.5f);
        outS = dbToGain (cur.outputDb);
        crossAmt = cur.crosstalk * 0.45f;

        // record chain
        const float s = cur.saturation;
        // "drive" is how hard the tape is hit: the clip ceiling falls from ~1.6 (barely touched)
        // to ~0.37 (pinned) as SATURATION goes up; low-level gain stays at unity
        drive    = 0.6f * dbToGain (s * 13.0f);
        bias     = 0.22f * s;
        tanhBias = std::tanh (bias);
        satNorm  = 1.0f / (drive * (1.0f - tanhBias * tanhBias));
        emph     = 1.0f + 1.5f * s;     // up to +8 dB of pre-emphasis
        deemph   = 1.0f / emph;
        for (int ch = 0; ch < 2; ++ch)
        {
            deLp[ch].a = preLp[ch].a;
            const float fc = 19000.0f / (1.0f + 5.0f * s * std::min (env[ch] * 2.0f, 1.5f));
            erase[ch].set (fc, 0.6f, sr);
        }

        // transport, then history (so each head can read it with its own lag)
        const auto t = transport.tick (cur);
        histPos = (histPos + 1) & histMask;
        histDelay[(size_t) histPos]   = t.delay;
        histContact[(size_t) histPos] = t.contact;

        // heads
        const bool toneDirty = std::abs (cur.wear - lastTone) > 0.002f || std::abs (cur.stereo - lastStereoTone) > 0.002f;
        float gsum = 0.0f;
        for (int h = 0; h < kMaxHeads; ++h)
        {
            auto& hs = heads[(size_t) h];
            const auto& pp = personality[h];
            if (! hs.seeded)
            {
                hs.jitter[0]  = SmoothRandom (101u + (uint32_t) h * 7u);
                hs.jitter[1]  = SmoothRandom (211u + (uint32_t) h * 7u);
                hs.azimuth[0] = SmoothRandom (307u + (uint32_t) h * 13u);
                hs.azimuth[1] = SmoothRandom (401u + (uint32_t) h * 13u);
                hs.level      = SmoothRandom (503u + (uint32_t) h * 17u);
                hs.lowcutA    = 1.0f - std::exp (-kTwoPi * pp.lowcutHz / sr);
                hs.seeded = true;
            }

            // head on/off fades (~40 ms), so changing the head count never clicks
            const float on = h < cur.heads ? 1.0f : 0.0f;
            headOn[(size_t) h] = on;
            hs.gain = smooth (hs.gain, on * pp.gainTrim, 1.0f - std::exp (-1.0f / (0.04f * ctrlRate)));
            gsum += hs.gain;

            // nominal position along the tape path. Moving the spacing knob glides the heads
            // (~120 ms), which bends pitch a little, as moving a real head block would.
            const float baseMs = 3.2f + (float) h * cur.spacingMs;
            if (hs.baseSmooth < 0.0f) hs.baseSmooth = hs.baseSmooth1 = baseMs;
            const float ga = 1.0f - std::exp (-1.0f / (0.11f * ctrlRate));
            hs.baseSmooth1 = smooth (hs.baseSmooth1, baseMs, ga);
            hs.baseSmooth  = smooth (hs.baseSmooth, hs.baseSmooth1, ga);

            // the same transport disturbance reaches head h later: the tape path between heads
            // acts like a spring, so the lag is much longer than the audio spacing
            const float lagSec = (float) h * 0.06f + 0.028f * (hs.baseSmooth - 3.2f);   // follows the gliding heads
            float tDelayCh[2];
            for (int ch = 0; ch < 2; ++ch)
            {
                // STEREO: the R track is read further along the skewed tape, so it gets the
                // transport later than L (up to 0.4 s: wow on the two sides drifts out of phase)
                const float lagPos = (lagSec + (ch == 1 ? cur.stereo * 0.4f : 0.0f)) * ctrlRate;
                const int   li = (int) lagPos;
                const float lf = lagPos - (float) li;
                const int   i0 = (histPos - li) & histMask, i1 = (i0 - 1) & histMask;
                tDelayCh[ch] = histDelay[(size_t) i0] + (histDelay[(size_t) i1] - histDelay[(size_t) i0]) * lf;
                if (ch == 0)
                    hs.contact = histContact[(size_t) i0] + (histContact[(size_t) i1] - histContact[(size_t) i0]) * lf;
            }

            // stereo instability: tape skew moves the L and R tracks against each other under each
            // head (azimuth), and the head's level wanders a little
            const float st = cur.stereo;
            const float dtc = 1.0f / ctrlRate;
            const float levelW = hs.level.tick (0.23f * dtc);
            for (int ch = 0; ch < 2; ++ch)
            {
                // guide jitter: shared by both tracks at STEREO 0, independent at STEREO 1
                const float jr = (1.3f + 0.21f * (float) h) * dtc;
                const float j0 = ch == 0 ? hs.jitter[0].tick (jr) : jitterL;
                if (ch == 0) jitterL = j0;
                const float jc = ch == 0 ? j0 : hs.jitter[1].tick (jr);
                const float guide = std::pow (cur.drift, 1.3f) * 0.00055f * (j0 * (1.0f - st) + jc * st);
                const float sign = ch == 0 ? -1.0f : 1.0f;
                const float azStatic = sign * st * 0.00022f * pp.az;
                const float azWander = st * 0.0006f * hs.azimuth[ch].tick ((0.31f + 0.07f * (float) h + 0.05f * (float) ch) * dtc);
                const float dSec = hs.baseSmooth * 0.001f + tDelayCh[ch] + guide + azStatic + azWander;
                hs.prevDelay[ch] = hs.curDelay[ch];
                hs.curDelay[ch] = std::max (2.0f, dSec * sr);
                if (hs.prevDelay[ch] == 0.0f) hs.prevDelay[ch] = hs.curDelay[ch];

                // pan spread + level wander
                const float pan = pp.pan * st;
                const float bal = ch == 0 ? std::min (1.0f, 1.0f - pan) : std::min (1.0f, 1.0f + pan);
                hs.panGain[ch] = bal * (1.0f + sign * st * 0.09f * levelW);
            }

            if (toneDirty || lastTone < 0.0f)
            {
                const float w = cur.wear;
                const float gapHz = 17500.0f * std::pow ((2400.0f + 6000.0f * (1.0f - pp.gapC)) / 17500.0f, w);
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float az = ch == 1 ? (1.0f - 0.14f * cur.stereo * (0.5f + 0.5f * pp.az)) : 1.0f;
                    hs.gap[ch].set (gapHz * az, pp.q + 0.25f * w, sr);
                    hs.bump[ch].set (pp.bumpHz * (1.0f + 0.15f * w), 1.1f, sr);
                }
                hs.bumpGain = (dbToGain (pp.bumpDb * (0.35f + 0.65f * w)) - 1.0f) * (1.0f / 1.1f);
            }
        }
        if (toneDirty || lastTone < 0.0f) { lastTone = cur.wear; lastStereoTone = cur.stereo; }

        // keep the wet level steady as heads come and go (the heads are correlated, so they sum
        // louder than power but quieter than voltage)
        wetNorm = 1.0f / std::pow (std::max (gsum, 0.3f), 0.5f);
        meterA = 1.0f - std::exp (-1.0f / (0.12f * sr));
    }

    float sr = 44100.0f, ctrlRate = 44100.0f / kCtrl;
    std::array<std::vector<float>, 2> tape;
    int mask = 0, writePos = 0, ctrlCount = 0;
    std::vector<float> histDelay, histContact;
    int histMask = 0, histPos = 0;

    Transport transport;
    std::array<HeadState, kMaxHeads> heads;
    std::array<float, kMaxHeads> headOn {};

    Params target, cur;
    bool first = true;

    OnePole preLp[2], deLp[2], ctLp[2];
    Svf erase[2];
    float env[2] { 0, 0 }, envAtt[2] { 0, 0 }, envRel[2] { 0, 0 };
    float drive = 1, bias = 0, tanhBias = 0, satNorm = 1, emph = 1, deemph = 1;
    float mixS = 0.5f, dryG = 0.7071f, wetG = 0.7071f, outS = 1.0f, crossAmt = 0, wetNorm = 1;
    float lastTone = -1, lastStereoTone = -1, jitterL = 0;
    float meterDiff = 0, meterDry = 0, meterA = 0.0001f;
};
} // namespace blc
