#include "PluginEditor.h"

using namespace sketch;
namespace pid = params::id;

GloriaCompEditor::GloriaCompEditor (GloriaCompProcessor& p)
    : AudioProcessorEditor (&p), proc (p), presetBar (p.presets),
      modeSelector (*p.apvts.getParameter (pid::mode), params::modeNames(), true),
      panel1 (p.apvts, 0), panel2 (p.apvts, 1)
{
    setLookAndFeel (&laf);
    auto& st = proc.apvts;

    onSwitch.attach (st, pid::active);
    onSwitch.setTooltip ("plugin on / bypass (alt-click to reset)");
    addAndMakeVisible (onSwitch);
    addAndMakeVisible (presetBar);

    addAndMakeVisible (modeSelector);

    linkButton.attach (st, pid::link);
    linkButton.setTooltip ("the settings of the two channels move together, keeping their offsets (alt-click to reset)");
    addChildComponent (linkButton);

    addAndMakeVisible (panel1);
    addChildComponent (panel2);

    updateLayout (true);
    startTimerHz (30);
}

GloriaCompEditor::~GloriaCompEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

// The second channel (R / Side) follows the mode: shown in dual mono and M/S,
// hidden in stereo. When it appears it starts as a copy of the first (so the
// sound does not jump), then has its own settings. Back in stereo it goes,
// and the next time it starts from a fresh copy again.
void GloriaCompEditor::syncSecond (bool mono, int mode)
{
    if (mono) return;   // a mono track: nothing to show
    auto& st = proc.apvts;
    const bool open = paramValue (st.getParameter (pid::second)) > 0.5f;
    const bool want = mode != params::stereo;
    if (want == open) return;
    if (want)
    {
        LinkManager::Suspend noLink (proc.link);
        for (auto* name : params::ch::all)
            setParam (st.getParameter (params::chId (1, name)),
                      paramValue (st.getParameter (params::chId (0, name))));
    }
    setParam (st.getParameter (pid::second), want ? 1.0f : 0.0f);
}

void GloriaCompEditor::updateLayout (bool force)
{
    auto& st = proc.apvts;
    const bool mono = proc.isMono();
    const int mode = mono ? (int) params::stereo : juce::roundToInt (paramValue (st.getParameter (pid::mode)));
    syncSecond (mono, mode);
    const bool canOpen = ! mono && mode != params::stereo;
    const bool second = canOpen && paramValue (st.getParameter (pid::second)) > 0.5f;
    if (! force && mode == shownMode && second == shownSecond && mono == shownMono)
        return;
    shownMode = mode; shownSecond = second; shownMono = mono;

    const juce::String other = mode == params::midSide ? "Side" : "R";
    if (mono)                          panel1.setTitle ("Mono", {});
    else if (mode == params::stereo)   panel1.setTitle ("Stereo", "one detector for both sides");
    else if (second)                   panel1.setTitle (mode == params::midSide ? "Mid" : "L", {});
    else                               panel1.setTitle (mode == params::midSide ? "Mid / Side" : "L / R", "same settings, each its own detector");
    panel2.setTitle (other, {});

    modeSelector.setEnabled (! mono);
    modeSelector.setAlpha (mono ? 0.4f : 1.0f);
    linkButton.setVisible (second);
    panel2.setVisible (second);

    const int w = second ? W2 : W1;
    if (getWidth() != w || getHeight() != H) setSize (w, H);
    else resized();
    repaint();
}

void GloriaCompEditor::timerCallback()
{
    updateLayout (false);

    const float g0 = proc.takeGr (0), g1 = proc.takeGr (1);
    panel1.refresh (shownSecond ? g0 : juce::jmax (g0, g1));
    if (shownSecond) panel2.refresh (g1);

    // Bypassed: the channels fade back.
    const bool on = onSwitch.getToggleState();
    if (on != shownOn || first)
    {
        shownOn = on; first = false;
        panel1.setAlpha (on ? 1.0f : 0.45f);
        panel2.setAlpha (on ? 1.0f : 0.45f);
    }
}

void GloriaCompEditor::paint (juce::Graphics& g)
{
    const float W = (float) getWidth();
    g.fillAll (colour::paper);
    stroke (g, rectStroke ({ 7.0f, 7.0f, W - 14.0f, (float) H - 14.0f }, 11, 1.0f, 3.0f), 2.4f);

    // Logo: GloriaComp, "Gloria" in ink and "Comp" in red, slightly tilted.
    {
        const auto font = fonts->title (52.0f);
        const float w1 = juce::GlyphArrangement::getStringWidth (font, "Gloria");
        juce::Graphics::ScopedSaveState save (g);
        g.addTransform (juce::AffineTransform::rotation (-0.03f, (float) pad, 44.0f));
        g.setFont (font);
        g.setColour (colour::ink);
        g.drawText ("Gloria", juce::Rectangle<float> ((float) pad, 14.0f, w1 + 4.0f, 56.0f), juce::Justification::centredLeft, false);
        g.setColour (colour::accent);
        g.drawText ("Comp", juce::Rectangle<float> ((float) pad + w1, 14.0f, 200.0f, 56.0f), juce::Justification::centredLeft, false);
    }
    g.setColour (colour::soft);
    g.setFont (fonts->hand (14.0f));
    g.drawText ("Planet Gloria", juce::Rectangle<float> (W - (float) pad - 160.0f, 12.0f, 160.0f, 18.0f),
                juce::Justification::centredRight, false);
}

void GloriaCompEditor::resized()
{
    const int W = getWidth();

    onSwitch.setBounds (W - pad - 80, 34, 80, 30);
    presetBar.setBounds (pad, 74, 440, 30);

    const int selW = modeSelector.idealWidth();
    modeSelector.setBounds (pad, 112, selW, 30);
    linkButton.setBounds (modeSelector.getRight() + 14, 111, 190, 32);

    panel1.setBounds (pad, panelY, ChannelPanel::preferredWidth, ChannelPanel::preferredHeight);
    panel2.setBounds (pad + ChannelPanel::preferredWidth + gap, panelY, ChannelPanel::preferredWidth, ChannelPanel::preferredHeight);
}
