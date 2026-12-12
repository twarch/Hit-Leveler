#pragma once
#include "PluginProcessor.h"
#include <juce_audio_utils/juce_audio_utils.h>

// Charte graphique commune avec Pre-T : fond sombre bleute, boutons "fantomes", une couleur d'accent au choix
namespace hlcol
{
const juce::Colour kAccents[6] = { juce::Colour (0xff6fb8b0), juce::Colour (0xffd4a24c), juce::Colour (0xff7f9fd6),
                                   juce::Colour (0xffa493d1), juce::Colour (0xffd98c7a), juce::Colour (0xff9bbd7f) };
inline juce::Colour accent { 0xff6fb8b0 };    // accent courant : Target, arcs des potards, boutons actifs

const juce::Colour winTop    { 0xff15171b };   // fond de la fenetre (degrade)
const juce::Colour winBot    { 0xff101114 };
const juce::Colour display   { 0xff0e0f12 };   // fond du scope
const juce::Colour hair      { 0x0fffffff };   // filets
const juce::Colour hairLow   { 0x0fffffff };
const juce::Colour knobBody  { 0xff1d2025 };
const juce::Colour knobRing  { 0x33ffffff };
const juce::Colour field     { 0xff131416 };
const juce::Colour fieldBd   { 0xff2f3136 };
const juce::Colour segOn     { 0x1cffffff };   // segment actif
const juce::Colour segOff    { 0x0bffffff };
const juce::Colour popup     { 0xff1b1e23 };
const juce::Colour panelBd   { 0x1fffffff };
const juce::Colour text      { 0xffd9dce1 };
const juce::Colour textBright{ 0xfff0f2f5 };
const juce::Colour title     { 0xff9aa0aa };
const juce::Colour value     { 0xffb9bdc5 };   // valeurs sous les potards : un peu en retrait
const juce::Colour dim       { 0xff7c828c };
const juce::Colour faint     { 0xff7c828c };
const juce::Colour quiet     { 0xff5d636d };   // latence
const juce::Colour gridText  { 0xff6b707a };
const juce::Colour amber     { 0xffd4a24c };   // Min
const juce::Colour coral     { 0xffd98c7a };   // Max
const juce::Colour red       { 0xffff5470 };   // ecoute active
const juce::Colour chipText  { 0xff15171b };
// forme d'onde : sombre, seul le contour de la sortie est clair
const juce::Colour inFill    { 0xff15161a };
const juce::Colour inEdge    { 0xff2f3136 };
const juce::Colour outEdge   { 0xff8d93a0 };
const juce::Colour hitMark   { 0xffd9dce1 };

// couleur c a l'opacite o sur le fond de la fenetre, melangee d'avance : sert aux traits qui se touchent
// (queue des potards), ou l'alpha empile ferait des points visibles aux jonctions
inline juce::Colour mixOnBg (juce::Colour c, float o)
{
    const float bg[3] = { 21.0f, 23.0f, 27.0f };
    const float v[3] = { (float) c.getRed(), (float) c.getGreen(), (float) c.getBlue() };
    juce::uint8 out[3];
    for (int i = 0; i < 3; ++i) out[i] = (juce::uint8) juce::jlimit (0, 255, (int) std::lround (bg[i] * (1.0f - o) + v[i] * o));
    return juce::Colour (out[0], out[1], out[2]);
}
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
    double virtHead = 0.0, lastPaintMs = 0.0;   // tete de lecture lissee, en colonnes
    Geometry computeGeometry() const;
    void setScopeBars (float bars);
    void showSpeedMenu();
    float speedPos() const;                      // position du curseur de vitesse, 0..1 (echelle log)
    juce::Rectangle<float> speedTrack, speedButton;
    bool draggingSpeed = false;
    juce::Colour lineColour (int i) const { return i == 1 ? hlcol::accent : lines[(size_t) i].colour; }
    float getDb (int i) const;
    void setDb (int i, float db);
    int hitTest (juce::Point<float> p, const Geometry& g) const;
    void showEditor (int i, const Geometry& g);
    void commitEditor();

    HitLevelerAudioProcessor& proc;
    static const std::array<Line, 3> lines;     // Max, Target, Min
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

// Panneau About : version, choix de l'accent, taille de la fenetre
class AboutPanel : public juce::Component
{
public:
    AboutPanel();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    std::function<void (int)> onAccent, onSize;
    int accentIndex = 0;
    static constexpr int sizePct[5] = { 75, 100, 125, 150, 200 };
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
    void showAbout() { aboutPanel.setVisible (true); aboutPanel.toFront (false); }   // tests

private:
    struct KnobCell : public juce::Component
    {
        KnobCell (HitLevelerAudioProcessor&, const char* id, const char* caption, int tint, int knobSize, int cellWidth);
        void resized() override;
        juce::Label caption;
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::String hint;
        int knobSize = 44;
    };

    struct Panel : public juce::Component
    {
        Panel() = default;
        void paint (juce::Graphics&) override;
        void resized() override;
        int cellWidth = 64;
        int midGap = 0;   // espace apres la 1re cellule (ecoute entre HP et LP)
        std::vector<KnobCell*> cells;
    };

    KnobCell* addKnob (Panel&, const char* id, const char* caption, int tint, int knobSize, int cellWidth, const char* hint);
    void timerCallback() override;
    void showPresetMenu();
    void loadPresetAndRefresh (int index);
    void applyControlsVisibility();
    void applyAccent();
    void mouseDown (const juce::MouseEvent&) override;

    HitLevelerAudioProcessor& proc;
    HitLookAndFeel laf;
    ScopePanel scope;
    Panel levelPanel, limitPanel, detectPanel, timingPanel;
    std::vector<std::unique_ptr<KnobCell>> cells;
    ListenButton listenButton;
    ControlsToggle controlsToggle;

    juce::TextButton aboutButton { "Hit Leveler" }, prevButton { "<" }, nextButton { ">" }, presetButton, abA { "A" }, abB { "B" }, abCopy { "c" }, bypassButton { "Bypass" };
    AboutPanel aboutPanel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;

    juce::ComponentBoundsConstrainer constrainer;
    juce::ResizableCornerComponent resizer { this, &constrainer };
    juce::String hintText;
    const juce::String idleHint { "Drag the lines in the scope to set Target, Min and Max." };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HitLevelerAudioProcessorEditor)
};
