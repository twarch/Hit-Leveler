#pragma once
#include "PluginProcessor.h"
#include <juce_audio_utils/juce_audio_utils.h>

// Palette : surfaces plates et sombres, une seule famille de gris, couleur reservee aux trois lignes
namespace hlcol
{
const juce::Colour win       { 0xff1b1c1f };   // fond de la fenetre
const juce::Colour display   { 0xff111214 };   // fond du scope
const juce::Colour hair      { 0xff26272b };   // filets
const juce::Colour hairLow   { 0xff222327 };
const juce::Colour knobBody  { 0xff232428 };
const juce::Colour knobTrack { 0xff303238 };
const juce::Colour field     { 0xff131416 };
const juce::Colour fieldBd   { 0xff2f3136 };
const juce::Colour segOn     { 0xff2c2e33 };
const juce::Colour popup     { 0xff1f2024 };
const juce::Colour text      { 0xffe6e8ec };
const juce::Colour textBright{ 0xfff4f6fa };
const juce::Colour value     { 0xffa9adb6 };   // valeurs sous les potards : un peu en retrait
const juce::Colour dim       { 0xff8a8f98 };
const juce::Colour faint     { 0xff7d818a };
const juce::Colour gridText  { 0xff6b707a };
const juce::Colour grayKnob  { 0xffaeb3bd };
const juce::Colour logo      { 0xff3ee6c4 };
const juce::Colour teal      { 0xff3fae99 };   // Target
const juce::Colour amber     { 0xffcf9d4a };   // Min
const juce::Colour coral     { 0xffcf6f64 };   // Max
const juce::Colour red       { 0xffff5470 };   // ecoute active
const juce::Colour chipText  { 0xff15171b };
// forme d'onde : sombre, seul le contour de la sortie est clair
const juce::Colour inFill    { 0xff17181b };
const juce::Colour inEdge    { 0xff2f3136 };
const juce::Colour outEdge   { 0xff8d93a0 };
const juce::Colour hitMark   { 0xffe6e8ec };
}

// Potards plats, boutons, barre de redimensionnement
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

// Scope : niveau avant/apres, lignes Max/Target/Min deplacables
class ScopePanel : public juce::Component, private juce::Timer
{
public:
    explicit ScopePanel (HitLevelerAudioProcessor&);
    ~ScopePanel() override { stopTimer(); }

    void paint (juce::Graphics&) override;
    void resized() override {}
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
    float dragStartDb = 0, dragStartY = 0;
    bool dragFine = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScopePanel)
};

// Petit casque : ecoute du signal de detection (gris au repos, rouge quand actif)
class ListenButton : public juce::Button
{
public:
    ListenButton() : juce::Button ("listen") { setClickingTogglesState (true); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics&, bool, bool) override;
};

// "Controls" + chevron : masque ou affiche les potards
class ControlsToggle : public juce::Button
{
public:
    ControlsToggle() : juce::Button ("controls") { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics&, bool, bool) override;
    bool controlsShown = true;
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
        KnobCell (HitLevelerAudioProcessor&, const char* id, const char* caption, juce::Colour accent, int knobSize, int cellWidth);
        void resized() override;
        juce::Label caption;
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::String hint;
        int knobSize = 44;
    };

    struct Panel : public juce::Component
    {
        Panel (juce::String t, bool sep) : title (std::move (t)), separator (sep) {}
        void paint (juce::Graphics&) override;
        void resized() override;
        juce::String title;
        bool separator = true;
        int padLeft = 20, cellWidth = 64;
        std::vector<KnobCell*> cells;
    };

    KnobCell* addKnob (Panel&, const char* id, const char* caption, juce::Colour accent, int knobSize, int cellWidth, const char* hint);
    void timerCallback() override;
    void showPresetMenu();
    void loadPresetAndRefresh (int index);
    void applyControlsVisibility();

    HitLevelerAudioProcessor& proc;
    HitLookAndFeel laf;
    ScopePanel scope;
    Panel levelPanel { "Level", false }, limitPanel { "Limits", true }, detectPanel { "Detection", true }, timingPanel { "Timing", true };
    std::vector<std::unique_ptr<KnobCell>> cells;
    ListenButton listenButton;
    ControlsToggle controlsToggle;

    juce::TextButton prevButton { "<" }, nextButton { ">" }, presetButton, abA { "A" }, abB { "B" }, bypassButton { "Bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;

    juce::ComponentBoundsConstrainer constrainer;
    juce::ResizableCornerComponent resizer { this, &constrainer };
    juce::String hintText;
    const juce::String idleHint { "Drag the lines in the scope to set Target, Min and Max." };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HitLevelerAudioProcessorEditor)
};
