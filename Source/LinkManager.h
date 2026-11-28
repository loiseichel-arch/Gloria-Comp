// LinkManager.h
// "link": the two channels move together. Turning a knob on one channel moves
// the same knob on the other one by the same amount (on the knob's own
// course), from its own value, so the offset between them is kept.
// A knob that hits its end stops there while the other carries on; the
// offset comes back when you turn back (the follower remembers where it
// "should" be).
// Linked: every knob (not the type, not the listen / auto make-up switches).
// Only gestures made in the interface are passed on (host automation is
// left alone, it already holds both channels' own curves).

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include "Parameters.h"

class LinkManager : private juce::AudioProcessorParameter::Listener
{
public:
    explicit LinkManager (juce::AudioProcessorValueTreeState& s)
    {
        linkOn = s.getRawParameterValue (params::id::link);
        for (int c = 0; c < C; ++c)
            for (int n = 0; n < N; ++n)
            {
                auto* p = s.getParameter (params::chId (c, params::ch::linked[(size_t) n]));
                param[(size_t) c][(size_t) n] = p;
                p->addListener (this);
            }
        resync();
    }

    ~LinkManager() override
    {
        for (auto& row : param)
            for (auto* p : row) p->removeListener (this);
    }

    // While alive, changes are not passed on (presets, copying a channel...).
    struct Suspend
    {
        explicit Suspend (LinkManager& m) : lm (m) { ++lm.suspended; }
        ~Suspend() { lm.resync(); --lm.suspended; }
        LinkManager& lm;
    };

private:
    static constexpr int C = params::numChannels, N = (int) params::ch::linked.size();

    bool active() const
    {
        return linkOn->load() > 0.5f && suspended.load() == 0
            && juce::MessageManager::existsAndIsCurrentThread();
    }

    bool find (int index, int& c, int& n) const
    {
        for (c = 0; c < C; ++c)
            for (n = 0; n < N; ++n)
                if (param[(size_t) c][(size_t) n]->getParameterIndex() == index) return true;
        return false;
    }

    void resync()
    {
        for (int c = 0; c < C; ++c)
            for (int n = 0; n < N; ++n)
            {
                const float v = param[(size_t) c][(size_t) n]->getValue();
                actual[(size_t) c][(size_t) n].store (v);
                virt[(size_t) c][(size_t) n].store (v);
            }
    }

    // All in the 0..1 course of each knob (so log knobs keep their ratio and
    // the stepped Ratio moves step by step).
    void parameterValueChanged (int index, float newValue) override
    {
        int c = 0, n = 0;
        if (! find (index, c, n)) return;
        if (propagating) return;   // our own move of the follower: its virtual place is already set

        const float delta = newValue - actual[(size_t) c][(size_t) n].load();
        actual[(size_t) c][(size_t) n].store (newValue);
        virt[(size_t) c][(size_t) n].store (newValue);   // moved directly: it is where it is

        if (! active() || std::abs (delta) < 1.0e-6f) return;

        propagating = true;
        const int o = 1 - c;
        auto* q = param[(size_t) o][(size_t) n];
        const float v = virt[(size_t) o][(size_t) n].load() + delta;
        virt[(size_t) o][(size_t) n].store (v);
        const float clamped = juce::jlimit (0.0f, 1.0f, v);
        q->setValueNotifyingHost (clamped);
        actual[(size_t) o][(size_t) n].store (q->getValue());
        propagating = false;
    }

    // Open / close the follower's gesture too, so hosts record it.
    void parameterGestureChanged (int index, bool starting) override
    {
        int c = 0, n = 0;
        if (propagating || ! find (index, c, n)) return;
        if (starting && ! active()) return;

        const int o = 1 - c;
        auto& open = gestureOpen[(size_t) o][(size_t) n];
        auto* q = param[(size_t) o][(size_t) n];
        if (starting && ! open) { propagating = true; q->beginChangeGesture(); propagating = false; open = true; }
        if (! starting && open) { propagating = true; q->endChangeGesture();   propagating = false; open = false; }
    }

    std::atomic<float>* linkOn = nullptr;
    std::array<std::array<juce::RangedAudioParameter*, N>, C> param {};
    std::array<std::array<std::atomic<float>, N>, C> actual {}, virt {};
    std::array<std::array<bool, N>, C> gestureOpen {};
    std::atomic<int> suspended { 0 };
    std::atomic<bool> propagating { false };   // set on the message thread only
};
