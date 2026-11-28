// ChannelPanel.h
// One channel of Gloria Comp. The two channels use this same panel, so they
// look exactly alike:
//   name + gain reduction meter
//   the five types, and a line about the chosen one
//   Input  Threshold  Ratio  Attack  Release
//   side-chain: HPF Tilt (listen) | colour: Sat Hi Boost | output: Mix Output (auto make-up)

#pragma once

#include "Components.h"
#include "../Parameters.h"

class ChannelPanel : public juce::Component
{
public:
    ChannelPanel (juce::AudioProcessorValueTreeState& state, int channelIndex)
        : index (channelIndex),
          types (*state.getParameter (params::chId (channelIndex, params::ch::type)), params::typeNames()),
          typeParam (state.getParameter (params::chId (channelIndex, params::ch::type)))
    {
        using namespace params;
        input.attach     (state, chId (index, ch::input));
        threshold.attach (state, chId (index, ch::threshold));
        ratio.attach     (state, chId (index, ch::ratio));
        attack.attach    (state, chId (index, ch::attack));
        release.attach   (state, chId (index, ch::release));
        hpf.attach       (state, chId (index, ch::hpf));
        tilt.attach      (state, chId (index, ch::tilt));
        sat.attach       (state, chId (index, ch::sat));
        hiBoost.attach   (state, chId (index, ch::hiBoost));
        mix.attach       (state, chId (index, ch::mix));
        output.attach    (state, chId (index, ch::output));
        listen.attach    (state, chId (index, ch::listen));
        autoMakeup.attach (state, chId (index, ch::autoGain));

        ratio.slider.setTooltip ("ratio; last step = GLORIA! (alt-click to reset)");
        sat.slider.setTooltip ("sat: left = clean, middle = the type's own colour, right = dirty (alt-click to reset)");
        hiBoost.slider.setTooltip ("hi boost: air shelf at 18 kHz, gentle slope, before the compressor (alt-click to reset)");
        hpf.slider.setTooltip ("side-chain high-pass: the low end stops pumping (alt-click to reset)");
        tilt.slider.setTooltip ("side-chain tilt: + reacts more to highs, - more to lows (alt-click to reset)");
        listen.setTooltip ("hear the side-chain (alt-click to reset)");
        autoMakeup.setTooltip ("brings the level back up after the compression (alt-click to reset)");

        addAndMakeVisible (types);
        for (auto* k : knobs()) addAndMakeVisible (k);
        addAndMakeVisible (listen);
        addAndMakeVisible (autoMakeup);
    }

    void setTitle (const juce::String& name, const juce::String& note)
    {
        if (name == title && note == subtitle) return;
        title = name; subtitle = note;
        repaint (0, 0, getWidth(), 48);
    }

    // Called by the window ~30 times a second.
    void refresh (float grDb)
    {
        // meter: jumps up, falls back at ~24 dB/s
        shownGr = grDb >= shownGr ? grDb : juce::jmax (grDb, shownGr - 0.8f);
        if (std::abs (shownGr - paintedGr) > 0.05f)
        {
            paintedGr = shownGr;
            repaint (meterArea().expanded (4).withRight (getWidth()));
        }
        const int t = juce::roundToInt (paramValue (typeParam));
        if (t != shownType) { shownType = t; repaint (0, 86, getWidth(), 24); }
    }

    void paint (juce::Graphics& g) override
    {
        using namespace sketch;
        const auto r = getLocalBounds().toFloat().reduced (2.0f);
        box (g, r, 4100 + (uint32_t) index, colour::knob, 2.2f);

        // Name.
        g.setColour (colour::ink);
        g.setFont (fonts->title (32.0f));
        const float wName = juce::GlyphArrangement::getStringWidth (fonts->title (32.0f), title);
        g.drawText (title, juce::Rectangle<float> (18.0f, 8.0f, wName + 6.0f, 36.0f), juce::Justification::centredLeft, false);
        g.setColour (colour::soft);
        g.setFont (fonts->hand (14.0f));
        g.drawText (subtitle, juce::Rectangle<float> (26.0f + wName, 12.0f, 200.0f, 30.0f), juce::Justification::centredLeft, false);

        // Gain reduction meter: a bar filling from the right, 0 to -20 dB.
        const auto m = meterArea().toFloat();
        g.setColour (colour::soft);
        g.setFont (fonts->hand (13.0f));
        g.drawText ("GR", juce::Rectangle<float> (m.getX() - 30.0f, m.getY() - 4.0f, 26.0f, m.getHeight() + 8.0f),
                    juce::Justification::centredRight, false);
        g.setColour (colour::paper);
        g.fillRoundedRectangle (m, 5.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, paintedGr / 20.0f);
        if (frac > 0.0f)
        {
            g.setColour (colour::accent);
            g.fillRoundedRectangle (m.withLeft (m.getRight() - m.getWidth() * frac), 5.0f);
        }
        stroke (g, rectStroke (m, 4200 + (uint32_t) index, 0.4f, 1.0f), 1.6f);
        for (float db : { 3.0f, 6.0f, 10.0f })
        {
            const float x = m.getRight() - m.getWidth() * db / 20.0f;
            g.setColour (colour::ink.withAlpha (0.35f));
            g.fillRect (x, m.getBottom() - 4.0f, 1.2f, 4.0f);
        }
        g.setColour (colour::soft);
        g.drawText (paintedGr < 0.05f ? juce::String ("0 dB") : "-" + juce::String (paintedGr, 1) + " dB",
                    juce::Rectangle<float> (m.getRight() + 6.0f, m.getY() - 4.0f, 60.0f, m.getHeight() + 8.0f),
                    juce::Justification::centredLeft, false);

        // About the type.
        g.setColour (colour::soft);
        g.setFont (fonts->hand (14.0f));
        g.drawText (params::typeLine (juce::roundToInt (paramValue (typeParam))), juce::Rectangle<float> (18.0f, 88.0f, (float) getWidth() - 36.0f, 20.0f),
                    juce::Justification::centredLeft, false);

        // Dashed line, then the group titles.
        juce::Path sep, dashed;
        sep.startNewSubPath (16.0f, (float) sepY); sep.lineTo ((float) getWidth() - 16.0f, (float) sepY);
        const float dashes[] = { 3.0f, 4.0f };
        juce::PathStrokeType (1.5f).createDashedStroke (dashed, sep, dashes, 2);
        g.setColour (colour::ink.withAlpha (0.35f));
        g.fillPath (dashed);

        // thin dashed lines between the groups
        for (int i = 1; i < 3; ++i)
        {
            juce::Path v, vd;
            const float x = (float) group (i).getX() - 6.0f;
            v.startNewSubPath (x, (float) sepY + 12.0f); v.lineTo (x, (float) getHeight() - 16.0f);
            juce::PathStrokeType (1.3f).createDashedStroke (vd, v, dashes, 2);
            g.setColour (colour::ink.withAlpha (0.25f));
            g.fillPath (vd);
        }

        g.setColour (colour::ink);
        g.setFont (fonts->title (23.0f));
        for (int i = 0; i < 3; ++i)
        {
            const auto gr = group (i);
            g.drawText (juce::StringArray { "side-chain", "colour", "output" }[i],
                        juce::Rectangle<float> ((float) gr.getX() + 4.0f, (float) sepY + 4.0f, 110.0f, 28.0f),
                        juce::Justification::centredLeft, false);
        }
    }

    void resized() override
    {
        types.setBounds (14, 50, getWidth() - 28, 32);

        // Row 1: the compressor.
        const int k1 = SketchKnob::heightFor (big);
        const int slot = (getWidth() - 28) / 5;
        SketchKnob* row1[] = { &input, &threshold, &ratio, &attack, &release };
        for (int i = 0; i < 5; ++i)
            row1[i]->setBounds (14 + i * slot, 114, slot, k1);

        // Row 2: three groups of two knobs.
        const int k2 = SketchKnob::heightFor (small), y2 = sepY + 36;
        SketchKnob* row2[] = { &hpf, &tilt, &sat, &hiBoost, &mix, &output };
        for (int i = 0; i < 3; ++i)
        {
            const auto gr = group (i);
            const int w = gr.getWidth() / 2;
            row2[2 * i]->setBounds (gr.getX(), y2, w, k2);
            row2[2 * i + 1]->setBounds (gr.getX() + w, y2, gr.getWidth() - w, k2);
        }
        listen.setBounds     (group (0).getX() + 94, sepY + 6, 94, 26);
        autoMakeup.setBounds (group (2).getRight() - 150, sepY + 6, 150, 26);
    }

    static constexpr int preferredWidth = 600, preferredHeight = 344;

private:
    static constexpr int big = 54, small = 44, sepY = 214;

    juce::Rectangle<int> meterArea() const { return { getWidth() - 18 - 56 - 170, 18, 170, 14 }; }

    // side-chain | colour | output
    juce::Rectangle<int> group (int i) const
    {
        const int x0 = 16, w = getWidth() - 32;
        const int w0 = w * 35 / 100, w1 = w * 28 / 100, w2 = w - w0 - w1;
        if (i == 0) return { x0, sepY, w0, 120 };
        if (i == 1) return { x0 + w0, sepY, w1, 120 };
        return { x0 + w0 + w1, sepY, w2, 120 };
    }

    std::array<SketchKnob*, 11> knobs()
    {
        return { &input, &threshold, &ratio, &attack, &release, &hpf, &tilt, &sat, &hiBoost, &mix, &output };
    }

    int index;
    ChoiceSelector types;
    juce::RangedAudioParameter* typeParam;
    SketchKnob input { "Input", big }, threshold { "Threshold", big }, ratio { "Ratio", big },
               attack { "Attack", big }, release { "Release", big };
    SketchKnob hpf { "HPF", small }, tilt { "Tilt", small }, sat { "Sat", small }, hiBoost { "Hi Boost", small },
               mix { "Mix", small }, output { "Output", small };
    PillToggle listen { "listen", false }, autoMakeup { "auto make-up", true };

    juce::String title, subtitle;
    float shownGr = 0.0f, paintedGr = 0.0f;
    int shownType = -1;
    juce::SharedResourcePointer<sketch::Fonts> fonts;
};
