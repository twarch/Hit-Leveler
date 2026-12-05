#pragma once
#include "PluginProcessor.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace hlcol
{
const juce::Colour bg      { 0xff14161a };
const juce::Colour panel   { 0xff1c1f25 };
const juce::Colour panelHi { 0xff262a32 };
const juce::Colour text    { 0xffe1e5ec };
const juce::Colour dim     { 0xff8b919e };
const juce::Colour green   { 0xff4ade80 };
const juce::Colour orange  { 0xfff5a524 };
const juce::Colour red     { 0xffef5350 };
const juce::Colour grey    { 0xff5d6475 };
const juce::Colour blue    { 0xff5aa9ff };
}

// Potards : arc de valeur colore + corps sombre
class KnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    KnobLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

// Scope defilant : niveau avant/apres traitement, lignes de seuil, courbe de gain
class ScopeComponent : public juce::Component, private juce::Timer
{
public:
    explicit ScopeComponent (HitLevelerAudioProcessor&);
    ~ScopeComponent() override { stopTimer(); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override { repaint(); }
    void drawThresholdLine (juce::Graphics&, juce::Rectangle<float> wave, const char* id,
                            const char* label, juce::Colour c);

    HitLevelerAudioProcessor& proc;
};

class HitLevelerAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit HitLevelerAudioProcessorEditor (HitLevelerAudioProcessor&);
    ~HitLevelerAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        int row = 0;
    };

    void addKnob (const char* id, const char* name, juce::Colour accent, int row);

    HitLevelerAudioProcessor& proc;
    KnobLookAndFeel laf;
    ScopeComponent scope;
    std::vector<std::unique_ptr<Knob>> knobs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HitLevelerAudioProcessorEditor)
};
