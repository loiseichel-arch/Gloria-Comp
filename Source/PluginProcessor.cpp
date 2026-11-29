#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace pid = params::id;

GloriaCompProcessor::GloriaCompProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "GloriaCompState", params::createLayout())
{
    presets.adoptOldFolder ("Gloria Comp");   // 0.1.0 was "Gloria Comp"
    presets.aroundLoad = [this] (const std::function<void()>& load) { LinkManager::Suspend s (link); load(); };

    auto get = [this] (const juce::String& p)
    {
        auto* v = apvts.getRawParameterValue (p);
        jassert (v != nullptr);
        return v;
    };

    raw.active = get (pid::active);
    raw.mode   = get (pid::mode);
    raw.second = get (pid::second);

    using namespace params;
    for (int c = 0; c < C; ++c)
    {
        auto& r = raw.ch[(size_t) c];
        r.type    = get (chId (c, ch::type));     r.input   = get (chId (c, ch::input));
        r.threshold = get (chId (c, ch::threshold)); r.ratio = get (chId (c, ch::ratio));
        r.attack  = get (chId (c, ch::attack));   r.release = get (chId (c, ch::release));
        r.hpf     = get (chId (c, ch::hpf));      r.tilt    = get (chId (c, ch::tilt));
        r.listen  = get (chId (c, ch::listen));   r.sat     = get (chId (c, ch::sat));
        r.hiBoost = get (chId (c, ch::hiBoost));  r.mix     = get (chId (c, ch::mix));
        r.output  = get (chId (c, ch::output));   r.autoGain = get (chId (c, ch::autoGain));
    }
}

bool GloriaCompProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void GloriaCompProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    numCh = juce::jlimit (1, 2, getTotalNumOutputChannels());
    const auto block = (juce::uint32) juce::jmax (1, samplesPerBlock);

    oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
        (size_t) numCh, (size_t) osOrder, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
    oversampling->initProcessing (block);
    osRate = sr * (double) (1 << osOrder);
    dryOs.setSize (numCh, (int) block * (1 << osOrder));

    for (auto& c : chans) c.prepare (osRate);
    lastMode = -1;

    const juce::dsp::ProcessSpec spec { sr, block, (juce::uint32) numCh };
    bypassMix.prepare (spec);
    bypassMix.setMixingRule (juce::dsp::DryWetMixingRule::linear);
    const float latency = oversampling->getLatencyInSamples();
    bypassMix.setWetLatency (latency);
    setLatencySamples (juce::roundToInt (latency));
    for (auto& m : grMeter) m.store (0.0f);
}

gcomp::Settings GloriaCompProcessor::readSettings (int c) const
{
    const auto& r = raw.ch[(size_t) c];
    gcomp::Settings s;
    s.type        = juce::jlimit (0, 4, juce::roundToInt (r.type->load()));
    s.inputDb     = r.input->load();
    s.thresholdDb = r.threshold->load();
    s.ratioStep   = juce::jlimit (0, params::gloriaStep, juce::roundToInt (r.ratio->load()));
    s.attackMs    = r.attack->load();
    s.releaseMs   = r.release->load();
    s.hpfHz       = r.hpf->load();
    s.tiltDb      = r.tilt->load();
    s.listen      = r.listen->load() > 0.5f;
    s.sat         = r.sat->load();
    s.hiBoostDb   = r.hiBoost->load();
    s.mix         = r.mix->load();
    s.outputDb    = r.output->load();
    s.autoMakeup  = r.autoGain->load() > 0.5f;
    return s;
}

void GloriaCompProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    for (auto c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);
    if (n == 0 || oversampling == nullptr)
        return;

    const int nch = juce::jmin (numCh, buffer.getNumChannels());
    const bool twoCh = nch == 2;
    juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) nch, (size_t) n);
    bypassMix.pushDrySamples (block);

    // ---- Settings of this block ----
    const int mode = twoCh ? juce::jlimit (0, 2, juce::roundToInt (raw.mode->load())) : (int) params::stereo;
    const bool own2 = twoCh && mode != params::stereo && raw.second->load() > 0.5f;   // second channel has its own settings
    if (mode != lastMode)
    {
        for (auto& c : chans) c.reset();   // the two paths change meaning (L/R <-> M/S)
        lastMode = mode;
    }
    const auto s0 = readSettings (0);
    chans[0].set (s0);
    if (twoCh) chans[1].set (own2 ? readSettings (1) : s0);

    // ---- Oversampled section ----
    auto up = oversampling->processSamplesUp (block);
    const int nOs = (int) up.getNumSamples();
    if (dryOs.getNumSamples() < nOs) dryOs.setSize (nch, nOs, false, false, true);
    for (int c = 0; c < nch; ++c)
        dryOs.copyFrom (c, 0, up.getChannelPointer ((size_t) c), nOs);

    float* io0 = up.getChannelPointer (0);
    float* io1 = twoCh ? up.getChannelPointer (1) : nullptr;
    const float* dry0 = dryOs.getReadPointer (0);
    const float* dry1 = twoCh ? dryOs.getReadPointer (1) : nullptr;
    const bool ms = twoCh && mode == params::midSide;
    const bool linkDetect = twoCh && mode == params::stereo;
    float grMax0 = 0.0f, grMax1 = 0.0f;

    for (int i = 0; i < nOs; ++i)
    {
        if (! twoCh)
        {
            const float xp = chans[0].pre (io0[i]);
            const float g = chans[0].computeGr (chans[0].level (xp));
            io0[i] = chans[0].post (xp, g, dry0[i]);
            grMax0 = juce::jmax (grMax0, g);
            continue;
        }

        float a = io0[i], b = io1[i], da = dry0[i], db = dry1[i];
        if (ms)
        {
            const float m = 0.5f * (a + b), s = 0.5f * (a - b);
            const float dm = 0.5f * (da + db), dsd = 0.5f * (da - db);
            a = m; b = s; da = dm; db = dsd;
        }

        const float xa = chans[0].pre (a), xb = chans[1].pre (b);
        float la = chans[0].level (xa), lb = chans[1].level (xb);
        if (linkDetect) la = lb = juce::jmax (la, lb);   // Stereo: one detector for both sides
        const float ga = chans[0].computeGr (la), gb = chans[1].computeGr (lb);
        float ya = chans[0].post (xa, ga, da), yb = chans[1].post (xb, gb, db);
        grMax0 = juce::jmax (grMax0, ga);
        grMax1 = juce::jmax (grMax1, gb);

        if (ms) { const float l = ya + yb, r = ya - yb; ya = l; yb = r; }
        io0[i] = ya;
        io1[i] = yb;
    }

    oversampling->processSamplesDown (block);

    // meters: the deepest since the window last looked
    auto peak = [] (std::atomic<float>& m, float v)
    {
        float cur = m.load();
        while (v > cur && ! m.compare_exchange_weak (cur, v)) {}
    };
    peak (grMeter[0], grMax0);
    peak (grMeter[1], twoCh ? grMax1 : grMax0);

    // ---- on / bypass: the dry signal only (delayed like the wet one, no click) ----
    const bool on = raw.active->load() > 0.5f;
    bypassMix.setWetMixProportion (on ? 1.0f : 0.0f);
    bypassMix.mixWetSamples (block);
}

void GloriaCompProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void GloriaCompProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            LinkManager::Suspend s (link);
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
        }
}

juce::AudioProcessorEditor* GloriaCompProcessor::createEditor()
{
    return new GloriaCompEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GloriaCompProcessor();
}
