// Parameters.h
// Every automatable parameter of GloriaComp, in one place.
//
// Two identical channels: "c1_..." (L, Mid, or both sides in Stereo) and
// "c2_..." (R or Side, used when the second channel is shown).

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <cmath>

namespace params
{

inline constexpr int numChannels = 2;

// ---- Global IDs ----
namespace id
{
    inline constexpr const char* active = "active";   // On / bypass of the whole plugin
    inline constexpr const char* mode   = "mode";     // Dual mono / Stereo / M/S
    inline constexpr const char* second = "second";   // second channel shown (own settings): follows the mode since 0.3 (dual mono / M/S)
    inline constexpr const char* link   = "link";     // the two channels move together, offsets kept
}

// ---- Per channel IDs: "c1_ratio", "c2_ratio", ... ----
namespace ch
{
    inline constexpr const char* type      = "type";
    inline constexpr const char* input     = "input";
    inline constexpr const char* threshold = "threshold";
    inline constexpr const char* ratio     = "ratio";
    inline constexpr const char* attack    = "attack";
    inline constexpr const char* release   = "release";
    inline constexpr const char* hpf       = "hpf";       // side-chain high-pass
    inline constexpr const char* tilt      = "tilt";      // side-chain tilt
    inline constexpr const char* listen    = "listen";    // hear the side-chain
    inline constexpr const char* sat       = "sat";       // tube saturation of the highs: 0 clean .. 50 base .. 100 dirty
    inline constexpr const char* hiBoost   = "hiBoost";   // 18 kHz shelf, before the compressor
    inline constexpr const char* mix       = "mix";
    inline constexpr const char* output    = "output";
    inline constexpr const char* autoGain  = "autoMakeup";

    inline constexpr std::array<const char*, 14> all { type, input, threshold, ratio, attack, release, hpf, tilt,
                                                       listen, sat, hiBoost, mix, output, autoGain };
    // moved together by Link (not the type, nor the switches)
    inline constexpr std::array<const char*, 11> linked { input, threshold, ratio, attack, release, hpf, tilt,
                                                          sat, hiBoost, mix, output };
}

inline juce::String chId (int channel, const char* name)   // channel 0..1
{
    return "c" + juce::String (channel + 1) + "_" + name;
}

// Stored as an index: renaming keeps old sessions working.
inline juce::StringArray typeNames()  { return { "DIODE", "VCA", "FET", "OPTO", "VARI-MU" }; }
inline juce::StringArray modeNames()  { return { "Dual mono", "Stereo", "M/S" }; }
enum Mode { dualMono = 0, stereo = 1, midSide = 2 };

// Ratio steps; the last one is the GLORIA! mode.
inline constexpr std::array<float, 7> ratioValues { 1.5f, 2.0f, 3.0f, 4.0f, 6.0f, 10.0f, 20.0f };
inline constexpr int gloriaStep = (int) ratioValues.size();
inline juce::StringArray ratioNames() { return { "1.5:1", "2:1", "3:1", "4:1", "6:1", "10:1", "20:1", "GLORIA!" }; }

// One line about each type (under the type row).
inline juce::String typeLine (int t)
{
    switch (t)
    {
        case 0:  return "DIODE - thick and soft, rounded lows, rich harmonics";
        case 1:  return "VCA - dry and punchy, hard knee, transients pushed forward";
        case 2:  return "FET - aggressive and fast, a gritty edge";
        case 3:  return "OPTO - smooth and slow, release that remembers, softened top";
        default: return "VARI-MU - warm tube glue, ratio rises the harder you push";
    }
}

// ---- Value formatting (English only) ----
inline juce::String fmtHzValue (float v)
{
    if (v >= 1000.0f)
    {
        const float k = v / 1000.0f;
        return juce::String (k, k < 10.0f ? 2 : 1).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + " kHz";
    }
    return juce::String (juce::roundToInt (v)) + " Hz";
}
inline juce::String fmtHpf (float v, int)  { return v <= 20.5f ? "Off" : fmtHzValue (v); }
inline juce::String fmtPct (float v, int)  { return juce::String (juce::roundToInt (v)) + "%"; }
inline juce::String fmtDb (float v, int)
{
    const float r = std::round (v * 10.0f) / 10.0f;
    if (std::abs (r) < 0.05f) return "0 dB";
    return (r > 0.0f ? "+" : "") + juce::String (r, 1) + " dB";
}
inline juce::String fmtMs (float v, int)
{
    if (v < 1.0f)    return juce::String (juce::roundToInt (v * 1000.0f)) + " us";
    if (v < 10.0f)   return juce::String (v, 1) + " ms";
    if (v < 1000.0f) return juce::String (juce::roundToInt (v)) + " ms";
    return juce::String (v / 1000.0f, 2) + " s";
}
inline juce::String fmtSat (float v, int)
{
    const int r = juce::roundToInt ((v - 50.0f) * 2.0f);
    if (v < 0.5f)   return "clean";
    if (v > 99.5f)  return "dirty";
    if (r == 0)     return "base";
    return (r > 0 ? "+" : "") + juce::String (r);
}

// Range that moves evenly on a log scale.
inline juce::NormalisableRange<float> logRange (float lo, float hi)
{
    return { lo, hi,
             [] (float s, float e, float n) { return s * std::pow (e / s, n); },
             [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
             [] (float s, float e, float v) { return juce::jlimit (s, e, v); } };
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto addFloat = [&] (const String& pid, const String& name, NormalisableRange<float> range, float def,
                         String (*fmt) (float, int), const char* unit)
    {
        layout.add (std::make_unique<AudioParameterFloat> (
            ParameterID { pid, 1 }, name, range, def,
            AudioParameterFloatAttributes().withStringFromValueFunction (fmt).withLabel (unit)));
    };
    auto addBool = [&] (const String& pid, const String& name, bool def)
    {
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { pid, 1 }, name, def));
    };

    addBool (id::active, "On", true);
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id::mode, 1 }, "Mode", modeNames(), stereo));
    addBool (id::second, "Second Channel", false);
    addBool (id::link,   "Link Parameters", true);

    for (int c = 0; c < numChannels; ++c)
    {
        auto n = [c] (const char* name) { return String (c == 0 ? "1 " : "2 ") + name; };
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { chId (c, ch::type), 1 }, n ("Type"), typeNames(), 1));
        addFloat (chId (c, ch::input),     n ("Input"),     NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, fmtDb, "dB");
        addFloat (chId (c, ch::threshold), n ("Threshold"), NormalisableRange<float> (-48.0f, 0.0f, 0.1f), -18.0f, fmtDb, "dB");
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { chId (c, ch::ratio), 1 }, n ("Ratio"), ratioNames(), 3));
        addFloat (chId (c, ch::attack),    n ("Attack"),    logRange (0.05f, 200.0f), 10.0f, fmtMs, "ms");
        addFloat (chId (c, ch::release),   n ("Release"),   logRange (20.0f, 3000.0f), 200.0f, fmtMs, "ms");
        addFloat (chId (c, ch::hpf),       n ("SC HPF"),    logRange (20.0f, 500.0f), 20.0f, fmtHpf, "Hz");
        addFloat (chId (c, ch::tilt),      n ("SC Tilt"),   NormalisableRange<float> (-6.0f, 6.0f, 0.1f), 0.0f, fmtDb, "dB");
        addBool  (chId (c, ch::listen),    n ("SC Listen"), false);
        addFloat (chId (c, ch::sat),       n ("Sat"),       NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, fmtSat, "");
        addFloat (chId (c, ch::hiBoost),   n ("Hi Boost"),  NormalisableRange<float> (0.0f, 8.0f, 0.1f), 0.0f, fmtDb, "dB");
        addFloat (chId (c, ch::mix),       n ("Mix"),       NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, fmtPct, "%");
        addFloat (chId (c, ch::output),    n ("Output"),    NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f, fmtDb, "dB");
        addBool  (chId (c, ch::autoGain),  n ("Auto Make-up"), true);
    }
    return layout;
}

} // namespace params
