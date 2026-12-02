// Linux test helper: runs Gloria Comp's processor offline, checks it, and
// saves pictures of the window.
//   - the five types compress, each in its own way, with the same settings
//   - GLORIA!: louder in = quieter out above the threshold; nothing blows up
//   - Hi Boost: an 18 kHz shelf with a gentle slope
//   - Mix 0 % = the untouched input (no Input, no Hi Boost), only delayed
//   - M/S: a mono signal stays mono whatever the Side does
//   - link: the offset between the channels is kept, also past an end stop
//   - presets: save, change, load, "on" left alone, Init, delete
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace params;
using namespace gcomp;

static void save (juce::Component& c, const juce::String& path)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    juce::File f (path);
    f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("picture %s\n", path.toRawUTF8());
}

static void set (GloriaCompProcessor& p, const juce::String& id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}
static float get (GloriaCompProcessor& p, const juce::String& id)
{
    auto* prm = p.apvts.getParameter (id);
    return prm->convertFrom0to1 (prm->getValue());
}

static constexpr double fs = 48000.0;

// Feed a signal (one function per channel) for `seconds`; returns the output.
template <typename F>
static juce::AudioBuffer<float> run (GloriaCompProcessor& p, double seconds, F&& sig)
{
    const int bs = 256, total = (int) (seconds * fs);
    juce::AudioBuffer<float> out (2, total), buf (2, bs);
    juce::MidiBuffer midi;
    for (int s = 0; s < total; s += bs)
    {
        for (int i = 0; i < bs; ++i)
        {
            float l = 0, r = 0;
            sig (s + i, l, r);
            buf.setSample (0, i, l); buf.setSample (1, i, r);
        }
        p.processBlock (buf, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, s, buf, c, 0, juce::jmin (bs, total - s));
    }
    return out;
}

static double rmsDb (const juce::AudioBuffer<float>& b, int ch, int from, int to)
{
    double e = 0;
    for (int i = from; i < to; ++i) e += (double) b.getSample (ch, i) * b.getSample (ch, i);
    return 10.0 * std::log10 (e / (to - from) + 1e-30);
}

static std::unique_ptr<GloriaCompProcessor> make()
{
    auto p = std::make_unique<GloriaCompProcessor>();
    p->setPlayConfigDetails (2, 2, fs, 256);
    p->prepareToPlay (fs, 256);
    return p;
}

static bool finite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i)) || std::abs (b.getSample (c, i)) > 8.0f) return false;
    return true;
}


// A small "mix": kick, snare, a sung line and a bass line (deterministic).
static float noiseAt (int i)
{
    uint32_t x = (uint32_t) i * 2654435761u + 0x9E3779B9u;
    x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; x *= 3266489917u; x ^= x >> 16;
    return (float) (x & 0xFFFF) / 32767.5f - 1.0f;
}
static float music (int i, float level)
{
    const double t = i / fs, tp = juce::MathConstants<double>::twoPi;
    const double tk = std::fmod (t, 0.5), ts = std::fmod (t + 0.5, 1.0);
    double v = 0.6 * std::exp (-tk * 18.0) * std::sin (tp * (50.0 + 60.0 * std::exp (-tk * 40.0)) * tk);   // kick
    v += 0.35 * std::exp (-ts * 25.0) * noiseAt (i);                                                         // snare
    const double syl = 0.5 + 0.5 * std::sin (tp * 3.0 * t);                                                 // syllables
    const double f0 = 220.0 * (1.0 + 0.01 * std::sin (tp * 5.5 * t));
    double voice = 0;
    for (int h = 1; h <= 8; ++h) voice += std::sin (tp * f0 * h * t) / (h * h * 0.6 + 0.4);
    v += 0.25 * syl * syl * voice;
    const double bn = std::fmod (t, 0.25);
    v += 0.3 * std::exp (-bn * 6.0) * std::sin (tp * 55.0 * t) * (1.0 + 0.3 * std::sin (tp * 110.0 * t));   // bass
    return (float) (level * v);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String out = argc > 1 ? argv[1] : "/tmp";
    bool ok = true;
    const double twoPi = juce::MathConstants<double>::twoPi;

    // ---- the five types, same settings: a 200 Hz tone at -6 dBFS ----
    auto tone = [twoPi] (double amp, double hz) { return [=] (int i, float& l, float& r) { l = r = (float) (amp * std::sin (twoPi * hz * i / fs)); }; };
    std::printf ("types at threshold -24 dB, ratio 4:1, tone -6 dBFS, auto make-up off:\n");
    std::array<double, 5> levels {};
    for (int t = 0; t < 5; ++t)
    {
        for (int step : { 3, gloriaStep })
        {
            auto p = make();
            set (*p, chId (0, ch::type), (float) t);
            set (*p, chId (0, ch::threshold), -24.0f);
            set (*p, chId (0, ch::ratio), (float) step);
            set (*p, chId (0, ch::autoGain), 0.0f);
            const auto o = run (*p, 1.5, tone (0.5, 200.0));
            const double lvl = rmsDb (o, 0, 48000, 72000) + 3.01;   // as a peak level
            // GLORIA!: 12 dB louder in, then compare
            double louder = 0.0;
            if (step == gloriaStep)
            {
                auto q = make();
                set (*q, chId (0, ch::type), (float) t);
                set (*q, chId (0, ch::threshold), -24.0f);
                set (*q, chId (0, ch::ratio), (float) step);
                set (*q, chId (0, ch::autoGain), 0.0f);
                const auto o2 = run (*q, 1.5, tone (0.125, 200.0));
                louder = lvl - (rmsDb (o2, 0, 48000, 72000) + 3.01);   // out(-6 in) - out(-18 in)
                ok = ok && finite (o2);
            }
            std::printf ("  %-8s %-8s out %6.1f dBFS%s", typeNames()[t].toRawUTF8(), ratioNames()[step].toRawUTF8(), lvl,
                         step == gloriaStep ? "" : "\n");
            if (step == gloriaStep)
                std::printf ("   (12 dB louder in -> %+.1f dB out)\n", louder);
            if (step == 3) { levels[(size_t) t] = lvl; ok = ok && lvl < -6.5; }   // it compresses
            ok = ok && finite (o);
            if (step == gloriaStep && t != opto && t != diode) ok = ok && louder < 1.0;
        }
    }
    // ---- character: harmonics on a steady tone, punch on hits ----
    std::printf ("character (threshold -24 dB, 4:1, Sat base / GLORIA!):\n");
    for (int t = 0; t < 5; ++t)
        for (int step : { 3, gloriaStep })
        {
            auto p = make();
            set (*p, chId (0, ch::type), (float) t);
            set (*p, chId (0, ch::threshold), -24.0f);
            set (*p, chId (0, ch::ratio), (float) step);
            const auto o = run (*p, 1.0, tone (0.5, 200.0));
            // harmonics 2..5 against the fundamental (DFT on 0.5 s)
            auto bin = [&] (double hz)
            {
                double re = 0, im = 0;
                for (int i = 24000; i < 48000; ++i) { const double w = twoPi * hz * i / fs; re += o.getSample (0, i) * std::cos (w); im += o.getSample (0, i) * std::sin (w); }
                return std::sqrt (re * re + im * im);
            };
            const double f1 = bin (200.0);
            double h = 0; for (int k = 2; k <= 5; ++k) h += bin (200.0 * k) * bin (200.0 * k);
            const double thd = 20.0 * std::log10 (std::sqrt (h) / f1 + 1e-12);
            const double even = 20.0 * std::log10 (bin (400.0) / f1 + 1e-12);
            // hits: 110 Hz plucks every 0.25 s; peak of the first 3 ms vs the body 40..120 ms
            auto q = make();
            set (*q, chId (0, ch::type), (float) t);
            set (*q, chId (0, ch::threshold), -24.0f);
            set (*q, chId (0, ch::ratio), (float) step);
            const auto hits = run (*q, 2.0, [twoPi] (int i, float& l, float& r)
            {
                const int k = i % 12000;
                l = r = (float) (0.7 * std::exp (-k / 2400.0) * std::sin (twoPi * 110.0 * k / fs));
            });
            double pk = 0, body = 0;
            for (int i = 72000; i < 72000 + 144; ++i) pk = std::max (pk, (double) std::abs (hits.getSample (0, i + 61)));
            body = std::pow (10.0, rmsDb (hits, 0, 72000 + 1920, 72000 + 5760) / 20.0) * 1.414;
            std::printf ("  %-8s %-8s harmonics %6.1f dB (2nd %6.1f dB)  hit peak/body %+5.1f dB\n",
                         typeNames()[t].toRawUTF8(), ratioNames()[step].toRawUTF8(), thd, even, 20.0 * std::log10 (pk / body));
        }

    double spread = 0;
    for (auto a : levels) for (auto b : levels) spread = std::max (spread, std::abs (a - b));
    std::printf ("  spread between the types on a held tone (not calibrated on this): %.1f dB\n", spread);

    // ---- Hi Boost: clean, no compression, -40 dBFS tones ----
    {
        auto resp = [&] (double hz, float boost)
        {
            auto p = make();
            set (*p, chId (0, ch::threshold), 0.0f);
            set (*p, chId (0, ch::sat), 0.0f);
            set (*p, chId (0, ch::autoGain), 0.0f);
            set (*p, chId (0, ch::hiBoost), boost);
            const auto o = run (*p, 0.5, tone (0.01, hz));
            return rmsDb (o, 0, 12000, 24000) - (20.0 * std::log10 (0.01) - 3.01);
        };
        std::printf ("hi boost +8 dB:");
        for (double hz : { 1000.0, 5000.0, 10000.0, 15000.0, 20000.0 })
            std::printf ("  %.0f Hz %+.1f dB", hz, resp (hz, 8.0f) - resp (hz, 0.0f));
        std::printf ("\n");
        const double b10 = resp (10000.0, 8.0f) - resp (10000.0, 0.0f), b1 = resp (1000.0, 8.0f) - resp (1000.0, 0.0f);
        ok = ok && b10 > 1.0 && b1 < 0.5;
    }


    // ---- the types sit at the same level on a mix, same settings, auto make-up off ----
    // ("calibrate" as 2nd argument: prints the trims to put in Compressor.h)
    {
        const bool calibrate = argc > 2 && juce::String (argv[2]) == "calibrate";
        std::array<double, 5> sum {};
        int count = 0;
        for (float thr : { -30.0f, -20.0f, -12.0f })
            for (int step : { 1, 3, 5 })
            {
                std::array<double, 5> lv {};
                for (int t = 0; t < 5; ++t)
                {
                    auto p = make();
                    set (*p, chId (0, ch::type), (float) t);
                    set (*p, chId (0, ch::threshold), thr);
                    set (*p, chId (0, ch::ratio), (float) step);
                    set (*p, chId (0, ch::autoGain), 0.0f);
                    set (*p, chId (0, ch::sat), 0.0f);
                    const auto o = run (*p, 4.0, [] (int i, float& l, float& r) { l = r = music (i, 0.5f); });
                    lv[(size_t) t] = rmsDb (o, 0, 48000, 192000);
                }
                for (int t = 0; t < 5; ++t) sum[(size_t) t] += lv[(size_t) t] - lv[1];   // against VCA
                ++count;
            }
        double worst = 0;
        std::printf ("types on a mix, mean level against VCA (9 settings):");
        for (int t = 0; t < 5; ++t)
        {
            const double d = sum[(size_t) t] / count;
            worst = std::max (worst, std::abs (d));
            std::printf ("  %s %+.2f", typeNames()[t].toRawUTF8(), d);
        }
        std::printf (" dB\n");
        if (calibrate)
        {
            std::printf ("trims to ADD to the current ones:");
            for (int t = 0; t < 5; ++t) std::printf (" %s %+.2f", typeNames()[t].toRawUTF8(), -sum[(size_t) t] / count);
            std::printf ("\n");
            return 0;
        }
        ok = ok && worst < 0.5;
    }

    // ---- auto make-up: same level as the input, whatever Input, Ratio, Hi Boost, Sat ----
    {
        double worst = 0;
        for (int t : { (int) vca, (int) variMu, (int) fet })
            for (float in : { -12.0f, 0.0f, 12.0f })
                for (int step : { 0, 3, 6, gloriaStep })
                    for (float hi : { 0.0f, 6.0f })
                    {
                        auto p = make();
                        set (*p, chId (0, ch::type), (float) t);
                        set (*p, chId (0, ch::input), in);
                        set (*p, chId (0, ch::threshold), -24.0f);
                        set (*p, chId (0, ch::ratio), (float) step);
                        set (*p, chId (0, ch::hiBoost), hi);
                        set (*p, chId (0, ch::sat), hi > 0.0f ? 90.0f : 50.0f);
                        const auto o = run (*p, 6.0, [] (int i, float& l, float& r) { l = r = music (i, 0.5f); });
                        juce::AudioBuffer<float> ref (2, o.getNumSamples());
                        for (int i = 0; i < o.getNumSamples(); ++i) { float l, r; l = r = music (i, 0.5f); ref.setSample (0, i, l); }
                        const double d = rmsDb (o, 0, 4 * 48000, 6 * 48000) - rmsDb (ref, 0, 4 * 48000, 6 * 48000);
                        worst = std::max (worst, std::abs (d));
                        if (std::abs (d) > 0.5)
                            std::printf ("  auto make-up off target: %s input %+.0f %s hi %.0f -> %+.2f dB\n", typeNames()[t].toRawUTF8(),
                                         in, ratioNames()[step].toRawUTF8(), hi, d);
                    }
        std::printf ("auto make-up: largest level difference out vs in (72 cases, after 4 s): %.2f dB\n", worst);
        ok = ok && worst < 0.5;
    }

    // ---- Sat: only the highs; the same drive at 4:1 and GLORIA! ----
    {
        auto harm = [&] (double hz, float sat, int step)
        {
            auto p = make();
            set (*p, chId (0, ch::type), (float) vca);
            set (*p, chId (0, ch::threshold), -24.0f);
            set (*p, chId (0, ch::ratio), (float) step);
            set (*p, chId (0, ch::sat), sat);
            const auto o = run (*p, 1.0, tone (0.5, hz));
            auto bin = [&] (double f)
            {
                double re = 0, im = 0;
                for (int i = 24000; i < 48000; ++i) { const double w = twoPi * f * i / fs; re += o.getSample (0, i) * std::cos (w); im += o.getSample (0, i) * std::sin (w); }
                return std::sqrt (re * re + im * im);
            };
            double h = 0;
            for (int k = 2; k * hz < 23000.0; ++k) h += bin (hz * k) * bin (hz * k);
            return 20.0 * std::log10 (std::sqrt (h) / bin (hz) + 1e-12);
        };
        const double low0 = harm (200.0, 0.0f, 3), low100 = harm (200.0, 100.0f, 3);
        const double hi0 = harm (4000.0, 0.0f, 3), hi50 = harm (4000.0, 50.0f, 3), hi100 = harm (4000.0, 100.0f, 3);
        const double hi50g = harm (4000.0, 50.0f, gloriaStep);
        std::printf ("sat (VCA): 200 Hz harmonics %.1f dB (clean) -> %.1f dB (dirty); 4 kHz %.1f (clean) -> %.1f (base) -> %.1f dB (dirty); 4 kHz base at GLORIA! %.1f dB\n",
                     low0, low100, hi0, hi50, hi100, hi50g);
        ok = ok && low100 - low0 < 6.0 && hi50 > hi0 + 10.0 && hi100 > hi50 + 6.0 && std::abs (hi50g - hi50) < 3.0;
    }

    // ---- Mix 0 %: the untouched input (Input +12, Hi Boost +8 are not in it) ----
    {
        auto p = make();
        set (*p, chId (0, ch::input), 12.0f);
        set (*p, chId (0, ch::hiBoost), 8.0f);
        set (*p, chId (0, ch::mix), 0.0f);
        const int lat = p->getLatencySamples();
        auto sig = [twoPi] (int i, float& l, float& r) { l = (float) (0.3 * std::sin (twoPi * 440.0 * i / fs)); r = (float) (0.2 * std::sin (twoPi * 3000.0 * i / fs)); };
        const auto o = run (*p, 0.5, sig);
        double err = 0;
        for (int i = 4000; i < 20000; ++i)
        {
            float l, r; sig (i - lat, l, r);
            err = std::max (err, (double) std::abs (o.getSample (0, i) - l));
            err = std::max (err, (double) std::abs (o.getSample (1, i) - r));
        }
        std::printf ("mix 0 %%: largest difference from the input (latency %d) %.5f\n", lat, err);
        ok = ok && err < 0.01;
    }

    // ---- M/S: mono in, the Side squashed hard and dirty: still mono ----
    {
        auto p = make();
        set (*p, id::mode, (float) midSide);
        set (*p, id::second, 1.0f);
        set (*p, id::link, 0.0f);
        set (*p, chId (1, ch::type), (float) fet);
        set (*p, chId (1, ch::ratio), (float) gloriaStep);
        set (*p, chId (1, ch::threshold), -40.0f);
        set (*p, chId (1, ch::sat), 100.0f);
        const auto o = run (*p, 0.5, tone (0.5, 300.0));
        double diff = 0;
        for (int i = 0; i < o.getNumSamples(); ++i) diff = std::max (diff, (double) std::abs (o.getSample (0, i) - o.getSample (1, i)));
        std::printf ("M/S, mono input: largest L-R difference %.6f\n", diff);
        ok = ok && diff < 1.0e-4;
    }

    // ---- link: offsets kept, end stops ----
    {
        GloriaCompProcessor p;
        set (p, id::link, 0.0f);
        set (p, chId (0, ch::threshold), -20.0f);
        set (p, chId (1, ch::threshold), -10.0f);   // 10 dB above
        set (p, id::link, 1.0f);
        auto* thr1 = p.apvts.getParameter (chId (0, ch::threshold));
        thr1->setValueNotifyingHost (thr1->convertTo0to1 (-15.0f));   // +5
        const float a = get (p, chId (1, ch::threshold));
        thr1->setValueNotifyingHost (thr1->convertTo0to1 (-2.0f));    // the other would be +8: stops at 0
        const float b = get (p, chId (1, ch::threshold));
        thr1->setValueNotifyingHost (thr1->convertTo0to1 (-25.0f));   // back down: offset comes back
        const float c = get (p, chId (1, ch::threshold));
        // stepped Ratio: step by step
        set (p, id::link, 0.0f);
        set (p, chId (0, ch::ratio), 1.0f); set (p, chId (1, ch::ratio), 3.0f);
        set (p, id::link, 1.0f);
        set (p, chId (0, ch::ratio), 2.0f);
        const float rr = get (p, chId (1, ch::ratio));
        std::printf ("link: second threshold -10 -> %.1f (want -5), at the end %.1f (want 0), back %.1f (want -15); ratio step 3 -> %.0f (want 4)\n",
                     a, b, c, rr);
        ok = ok && std::abs (a + 5.0f) < 0.15f && std::abs (b) < 0.15f && std::abs (c + 15.0f) < 0.15f && juce::roundToInt (rr) == 4;
    }

    // ---- presets ----
    {
        GloriaCompProcessor p;
        auto& pm = p.presets;
        const auto f = pm.fileFor ("Test/Vocal");
        f.deleteFile();
        set (p, id::mode, (float) midSide);
        set (p, id::second, 1.0f);
        set (p, id::link, 0.0f);
        set (p, chId (0, ch::type), (float) opto);
        set (p, chId (1, ch::type), (float) fet);
        set (p, chId (1, ch::ratio), (float) gloriaStep);
        set (p, chId (0, ch::threshold), -30.0f);
        set (p, id::link, 1.0f);
        const bool saved = pm.save ("Test/Vocal");
        set (p, id::link, 0.0f);
        set (p, chId (0, ch::threshold), -5.0f);
        set (p, chId (1, ch::type), (float) diode);
        set (p, id::active, 0.0f);
        set (p, id::link, 1.0f);
        const bool modified = pm.isModified();
        const float thr2Before = get (p, chId (1, ch::threshold));
        const bool loaded = pm.load (f);
        const bool recalled = std::abs (get (p, chId (0, ch::threshold)) + 30.0f) < 0.1f
                           && std::abs (get (p, chId (1, ch::threshold)) - thr2Before) < 0.1f   // link did not copy
                           && juce::roundToInt (get (p, chId (1, ch::type))) == fet
                           && juce::roundToInt (get (p, chId (1, ch::ratio))) == gloriaStep;
        const bool onKept = get (p, id::active) < 0.5f;
        pm.loadInit();
        const bool init = std::abs (get (p, chId (0, ch::threshold)) + 18.0f) < 0.1f && ! pm.isModified();
        pm.load (f);
        const bool deleted = pm.deleteCurrent() && ! f.existsAsFile();
        std::printf ("presets: saved %d, modified %d, loaded %d, recalled (link on, no copy) %d, on left alone %d, init %d, deleted %d\n",
                     saved, modified, loaded, recalled, onKept, init, deleted);
        ok = ok && saved && modified && loaded && recalled && onKept && init && deleted;
    }

    // ---- the second channel follows the mode (0.3): opens as a copy in dual mono / M/S, goes in stereo ----
    {
        auto p = make();
        set (*p, id::mode, (float) dualMono);
        set (*p, id::second, 0.0f);
        set (*p, id::link, 0.0f);
        set (*p, chId (0, ch::threshold), -27.0f);
        set (*p, chId (1, ch::threshold), -5.0f);
        set (*p, id::link, 1.0f);
        bool opened = false, copied = false, closed = false;
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
            opened = get (*p, id::second) > 0.5f && ed->getWidth() > 1000;
            copied = std::abs (get (*p, chId (1, ch::threshold)) + 27.0f) < 0.1f;
            save (*ed, out + "/gc_dual_mono.png");
        }
        set (*p, id::mode, (float) stereo);
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
            closed = get (*p, id::second) < 0.5f && ed->getWidth() < 700;
        }
        std::printf ("second channel: opens in dual mono %d (as a copy %d), goes in stereo %d\n", opened, copied, closed);
        ok = ok && opened && copied && closed;
    }

    // ---- pictures ----
    {
        auto p = make();
        run (*p, 0.3, tone (0.5, 200.0));
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
            save (*ed, out + "/gc_stereo.png");
        }
        set (*p, id::mode, (float) midSide);
        set (*p, id::second, 1.0f);
        set (*p, chId (0, ch::type), (float) opto);
        set (*p, chId (1, ch::type), (float) fet);
        set (*p, chId (1, ch::ratio), (float) gloriaStep);
        set (*p, chId (1, ch::sat), 80.0f);
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
            run (*p, 0.3, tone (0.5, 200.0));
            save (*ed, out + "/gc_mid_side.png");
        }
    }
    std::printf ("%s\n", ok ? "ALL CHECKS PASSED" : "SOME CHECKS FAILED");
    return ok ? 0 : 1;
}
