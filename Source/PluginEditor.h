#pragma once
#include "PluginProcessor.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace hlcol
{
const juce::Colour bg        { 0xff14161a };
const juce::Colour bgTop     { 0xff171a20 };
const juce::Colour bgBottom  { 0xff0f1114 };
const juce::Colour bar       { 0xff13161b };
const juce::Colour panel     { 0xff171a20 };
const juce::Colour border    { 0xff23272f };
const juce::Colour control   { 0xff1a1d23 };
const juce::Colour controlBd { 0xff2a2f38 };
const juce::Colour controlOn { 0xff2b313c };
const juce::Colour text      { 0xffe8ebf0 };
const juce::Colour textBright{ 0xfff4f6fa };
const juce::Colour dim       { 0xff8a92a0 };
const juce::Colour faint     { 0xff6f7787 };
const juce::Colour teal      { 0xff3ee6c4 };
const juce::Colour amber     { 0xfff5b544 };
const juce::Colour coral     { 0xffff7a6b };
const juce::Colour steel     { 0xff7d93c9 };
const juce::Colour violet    { 0xffa99dff };
const juce::Colour plotBg    { 0xff0b0d11 };
const juce::Colour plotBd    { 0xff20242b };
const juce::Colour inFill    { 0xff262d3c };
const juce::Colour outFill   { 0xff2b6a62 };
const juce::Colour outEdge   { 0xff4fa396 };
const juce::Colour gainFill  { 0xff322d63 };
const juce::Colour inEdge    { 0xffaab4d0 };
const juce::Colour boostFill { 0xff6a5fd6 };
const juce::Colour cutFill   { 0xff3c3870 };
const juce::Colour gainEdge  { 0xff8a7fe0 };
}

// Potards flat, boutons, barre de redimensionnement
class HitLookAndFeel : public juce::LookAndFeel_V4
{
public:
    HitLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawCornerResizer (juce::Graphics&, int w, int h, bool, bool) override;
};

// Scope : niveau avant/apres, lignes Max/Target/Min deplacables, courbe de gain
class ScopePanel : public juce::Component, private juce::Timer
{
public:
    explicit ScopePanel (HitLevelerAudioProcessor&);
    ~ScopePanel() override { stopTimer(); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    struct Line { const char* id; const char* label; juce::Colour colour; };
    struct Geometry
    {
        juce::Rectangle<float> wave, axis;
        float cy = 0, half = 1;
        std::array<float, 3> lineY {};
        std::array<juce::Rectangle<float>, 3> chip;
    };

    void timerCallback() override { repaint(); }
    Geometry computeGeometry() const;
    float getDb (int i) const;
    void setDb (int i, float db);
    int hitTest (juce::Point<float> p, const Geometry& g) const;
    void showEditor (int i, const Geometry& g);
    void commitEditor();

    HitLevelerAudioProcessor& proc;
    static const std::array<Line, 3> lines;     // Max, Target, Min
    juce::Rectangle<float> segRects[6];
    juce::TextEditor editor;
    int hover = -1, dragging = -1, editing = -1;
    float dragStartDb = 0, dragStartY = 0, dragSign = 1.0f;
    bool dragFine = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScopePanel)
};

class HitLevelerAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit HitLevelerAudioProcessorEditor (HitLevelerAudioProcessor&);
    ~HitLevelerAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    struct KnobCell : public juce::Component
    {
        KnobCell (HitLevelerAudioProcessor&, const char* id, const char* caption, juce::Colour accent, bool primary);
        void resized() override;
        juce::Label caption;
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::String hint;
    };

    struct Panel : public juce::Component
    {
        explicit Panel (juce::String t) : title (std::move (t)) {}
        void paint (juce::Graphics&) override;
        void resized() override;
        juce::String title;
        std::vector<KnobCell*> cells;
    };

    KnobCell* addKnob (Panel&, const char* id, const char* caption, juce::Colour accent, bool primary, const char* hint);
    void timerCallback() override;
    void showPresetMenu();
    void loadPresetAndRefresh (int index);

    HitLevelerAudioProcessor& proc;
    HitLookAndFeel laf;
    ScopePanel scope;
    Panel levelPanel { "LEVEL" }, limitPanel { "LIMITS" }, detectPanel { "DETECTION" }, timingPanel { "TIMING" };
    std::vector<std::unique_ptr<KnobCell>> cells;

    juce::TextButton prevButton { "<" }, nextButton { ">" }, presetButton, abA { "A" }, abB { "B" }, bypassButton { "Bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;

    juce::ComponentBoundsConstrainer constrainer;
    juce::ResizableCornerComponent resizer { this, &constrainer };
    juce::String hintText;
    const juce::String idleHint { "Drag the lines in the scope to set Target, Min and Max." };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HitLevelerAudioProcessorEditor)
};
