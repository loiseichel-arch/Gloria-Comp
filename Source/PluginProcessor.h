#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <memory>
#include "dsp/Compressor.h"
#include "Parameters.h"
#include "LinkManager.h"
#include "PresetManager.h"

class GloriaCompProcessor : public juce::AudioProcessor
{
public:
    GloriaCompProcessor();
    ~GloriaCompProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    bool isMono() const { return getTotalNumOutputChannels() < 2; }

    // Gain reduction shown by each channel's meter (dB, the deepest since the
    // last read).
    float takeGr (int channel) { return grMeter[(size_t) channel].exchange (0.0f); }

    juce::AudioProcessorValueTreeState apvts;
    LinkManager link { apvts };
    // a preset recalls everything but "on"; link does not copy a preset's values to the other channel
    PresetManager presets { apvts, "Gloria Comp", { params::id::active } };

private:
    static constexpr int C = params::numChannels;
    static constexpr int osOrder = 2;            // 2^2 = 4x oversampling

    struct ChRaw
    {
        std::atomic<float> *type, *input, *threshold, *ratio, *attack, *release, *hpf, *tilt, *listen,
                           *sat, *hiBoost, *mix, *output, *autoGain;
    };
    struct Raw
    {
        std::atomic<float> *active, *mode, *second;
        std::array<ChRaw, C> ch {};
    } raw {};

    gcomp::Settings readSettings (int channel) const;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    std::array<gcomp::Channel, C> chans;
    juce::dsp::DryWetMixer<float> bypassMix { 4096 };   // "on": click-free bypass, delayed like the wet signal
    juce::AudioBuffer<float> dryOs;                      // the untouched signal, oversampled, for each channel's Mix
    std::array<std::atomic<float>, C> grMeter {};
    double sr = 44100.0, osRate = 176400.0;
    int numCh = 2;
    int lastMode = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GloriaCompProcessor)
};
