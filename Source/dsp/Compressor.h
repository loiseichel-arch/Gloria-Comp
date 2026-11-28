// Compressor.h
// One channel of Gloria Comp, run at the oversampled rate:
//   Input -> Hi Boost (18 kHz shelf) -> gain element of the type + its colour
//   -> make-up -> Mix (with the untouched dry signal) -> Output.
// The side-chain (HPF, tilt) listens to the signal after the Hi Boost, or to
// the compressor's own output for the feedback types (FET, OPTO).
//
// The five types are pushed on purpose, so they really sound different with
// the same settings. Every knob works on every type: the types bend the
// times, the knee, the detector and the colour, they never lock a setting.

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
    float satBase;     // drive of the colour at Sat = base
    float satPerDb;    // more drive per dB of gain reduction
    float even;        // asymmetry (even harmonics)
    bool  twoStage;    // release: fast, then a slow tail (diode bridge)
    bool  memory;      // release slows down after long compression (opto cell)
    bool  variMu;      // ratio rises with the level
    float lowHz, lowDb;   // colour: low shelf
    float topHz, topDb;   // colour: high shelf (top softened)
};

inline const Character& character (int t)
{
    static const std::array<Character, 5> table {{
        // knee  att   rel   rms   fb     base  /dB    even  2st    mem    vmu    lowHz  lowDb  topHz    topDb
        {  10.f, 1.0f, 1.0f, 12.f, false, 1.0f, 0.05f, 0.35f, true,  false, false, 90.f,  1.8f, 12000.f, -0.5f },  // DIODE
        {  0.f,  0.7f, 0.9f, 4.f,  false, 0.6f, 0.01f, 0.05f, false, false, false, 60.f,  0.0f, 12000.f,  0.0f },  // VCA
        {  2.f,  0.3f, 0.8f, 0.2f, true,  1.4f, 0.08f, 0.06f, false, false, false, 100.f, 0.5f, 8000.f,   0.8f },  // FET
        {  12.f, 2.0f, 1.0f, 20.f, true,  0.8f, 0.02f, 0.50f, false, true,  false, 80.f,  0.0f, 8000.f,  -2.0f },  // OPTO
        {  16.f, 1.3f, 1.3f, 15.f, false, 1.0f, 0.03f, 0.60f, false, false, true,  220.f, 1.0f, 12000.f, -1.0f },  // VARI-MU
    }};
    return table[(size_t) juce::jlimit (0, 4, t)];
}

// Sat knob 0..100 -> how much colour: 0 = none (clean), 1 = the type's own, up to 5 (dirty).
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
        lastType = -1; lastHpf = lastTilt = lastHi = lastSatAmt = -999.0f;
        inG.reset (fs, 0.03); outG.reset (fs, 0.03); mixV.reset (fs, 0.03); makeup.reset (fs, 0.08); drive.reset (fs, 0.03);
        inG.setCurrentAndTargetValue (1.0f); outG.setCurrentAndTargetValue (1.0f);
        mixV.setCurrentAndTargetValue (1.0f); makeup.setCurrentAndTargetValue (1.0f); drive.setCurrentAndTargetValue (0.0f);
        dcA = coeff (1000.0 / (juce::MathConstants<double>::twoPi * 8.0), fs);
    }

    void reset()
    {
        power = 0; gr = grSlow = 0; mem = 0; prevOut = 0; dcState = 0;
        for (auto* f : { &hiShelf, &hpf1, &hpf2, &colourLow, &colourTop }) f->reset();
        tiltLp = 0;
    }

    // Once per block.
    void set (const Settings& s, int numSamples)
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

        satAmt = satAmount (s.sat);
        const float colour = juce::jmin (1.5f, satAmt);   // colour filters: none when clean
        if (s.type != lastType || std::abs (colour - lastSatAmt) > 0.01f)
        {
            colourLow.shelf (false, fs, c.lowHz, c.lowDb * colour, 0.7);
            colourTop.shelf (true,  fs, c.topHz, c.topDb * colour, 0.6);
            lastType = s.type; lastSatAmt = colour;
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

        // Auto make-up: half of what the curve takes at 0 dBFS.
        const float mk = s.autoMakeup ? juce::jlimit (0.0f, 24.0f, 0.5f * (gloria ? 1.0f : 1.0f - 1.0f / ratio)
                                                                     * juce::jmax (0.0f, -s.thresholdDb)) : 0.0f;
        makeup.setTargetValue (dbToGain (mk));
        inG.setTargetValue (dbToGain (s.inputDb));
        outG.setTargetValue (dbToGain (s.outputDb));
        mixV.setTargetValue (juce::jlimit (0.0f, 1.0f, s.mix * 0.01f));
        drive.setTargetValue (c.satBase * satAmt * (gloria ? 4.0f : 1.0f));
        juce::ignoreUnused (numSamples);
    }

    // Step 1: input gain and Hi Boost. Returns the signal going into the compressor.
    float pre (float x) { return hiShelf.process (x * inG.getNextValue()); }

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
        auto curve = [this] (float o, float k)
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
        const float relA = changed (rel, lastRel) ? (lastRelA = coeff (rel, fs), lastRel = rel, lastRelA) : lastRelA;

        gr += (target > gr ? attA : relA) * (target - gr);
        if (ch.twoStage)
        {
            grSlow += (0.6f * target > grSlow ? slowAttA : slowRelA) * (0.6f * target - grSlow);
            return juce::jmax (gr, grSlow);
        }
        return gr;
    }

    // Step 4: apply it, make-up, colour, mix with the dry signal, output.
    float post (float xPre, float grDb, float dry)
    {
        float y = xPre * dbToGain (-grDb);
        prevOut = y;
        y *= makeup.getNextValue();            // the colour sees the level after the make-up

        // Colour of the type: filters, then the saturation (more when it compresses harder).
        const float d = drive.getNextValue() + satAmt * ch.satPerDb * grDb * (gloria ? 2.0f : 1.0f);
        if (satAmt > 0.0f)
        {
            y = colourTop.process (colourLow.process (y));
            if (d > 1.0e-3f)
            {
                const float b = 0.5f * ch.even;
                const float t = std::tanh (d * b);
                y = (std::tanh (d * (y + b)) - t) / (d * (1.0f - t * t));
                if (st.type == fet && grDb > 0.5f)   // the FET grows a little gritty edge
                    y += 0.02f * juce::jmin (1.0f, grDb / 12.0f) * satAmt * (y * y * y - y * std::abs (y));
            }
            dcState += dcA * (y - dcState);    // even harmonics leave some DC
            y -= dcState;
        }

        if (st.listen) return scOut;           // hear what the detector hears

        const float m = mixV.getNextValue();
        return (dry + m * (y - dry)) * outG.getNextValue();
    }

    float currentGr() const { return gr; }

private:
    static bool changed (float a, float b) { return std::abs (a - b) > 1.0e-5f; }
    static constexpr float ratioTable[7] { 1.5f, 2.0f, 3.0f, 4.0f, 6.0f, 10.0f, 20.0f };

    double fs = 176400.0;
    Settings st;
    Character ch = character (vca);
    bool gloria = false, useFeedback = false, hpfOn = false;
    float slope = 0.75f, fbFactor = 3.0f, knee = 0.0f, satAmt = 1.0f;
    float attA = 0.1f, relMs = 200.0f, rmsA = 0.01f, memUp = 0, memDown = 0, slowAttA = 0, slowRelA = 0;
    float lastRel = -1.0f, lastRelA = 0.0f;
    float power = 0, gr = 0, grSlow = 0, mem = 0, prevOut = 0, scOut = 0, dcState = 0, dcA = 0;
    float tiltA = 0.03f, tiltLo = 1, tiltHi = 1, tiltLp = 0;
    int lastType = -1;
    float lastHpf = -999, lastTilt = -999, lastHi = -999, lastSatAmt = -999;
    Biquad hiShelf, hpf1, hpf2, colourLow, colourTop;
    juce::SmoothedValue<float> inG, outG, mixV, makeup;
    juce::SmoothedValue<float> drive;
};

} // namespace gcomp
