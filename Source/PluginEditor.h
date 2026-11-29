#pragma once

#include "PluginProcessor.h"
#include "ui/SketchLookAndFeel.h"
#include "ui/Components.h"
#include "ui/ChannelPanel.h"
#include "ui/PresetBar.h"
#include "ui/Patina.h"

// "show Side >" / "< hide Side": a hand-drawn text button.
class SketchTextButton : public juce::Button
{
public:
    SketchTextButton() : juce::Button ("show") {}

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto r = getLocalBounds().toFloat().reduced (2.0f);
        const bool on = isEnabled();
        sketch::box (g, r, 5150, over && on ? sketch::colour::tint : sketch::colour::knob, 1.8f);
        g.setColour (on ? sketch::colour::ink : sketch::colour::soft.withAlpha (0.6f));
        g.setFont (fonts->hand (15.0f));
        g.drawText (getButtonText(), r, juce::Justification::centred, false);
    }

private:
    juce::SharedResourcePointer<sketch::Fonts> fonts;
};

class GloriaCompEditor : public juce::AudioProcessorEditor,
                         private juce::Timer
{
public:
    explicit GloriaCompEditor (GloriaCompProcessor&);
    ~GloriaCompEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics& g) override { patina.draw (g, getWidth(), getHeight()); }
    void resized() override;

private:
    void timerCallback() override;
    void updateLayout (bool force);
    void toggleSecond();

    static constexpr int pad = 20, gap = 16, panelY = 150;
    static constexpr int W1 = pad * 2 + ChannelPanel::preferredWidth;
    static constexpr int W2 = pad * 2 + ChannelPanel::preferredWidth * 2 + gap;
    static constexpr int H = panelY + ChannelPanel::preferredHeight + 22;

    GloriaCompProcessor& proc;
    SketchLookAndFeel laf;
    juce::SharedResourcePointer<sketch::Fonts> fonts;
    juce::TooltipWindow tooltips { this, 600 };
    sketch::Patina patina { 0x436F6D70 };   // GloriaComp's own wear

    ResetToggle onSwitch { "on", true };
    PresetBar presetBar;
    ChoiceSelector modeSelector;
    SketchTextButton showButton;
    PillToggle linkButton { "link", true };
    ChannelPanel panel1, panel2;

    int shownMode = -1;
    bool shownSecond = false, shownMono = false, shownOn = true, first = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GloriaCompEditor)
};
