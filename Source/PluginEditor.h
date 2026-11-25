#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

namespace gd
{
// Paleta tomada del logo de Nazari Software
namespace colours
{
    const juce::Colour background  { 0xff12141b };
    const juce::Colour panel       { 0xff1a1d27 };
    const juce::Colour panelLight  { 0xff242836 };
    const juce::Colour outline     { 0xff2e3344 };
    const juce::Colour teal        { 0xff2fa39a };
    const juce::Colour blue        { 0xff3d4f9e };
    const juce::Colour purple      { 0xff8b5cb4 };
    const juce::Colour text        { 0xffe8eaf2 };
    const juce::Colour textDim     { 0xff8a90a6 };
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

//==============================================================================
class CurveDisplay : public juce::Component
{
public:
    explicit CurveDisplay (GainDuckAudioProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void refresh();
private:
    GainDuckAudioProcessor& proc;
    float phase = -1.0f, gain = 1.0f;
};

//==============================================================================
class CurveSelector : public juce::Component
{
public:
    explicit CurveSelector (GainDuckAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void refresh();
private:
    juce::Rectangle<float> cellBounds (int index) const;
    int indexAt (juce::Point<float>) const;
    GainDuckAudioProcessor& proc;
    juce::RangedAudioParameter* param;
    int selected = 0, hovered = -1;
};

//==============================================================================
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& title);
    void resized() override;
    void paint (juce::Graphics&) override;
    juce::Slider slider;
private:
    juce::String title;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

class Selector : public juce::Component
{
public:
    Selector (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& title);
    void resized() override;
    void paint (juce::Graphics&) override;
    juce::ComboBox box;
private:
    juce::String title;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};
} // namespace gd

//==============================================================================
class GainDuckAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     private juce::Timer
{
public:
    explicit GainDuckAudioProcessorEditor (GainDuckAudioProcessor&);
    ~GainDuckAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    GainDuckAudioProcessor& proc;
    gd::LookAndFeel lnf;
    juce::Image logo, titleImage, companyImage;

    gd::CurveDisplay  display;
    gd::CurveSelector selector;

    gd::Selector triggerSel, rateSel, bandSel;
    gd::Knob depthKnob, lengthKnob, smoothKnob, offsetKnob, thresholdKnob, crossoverKnob, outputKnob;

    juce::String statusText;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GainDuckAudioProcessorEditor)
};
