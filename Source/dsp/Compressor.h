// Compressor.h
// One channel of GloriaComp, run at the oversampled rate:
//   Input -> Hi Boost (18 kHz shelf) -> gain element of the type
//   -> auto make-up (fast) -> the type's own colour (light, fixed)
//   -> Sat (tube saturation of the highs, above 2.5 kHz) -> auto make-up (fine)
//   -> Mix (with the untouched dry signal) -> Output.
// The side-chain (HPF, tilt) listens to the signal after the Hi Boost, or to
// the compressor's own output for the feedback types (FET, OPTO).
//
// The five types are pushed on purpose, so they really sound different with
// the same settings. Every knob works on every type: the types bend the
// times, the knee and the detector, and each has a light colour of its own.
// Nothing in the colour or the Sat depends on the ratio, on GLORIA! or on
// how hard it compresses.

#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>

namespace gcomp
{

enum Type { diode = 0, vca, fet, opto, variMu };

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g)  { return 20.0f * std::log10 (juce::jmax (g, 1.0e-9f)); }
inline float coeff (double ms, double fs) { return (float) (1.0 - std::exp (-1000.0 / (juce::jmax (0.001, ms) * fs))); }

// ---- What each type does ---------------------------------------------------
struct Character
{
    float knee;        // dB
    float attackMul, releaseMul;
    float rmsMs;       // detector averaging (small = peak)
    bool  feedback;    // detects its own output
    float drive;       // the type's own colour: fixed, light saturation
    float even;        // asymmetry (even harmonics)
    bool  twoStage;    // release: fast, then a slow tail (diode bridge)
    bool  memory;      // release slows down after long compression (opto cell)
    bool  variMu;      // ratio rises with the level
    float lowHz, lowDb;   // colour: low shelf
    float topHz, topDb;   // colour: high shelf (top softened)
    float trimDb;      // level match between the types (tools/ui_snapshot calibrate)
};

inline const Character& character (int t)
{
    static const std::array<Character, 5> table {{
        // knee  att   rel   rms   fb     drive even   2st    mem    vmu    lowHz  lowDb  topHz    topDb  trim
        {  10.f, 1.0f, 1.0f, 12.f, false, 0.50f, 0.35f, true,  false, false, 90.f,  1.5f, 12000.f, -0.5f, -1.2f },  // DIODE
        {  0.f,  0.7f, 0.9f, 4.f,  false, 0.15f, 0.05f, false, false, false, 60.f,  0.0f, 12000.f,  0.0f, 0.0f },  // VCA
        {  2.f,  0.3f, 0.8f, 0.2f, true,  0.60f, 0.06f, false, false, false, 100.f, 0.5f, 8000.f,   0.8f, 1.6f },  // FET
        {  12.f, 2.0f, 1.0f, 20.f, true,  0.35f, 0.50f, false, true,  false, 80.f,  0.0f, 8000.f,  -2.0f, 1.4f },  // OPTO
        {  16.f, 1.3f, 1.3f, 15.f, false, 0.40f, 0.60f, false, false, true,  220.f, 0.5f, 12000.f, -1.0f, -1.1f },  // VARI-MU
    }};
    return table[(size_t) juce::jlimit (0, 4, t)];
}

// Sat knob 0..100 -> drive of the high tube saturation: 0 = none (clean), 1 at the middle, up to 5 (dirty).
inline float satAmount (float sat)
{
    const float s = juce::jlimit (0.0f, 1.0f, sat * 0.01f);
    if (s < 0.5f) return std::pow (s * 2.0f, 1.5f);
    return 1.0f + 4.0f * std::pow ((s - 0.5f) * 2.0f, 1.5f);
}

// ---- Small filters -----------------------------------------------------------
// 2nd-order filter, RBJ cookbook (Direct Form I).
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;

    float process (float x)
    {
        const float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
    void reset() { x1 = x2 = y1 = y2 = 0.0f; }
    void set (double nb0, double nb1, double nb2, double a0, double na1, double na2)
    {
        b0 = (float) (nb0 / a0); b1 = (float) (nb1 / a0); b2 = (float) (nb2 / a0);
        a1 = (float) (na1 / a0); a2 = (float) (na2 / a0);
    }
    void flat() { b0 = 1; b1 = b2 = a1 = a2 = 0; }

    // shelf slope S: 1 = steepest without bump, lower = gentler
    void shelf (bool high, double fs, double f0, double gainDb, double S)
    {
        if (std::abs (gainDb) < 0.01) { flat(); return; }
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w0 = juce::MathConstants<double>::twoPi * juce::jmin (f0, 0.45 * fs) / fs;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double alpha = sw / 2.0 * std::sqrt ((A + 1.0 / A) * (1.0 / S - 1.0) + 2.0);
        const double sa = 2.0 * std::sqrt (A) * alpha;
        if (high)
            set (A * ((A + 1) + (A - 1) * cw + sa), -2 * A * ((A - 1) + (A + 1) * cw), A * ((A + 1) + (A - 1) * cw - sa),
                 (A + 1) - (A - 1) * cw + sa, 2 * ((A - 1) - (A + 1) * cw), (A + 1) - (A - 1) * cw - sa);
        else
            set (A * ((A + 1) - (A - 1) * cw + sa), 2 * A * ((A - 1) - (A + 1) * cw), A * ((A + 1) - (A - 1) * cw - sa),
                 (A + 1) + (A - 1) * cw + sa, -2 * ((A - 1) + (A + 1) * cw), (A + 1) + (A - 1) * cw - sa);
    }

    void highPass (double fs, double f0, double q)
    {
        const double w0 = juce::MathConstants<double>::twoPi * juce::jmin (f0, 0.45 * fs) / fs;
        const double cw = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
        set ((1 + cw) / 2, -(1 + cw), (1 + cw) / 2, 1 + alpha, -2 * cw, 1 - alpha);
    }
};

// ---- Settings of one channel (read once per block) ----------------------------
struct Settings
{
    int   type = vca;
    float inputDb = 0, thresholdDb = -18;
    int   ratioStep = 3;          // params::gloriaStep = GLORIA!
    float attackMs = 10, releaseMs = 200;
    float hpfHz = 20, tiltDb = 0;
    bool  listen = false;
    float sat = 50, hiBoostDb = 0;
    float mix = 100, outputDb = 0;
    bool  autoMakeup = true;
};

class Channel
{
public:
    void prepare (double osRate)
    {
        fs = osRate;
        reset();
        lastType = -1; lastHpf = lastTilt = lastHi = -999.0f;
        for (auto* v : { &inG, &outG, &mixV, &satDrive }) v->reset (fs, 0.03);
        corrA = coeff (300.0, fs);
        inG.setCurrentAndTargetValue (1.0f); outG.setCurrentAndTargetValue (1.0f);
        mixV.setCurrentAndTargetValue (1.0f); satDrive.setCurrentAndTargetValue (0.0f);
        corrNow = corrTarget = 1.0f;
        dcA = coeff (1000.0 / (juce::MathConstants<double>::twoPi * 8.0), fs);
        grAvgA = coeff (300.0, fs);
        powA = coeff (2000.0, fs);
        satHp1.highPass (fs, 2500.0, 0.7071);
    }

    void reset()
    {
        power = 0; gr = grSlow = 0; mem = 0; prevOut = 0; dcState = 0; grAvg = 0; inNow = 1.0f;
        dryPow = outPow = 0.0;
        for (auto* f : { &hiShelf, &hpf1, &hpf2, &colourLow, &colourTop, &satHp1 }) f->reset();
        tiltLp = 0;
        corrNow = corrTarget = 1.0f;
    }

    // Once per block.
    void set (const Settings& s)
    {
        st = s;
        const auto& c = character (s.type);
        gloria = s.ratioStep >= (int) std::size (ratioTable);
        ch = c;

        if (changed (s.hiBoostDb, lastHi)) { hiShelf.shelf (true, fs, 18000.0, s.hiBoostDb, 0.35); lastHi = s.hiBoostDb; }
        if (changed (s.hpfHz, lastHpf))
        {
            hpfOn = s.hpfHz > 20.5f;
            if (hpfOn) { hpf1.highPass (fs, s.hpfHz, 0.5412); hpf2.highPass (fs, s.hpfHz, 1.3066); }   // 4th-order Butterworth
            lastHpf = s.hpfHz;
        }
        if (changed (s.tiltDb, lastTilt))
        {
            tiltA = coeff (1000.0 / (juce::MathConstants<double>::twoPi * 1000.0), fs);   // pivot ~1 kHz
            tiltLo = dbToGain (-0.5f * s.tiltDb); tiltHi = dbToGain (0.5f * s.tiltDb);
            lastTilt = s.tiltDb;
        }
        if (s.type != lastType)
        {
            colourLow.shelf (false, fs, c.lowHz, c.lowDb, 0.7);
            colourTop.shelf (true,  fs, c.topHz, c.topDb, 0.6);
            trim = dbToGain (c.trimDb);
            lastType = s.type;
        }

        // Times, bent by the type (and by GLORIA!).
        float att = s.attackMs * c.attackMul, rel = s.releaseMs * c.releaseMul;
        if (s.type == opto) att = juce::jmax (att, 4.0f);
        if (gloria)
        {
            switch (s.type)
            {
                case fet:    att *= 0.4f; rel *= 0.45f; break;   // all buttons in: snaps and pumps
                case vca:    att *= 0.6f; rel *= 0.5f;  break;   // rhythmic pumping
                case opto:   rel *= 3.0f;               break;   // long breathing release
                case variMu: att *= 0.8f; rel *= 1.6f;  break;   // squashed and glued
                default:     rel *= 1.2f;               break;   // diode: thick sludge
            }
        }
        attA = coeff (att, fs);
        relMs = rel;
        rmsA = coeff (c.rmsMs, fs);
        memUp = coeff (1500.0, fs); memDown = coeff (6000.0, fs);
        slowAttA = coeff (juce::jmax (30.0f, rel * 0.5f), fs);
        slowRelA = coeff (rel * 5.0f, fs);

        // Static curve.
        const float ratio = gloria ? 20.0f : ratioTable[(size_t) juce::jlimit (0, 6, s.ratioStep)];
        slope = gloria ? 1.35f : 1.0f - 1.0f / ratio;      // GLORIA!: louder in = quieter out
        fbFactor = juce::jmin (ratio - 1.0f, 30.0f);
        knee = gloria ? c.knee * 0.5f : c.knee;
        useFeedback = c.feedback && ! gloria;

        // Auto make-up, fine part: the level of the untouched input against
        // the level after the fast part (2 s averages), +-6 dB. Silence: hold.
        if (s.autoMakeup)
        {
            if (dryPow > 1.0e-7 && outPow > 1.0e-9)
                corrTarget = juce::jlimit (0.5f, 2.0f, (float) std::sqrt (dryPow / outPow));
        }
        else corrTarget = 1.0f;

        inG.setTargetValue (dbToGain (s.inputDb));
        outG.setTargetValue (dbToGain (s.outputDb));
        mixV.setTargetValue (juce::jlimit (0.0f, 1.0f, s.mix * 0.01f));
        satDrive.setTargetValue (0.8f * satAmount (s.sat));   // only the Sat knob
    }

    // Step 1: input gain and Hi Boost. Returns the signal going into the compressor.
    float pre (float x)
    {
        inNow = inG.getNextValue();
        return hiShelf.process (x * inNow);
    }

    // Step 2: side-chain level (dB) of this sample.
    float level (float xPre)
    {
        float s = useFeedback ? prevOut : xPre;
        if (hpfOn) s = hpf2.process (hpf1.process (s));
        tiltLp += tiltA * (s - tiltLp);
        s = tiltLo * tiltLp + tiltHi * (s - tiltLp);
        scOut = s;
        power += rmsA * (s * s - power);
        return 10.0f * std::log10 (power + 1.0e-12f) + 3.0f;   // +3 dB: a sine reads its peak
    }

    // Step 3: gain reduction (dB, positive) from the (maybe linked) level.
    float computeGr (float levelDb)
    {
        float target = 0.0f;
        const float over = levelDb - st.thresholdDb;
        auto curve = [] (float o, float k)
        {
            if (k <= 0.0f) return juce::jmax (0.0f, o);
            if (2.0f * o < -k) return 0.0f;
            if (2.0f * o > k)  return o;
            const float t = o + 0.5f * k;
            return t * t / (2.0f * k);
        };

        if (useFeedback)
            target = fbFactor * curve (over, knee);                // output over the threshold x (ratio - 1)
        else
        {
            float sl = slope;
            if (ch.variMu && ! gloria) sl *= juce::jlimit (0.2f, 1.0f, (over + 0.5f * knee) / (1.2f * juce::jmax (1.0f, knee)));
            target = sl * curve (over, knee);
        }
        target = juce::jlimit (0.0f, gloria ? 30.0f : 40.0f, target);

        // Release: the opto cell remembers, the diode bridge has a slow tail.
        float rel = relMs;
        if (ch.memory)
        {
            mem += (gr > 1.0f ? memUp * (1.0f - mem) : -memDown * mem);
            rel *= 1.0f + 3.0f * mem;
        }
        if (changed (rel, lastRel)) { lastRelA = coeff (rel, fs); lastRel = rel; }

        gr += (target > gr ? attA : lastRelA) * (target - gr);
        if (ch.twoStage)
        {
            grSlow += (0.6f * target > grSlow ? slowAttA : slowRelA) * (0.6f * target - grSlow);
            return juce::jmax (gr, grSlow);
        }
        return gr;
    }

    // Step 4: apply it, make-up, colour, Sat, mix with the dry signal, output.
    float post (float xPre, float grDb, float dry)
    {
        float y = xPre * dbToGain (-grDb);
        prevOut = y;

        // Auto make-up, fast part: gives back the average gain reduction
        // (0.3 s) and takes the Input gain back out.
        grAvg += grAvgA * (grDb - grAvg);
        if (st.autoMakeup) y *= dbToGain (grAvg) / juce::jmax (1.0e-4f, inNow);

        // The type's own colour: light and fixed.
        y = colourTop.process (colourLow.process (y));
        y = tube (y, ch.drive, 0.5f * ch.even);
        y *= trim;

        // Sat: tube saturation of the highs only (above 2.5 kHz), added to the signal.
        const float d = satDrive.getNextValue();
        if (d > 1.0e-3f)
        {
            const float h = satHp1.process (y);
            y += tube (h, d, 0.25f) - h;
        }
        else satHp1.process (y);

        dcState += dcA * (y - dcState);    // even harmonics leave some DC
        y -= dcState;

        // Auto make-up, fine part.
        dryPow += powA * ((double) dry * dry - dryPow);
        outPow += powA * ((double) y * y - outPow);
        corrNow += corrA * (corrTarget - corrNow);   // one-pole: the target moves every block
        y *= corrNow;

        if (st.listen) return scOut;           // hear what the detector hears

        const float m = mixV.getNextValue();
        return (dry + m * (y - dry)) * outG.getNextValue();
    }

    float currentGr() const { return gr; }

private:
    // tanh saturation, gain 1 for small signals; bias b = asymmetry (even harmonics)
    static float tube (float x, float d, float b)
    {
        if (d < 1.0e-3f) return x;
        const float t = std::tanh (d * b);
        return (std::tanh (d * (x + b)) - t) / (d * (1.0f - t * t));
    }

    static bool changed (float a, float b) { return std::abs (a - b) > 1.0e-5f; }
    static constexpr float ratioTable[7] { 1.5f, 2.0f, 3.0f, 4.0f, 6.0f, 10.0f, 20.0f };

    double fs = 176400.0;
    Settings st;
    Character ch = character (vca);
    bool gloria = false, useFeedback = false, hpfOn = false;
    float slope = 0.75f, fbFactor = 3.0f, knee = 0.0f, trim = 1.0f;
    float attA = 0.1f, relMs = 200.0f, rmsA = 0.01f, memUp = 0, memDown = 0, slowAttA = 0, slowRelA = 0;
    float lastRel = -1.0f, lastRelA = 0.0f;
    float power = 0, gr = 0, grSlow = 0, mem = 0, prevOut = 0, scOut = 0, dcState = 0, dcA = 0;
    float grAvg = 0, grAvgA = 0, inNow = 1.0f;
    double dryPow = 0, outPow = 0;
    float powA = 0;
    float tiltA = 0.03f, tiltLo = 1, tiltHi = 1, tiltLp = 0;
    int lastType = -1;
    float lastHpf = -999, lastTilt = -999, lastHi = -999;
    Biquad hiShelf, hpf1, hpf2, colourLow, colourTop, satHp1;
    juce::SmoothedValue<float> inG, outG, mixV, satDrive;
    float corrNow = 1.0f, corrTarget = 1.0f, corrA = 0.0f;
};

} // namespace gcomp
