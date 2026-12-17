#include "PluginEditor.h"

using namespace hlcol;

namespace
{
constexpr int headerH = 52;
constexpr int toggleH = 18;
constexpr int statusH = 32;
constexpr int controlsH = 148;
constexpr float headY = 28.0f;      // marge en haut du scope : la ligne Max (0 dB) est a cette hauteur
constexpr float frameW = 37.5f;      // cadre des seuils, colle au bord gauche
constexpr float frameHalfH = 9.0f;
constexpr float dashStart = 43.0f;    // les tirets demarrent apres le cadre
constexpr float segValues[6] = { 0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f };
const char* segLabels[6] = { "1/4 bar", "1/2 bar", "1 bar", "2 bars", "4 bars", "8 bars" };

float textWidth (const juce::Font& f, const juce::String& s)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (f, s, 0.0f, 0.0f);
    return ga.getBoundingBox (0, -1, true).getWidth();
}

juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

float dbToHeight (float db, float half)
{
    return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f) * half;
}

// 17 niveaux de gain pour la forme d'onde : gris neutre teinte de l'accent au centre, boost a la teinte de
// l'accent, cut a une teinte decalee (-23 deg pour teal et vert, -42 deg pour les autres accents)
std::array<juce::Colour, 17> heatPalette (int accentIndex)
{
    const float bh = hlcol::accent.getHue() * 360.0f;
    const float off = (accentIndex == 0 || accentIndex == 5) ? -23.0f : -42.0f;
    const float ch = std::fmod (bh + off + 360.0f, 360.0f);
    std::array<juce::Colour, 17> out;
    for (int i = 0; i < 17; ++i)
    {
        const float L = std::abs (i - 8) / 8.0f;
        if (i == 8) { out[(size_t) i] = juce::Colour::fromHSL (bh / 360.0f, 0.10f, 0.225f, 1.0f); continue; }
        out[(size_t) i] = juce::Colour::fromHSL ((i < 8 ? ch : bh) / 360.0f, 0.14f + 0.34f * L, 0.24f + 0.17f * L, 1.0f);
    }
    return out;
}

int heatBucket (float g)
{
    const float a = std::abs (g);
    if (a < 0.5f) return 8;
    const int lv = 1 + (int) std::lround (juce::jmin (1.0f, (a - 0.5f) / 5.5f) * 7.0f);
    return g > 0.0f ? 8 + lv : 8 - lv;
}

juce::String dbText (float db)
{
    auto t = juce::String (db, 1);
    return t.endsWith (".0") ? t.dropLastCharacters (2) : t;
}

juce::String styleOf (const juce::Component& c)
{
    return c.getProperties().getWithDefault ("style", "").toString();
}
}

//==============================================================================
HitLookAndFeel::HitLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, value);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, segOn);
    setColour (juce::Label::textColourId, value);
    setColour (juce::PopupMenu::backgroundColourId, popup);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colours::white.withAlpha (0.08f));
    setColour (juce::PopupMenu::highlightedTextColourId, text);
    setColour (juce::TextEditor::backgroundColourId, display);
    setColour (juce::TextEditor::textColourId, textBright);
    setColour (juce::TextEditor::outlineColourId, fieldBd);
    setColour (juce::TextEditor::focusedOutlineColourId, dim);
    setColour (juce::TextEditor::highlightColourId, segOn);
    setColour (juce::CaretComponent::caretColourId, textBright);
}

juce::Label* HitLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (12.0f));
    l->setJustificationType (juce::Justification::centred);
    return l;
}

// potard "comete" (charte Pre-T) : pas de disque, une piste fine, un repere de valeur et une queue
// qui s'estompe derriere la tete. Les couleurs de la queue sont opaques et melangees d'avance au fond,
// dessinees de la queue vers la tete : de l'alpha sur des traits qui se touchent ferait des points visibles.
void HitLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                       float, float, juce::Slider& s)
{
    const float size = (float) (int) s.getProperties().getWithDefault ("size", 44);
    const float d = juce::jmin (size, (float) w);
    const float u = d / 120.0f;
    const float cx = (float) x + (float) w * 0.5f, cy = (float) y + d * 0.5f;
    (void) h;
    const int tint = (int) s.getProperties().getWithDefault ("tint", 0);
    const auto col = tint == 1 ? amber : (tint == 2 ? coral : accent);
    const float sc = juce::jmax (1.0f, 2.9f / (3.4f * size / 120.0f));   // traits plus epais sur les petits potards

    auto rad = [] (float deg) { return juce::degreesToRadians (deg); };
    auto pt = [&] (float r, float deg) { return juce::Point<float> (cx + r * u * std::sin (rad (deg)), cy - r * u * std::cos (rad (deg))); };

    juce::Path track;
    track.addCentredArc (cx, cy, 50.0f * u, 50.0f * u, 0.0f, rad (-135.0f), rad (135.0f), true);
    g.setColour (juce::Colours::white.withAlpha (0.09f));
    g.strokePath (track, juce::PathStrokeType (1.4f * sc * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // repere blanc : il indique la valeur en cours (il suit la tete de la queue), pas l'origine
    const float headDeg = -135.0f + 270.0f * pos;
    juce::Path tick;
    tick.startNewSubPath (pt (37.0f, headDeg));
    tick.lineTo (pt (44.0f, headDeg));
    g.setColour (juce::Colours::white.withAlpha (0.5f));
    g.strokePath (tick, juce::PathStrokeType (1.4f * sc * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float a0 = -135.0f, a1 = -135.0f + 270.0f * pos;
    if (std::abs (a1 - a0) > 0.5f)
    {
        constexpr int n = 22;
        const float len = juce::jmin (std::abs (a1 - a0), 150.0f);
        for (int i = n - 1; i >= 0; --i)   // de la queue (pale) vers la tete (vive)
        {
            const float t = (float) i / (float) n;
            juce::Path seg;
            seg.addCentredArc (cx, cy, 50.0f * u, 50.0f * u, 0.0f,
                               rad (a1 - len * (float) (i + 1) / (float) n), rad (a1 - len * t), true);
            g.setColour (mixOnBg (col, std::pow (1.0f - t, 1.25f) * 0.95f + 0.04f));
            g.strokePath (seg, juce::PathStrokeType ((3.4f - 2.2f * t) * sc * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
}

void HitLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hover, bool down)
{
    // boutons "fantomes" : rien au repos, un voile blanc au survol
    if (styleOf (b) == "plain") return;
    if (hover || down)
    {
        g.setColour (juce::Colours::white.withAlpha (down ? 0.10f : 0.06f));
        g.fillRoundedRectangle (b.getLocalBounds().toFloat(), 4.0f);
    }
}

void HitLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool hover, bool)
{
    const auto style = styleOf (b);
    const auto r = b.getLocalBounds().toFloat();
    const float cx = r.getCentreX(), cy = r.getCentreY();
    auto tri = [&] (float dir)
    {
        juce::Path p;
        p.addTriangle (cx - dir * 2.5f, cy - 3.5f, cx - dir * 2.5f, cy + 3.5f, cx + dir * 3.0f, cy);
        g.setColour (hover ? text : dim);
        g.fillPath (p);
    };

    if (style == "arrow")  { tri (b.getButtonText() == "<" ? -1.0f : 1.0f); return; }
    if (style == "copy")   { tri (b.getToggleState() ? -1.0f : 1.0f); return; }
    if (style == "field")
    {
        g.setFont (font (13.0f));
        g.setColour (text);
        g.drawText (b.getButtonText(), r.withTrimmedLeft (10.0f).withTrimmedRight (26.0f), juce::Justification::centredLeft);
        juce::Path p;
        const float x = r.getRight() - 14.0f;
        p.startNewSubPath (x - 3.5f, cy - 1.5f);
        p.lineTo (x, cy + 2.0f);
        p.lineTo (x + 3.5f, cy - 1.5f);
        g.setColour (dim);
        g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        return;
    }
    if (style == "ab")
    {
        g.setFont (font (13.0f, true));
        g.setColour (b.getToggleState() ? accent : text);
        g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
        return;
    }
    if (style == "power")
    {
        juce::Path p;
        p.addCentredArc (cx, cy + 0.5f, 6.2f, 6.2f, 0.0f, juce::degreesToRadians (35.0f), juce::degreesToRadians (325.0f), true);
        p.startNewSubPath (cx, cy - 8.0f);
        p.lineTo (cx, cy - 1.0f);
        g.setColour (b.getToggleState() ? accent : dim);
        g.strokePath (p, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        return;
    }
    if (style == "title")
    {
        g.setFont (font (14.0f, true));
        g.setColour (hover ? text : title);
        g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centredLeft);
        return;
    }
    g.setFont (font (11.0f));
    g.setColour (text);
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}

void HitLookAndFeel::drawCornerResizer (juce::Graphics& g, int w, int h, bool, bool)
{
    g.setColour (juce::Colours::white.withAlpha (0.22f));
    g.drawLine ((float) w - 4.0f, (float) h - 12.0f, (float) w - 12.0f, (float) h - 4.0f, 1.4f);
    g.drawLine ((float) w - 4.0f, (float) h - 8.0f, (float) w - 8.0f, (float) h - 4.0f, 1.4f);
}

//==============================================================================
void ListenButton::paintButton (juce::Graphics& g, bool hover, bool)
{
    const auto col = getToggleState() ? juce::Colour (0xffe5737f) : (hover ? juce::Colour (0xffb0b5be) : dim);
    const auto r = getLocalBounds().toFloat();
    const juce::AffineTransform t = juce::AffineTransform::scale (17.0f / 24.0f).translated (r.getCentreX() - 8.5f, r.getCentreY() - 8.5f);

    juce::Path band;   // arceau : tombe sur l'exterieur des ecouteurs
    band.startNewSubPath (4.4f, 15.0f);
    band.lineTo (4.4f, 12.5f);
    band.cubicTo (4.4f, 8.3f, 7.8f, 4.9f, 12.0f, 4.9f);
    band.cubicTo (16.2f, 4.9f, 19.6f, 8.3f, 19.6f, 12.5f);
    band.lineTo (19.6f, 15.0f);
    g.setColour (col);
    g.strokePath (band, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t);

    juce::Path cups;
    cups.addRoundedRectangle (3.6f, 13.4f, 4.0f, 7.0f, 1.7f);
    cups.addRoundedRectangle (16.4f, 13.4f, 4.0f, 7.0f, 1.7f);
    g.fillPath (cups, t);
}

void ControlsToggle::paintButton (juce::Graphics& g, bool hover, bool)
{
    const auto r = getLocalBounds().toFloat();
    g.setFont (font (10.5f));
    g.setColour (hover ? value : faint);
    const float tw = textWidth (font (10.5f), "Controls");
    const float x0 = r.getCentreX() - (tw + 6.0f + 10.0f) * 0.5f;
    g.drawText ("Controls", juce::Rectangle<float> (x0, r.getY(), tw + 2.0f, r.getHeight()), juce::Justification::centredLeft);

    const float cx = x0 + tw + 6.0f + 5.0f, cy = r.getCentreY();
    juce::Path p;
    if (controlsShown)
    {
        p.startNewSubPath (cx - 3.0f, cy - 1.5f); p.lineTo (cx, cy + 1.5f); p.lineTo (cx + 3.0f, cy - 1.5f);
    }
    else
    {
        p.startNewSubPath (cx - 3.0f, cy + 1.5f); p.lineTo (cx, cy - 1.5f); p.lineTo (cx + 3.0f, cy + 1.5f);
    }
    g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

//==============================================================================
const std::array<ScopePanel::Line, 3> ScopePanel::lines = {{
    { "maxthr", "MAX",    coral },
    { "target", "TARGET", kAccents[0] },   // la couleur reelle de Target suit l'accent (lineColour)
    { "minthr", "MIN",    amber }
}};

ScopePanel::ScopePanel (HitLevelerAudioProcessor& p) : proc (p)
{
    addChildComponent (editor);
    editor.setFont (font (11.0f));
    editor.setJustification (juce::Justification::centred);
    editor.setIndents (2, 2);
    editor.setBorder (juce::BorderSize<int> (0));
    editor.onReturnKey = [this] { commitEditor(); };
    editor.onEscapeKey = [this] { editing = -1; editor.setVisible (false); };
    editor.onFocusLost = [this] { commitEditor(); };
    startTimerHz (60);
}

float ScopePanel::getDb (int i) const
{
    return proc.apvts.getRawParameterValue (lines[(size_t) i].id)->load();
}

void ScopePanel::setDb (int i, float db)
{
    db = juce::jlimit (-60.0f, 0.0f, db);
    if (i == 2) db = juce::jmin (db, getDb (0) - 0.1f);   // Min <= Max
    if (i == 0) db = juce::jmax (db, getDb (2) + 0.1f);   // Max >= Min
    if (auto* prm = proc.apvts.getParameter (lines[(size_t) i].id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (db));
}

ScopePanel::Geometry ScopePanel::computeGeometry() const
{
    Geometry g;
    const auto b = getLocalBounds().toFloat();
    g.cy = b.getCentreY();
    g.half = juce::jmax (20.0f, b.getHeight() * 0.5f - headY);

    for (int i = 0; i < 3; ++i)
        g.lineY[(size_t) i] = g.cy - dbToHeight (getDb (i), g.half);

    // cadres des seuils, colles au bord gauche et centres sur leur ligne
    for (int i = 0; i < 3; ++i)
        g.chip[(size_t) i] = { 0.0f, g.lineY[(size_t) i] - frameHalfH, frameW, frameHalfH * 2.0f };
    return g;
}

int ScopePanel::hitTest (juce::Point<float> p, const Geometry& g) const
{
    int best = -1;
    float bestD = 1.0e9f;
    for (int i = 0; i < 3; ++i)
    {
        const float ly = g.lineY[(size_t) i];
        const float dy = std::abs (p.y - ly);
        if (g.chip[(size_t) i].contains (p) && dy * 0.05f < bestD) { best = i; bestD = dy * 0.05f; }
        if (dy <= 4.0f && dy + 1.5f < bestD) { best = i; bestD = dy + 1.5f; }
    }
    return best;
}

float ScopePanel::speedPos() const
{
    const float v = juce::jlimit (0.25f, 8.0f, proc.apvts.getRawParameterValue ("scopebars")->load());
    return std::log (v / 0.25f) / std::log (32.0f);
}

void ScopePanel::setScopeBars (float bars)
{
    if (auto* prm = proc.apvts.getParameter ("scopebars"))
        prm->setValueNotifyingHost (prm->convertTo0to1 (juce::jlimit (0.25f, 8.0f, bars)));
}

void ScopePanel::showSpeedMenu()
{
    const float cur = proc.apvts.getRawParameterValue ("scopebars")->load();
    juce::PopupMenu m;
    for (int k = 0; k < 6; ++k)
        m.addItem (k + 1, segLabels[k], true, std::abs (cur - segValues[k]) < 0.005f);
    juce::Component::SafePointer<ScopePanel> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (speedButton.toNearestInt())).withMinimumWidth (90),
                     [safe] (int r)
                     {
                         if (safe == nullptr || r <= 0) return;
                         if (auto* prm = safe->proc.apvts.getParameter ("scopebars"))
                         {
                             prm->beginChangeGesture();
                             safe->setScopeBars (segValues[r - 1]);
                             prm->endChangeGesture();
                         }
                     });
}

void ScopePanel::mouseMove (const juce::MouseEvent& e)
{
    const auto g = computeGeometry();
    hover = hitTest (e.position, g);
    const bool onSpeed = speedButton.contains (e.position) || speedTrack.expanded (6.0f, 8.0f).contains (e.position);
    setMouseCursor (hover >= 0 ? juce::MouseCursor::UpDownResizeCursor
                               : (onSpeed ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor));
}

void ScopePanel::mouseExit (const juce::MouseEvent&) { hover = -1; }

void ScopePanel::mouseDown (const juce::MouseEvent& e)
{
    if (speedButton.contains (e.position)) { showSpeedMenu(); return; }
    if (speedTrack.expanded (6.0f, 8.0f).contains (e.position))
    {
        draggingSpeed = true;
        if (auto* prm = proc.apvts.getParameter ("scopebars")) prm->beginChangeGesture();
        setScopeBars (0.25f * std::pow (32.0f, juce::jlimit (0.0f, 1.0f, (e.position.x - speedTrack.getX()) / speedTrack.getWidth())));
        return;
    }
    const auto g = computeGeometry();
    const int i = hitTest (e.position, g);
    if (i >= 0)
    {
        dragging = i;
        dragStartY = e.position.y;
        dragStartDb = getDb (i);
        dragFine = false;
        if (auto* prm = proc.apvts.getParameter (lines[(size_t) i].id)) prm->beginChangeGesture();
        return;
    }
}

void ScopePanel::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingSpeed)
    {
        setScopeBars (0.25f * std::pow (32.0f, juce::jlimit (0.0f, 1.0f, (e.position.x - speedTrack.getX()) / speedTrack.getWidth())));
        return;
    }
    if (dragging < 0) return;
    const auto g = computeGeometry();
    const float dy = e.position.y - dragStartY;
    // Shift : reglage fin (les mouvements suivants comptent 10 fois moins)
    if (e.mods.isShiftDown() != dragFine)
    {
        dragStartDb = getDb (dragging);
        dragStartY = e.position.y;
        dragFine = e.mods.isShiftDown();
        return;
    }
    const float scale = dragFine ? 0.1f : 1.0f;
    setDb (dragging, dragStartDb + (-dy) / g.half * 60.0f * scale);
}

void ScopePanel::mouseUp (const juce::MouseEvent&)
{
    if (draggingSpeed)
    {
        draggingSpeed = false;
        if (auto* prm = proc.apvts.getParameter ("scopebars")) prm->endChangeGesture();
        return;
    }
    if (dragging >= 0)
        if (auto* prm = proc.apvts.getParameter (lines[(size_t) dragging].id)) prm->endChangeGesture();
    dragging = -1;
}

void ScopePanel::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (speedTrack.expanded (6.0f, 8.0f).contains (e.position))
    {
        if (auto* prm = proc.apvts.getParameter ("scopebars"))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->getDefaultValue());
            prm->endChangeGesture();
        }
        return;
    }
    const auto g = computeGeometry();
    const int i = hitTest (e.position, g);
    if (i < 0) return;
    if (g.chip[(size_t) i].contains (e.position))
        showEditor (i, g);
    else if (auto* prm = proc.apvts.getParameter (lines[(size_t) i].id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->getDefaultValue());
        prm->endChangeGesture();
    }
}

void ScopePanel::showEditor (int i, const Geometry& g)
{
    editing = i;
    editor.setColour (juce::TextEditor::outlineColourId, lineColour (i));
    editor.setColour (juce::TextEditor::focusedOutlineColourId, lineColour (i));
    editor.setBounds (g.chip[(size_t) i].toNearestInt());
    editor.setText (dbText (getDb (i)), false);
    editor.setVisible (true);
    editor.grabKeyboardFocus();
    editor.selectAll();
}

void ScopePanel::commitEditor()
{
    if (editing < 0) return;
    const int i = editing;
    editing = -1;
    const float v = editor.getText().getFloatValue();
    editor.setVisible (false);
    if (auto* prm = proc.apvts.getParameter (lines[(size_t) i].id))
    {
        prm->beginChangeGesture();
        setDb (i, v);
        prm->endChangeGesture();
    }
}

void ScopePanel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float W = b.getWidth(), H = b.getHeight();
    const auto geo = computeGeometry();
    const float cy = geo.cy;

    g.setColour (display);
    g.fillAll();

    // ---------- donnees : une entree par colonne, defilement fluide a la sous-colonne ----------
    const int cols = HitLevelerAudioProcessor::scopeCols;
    const int64_t total = proc.scopeTotal.load (std::memory_order_acquire);
    const double phase = (double) proc.scopePhase.load();
    const double trueHead = (double) total + phase;
    const double cps = proc.scopeColsPerSec.load();
    {
        // tete virtuelle : avance en continu a la vitesse du scope, recalee doucement sur la vraie tete
        const double now = juce::Time::getMillisecondCounterHiRes();
        const double dt = juce::jlimit (0.0, 0.1, (now - lastPaintMs) * 0.001);
        lastPaintMs = now;
        if (std::abs (trueHead - virtHead) > 12.0) virtHead = trueHead;
        else
        {
            virtHead += dt * cps;
            virtHead += (trueHead - virtHead) * juce::jmin (1.0, dt * 8.0);
            virtHead = juce::jmin (virtHead, trueHead);
        }
    }
    const double head = virtHead;
    const int64_t Ti = (int64_t) std::floor (head);
    const float colW = W / (float) cols;
    const int N = cols + 1;                                   // colonnes dessinees : Ti - cols .. Ti
    std::vector<float> xs ((size_t) N), iP ((size_t) N), iN ((size_t) N), oP ((size_t) N), oN ((size_t) N), gainDb ((size_t) N, 0.0f);
    std::vector<uint8_t> flagsAt ((size_t) N, 0);
    for (int k = 0; k < N; ++k)
    {
        const int64_t j = Ti - cols + k;
        xs[(size_t) k] = (float) ((double) (j - Ti + cols) - (head - (double) Ti)) * colW;
        const int64_t jj = juce::jlimit<int64_t> (juce::jmax<int64_t> (0, total - cols), juce::jmax<int64_t> (0, total - 1), j);
        const size_t idx = (size_t) (((jj % cols) + cols) % cols);
        const float a  = total > 0 ? proc.scopeIn[idx].load (std::memory_order_relaxed)     : 0.0f;
        const float an = total > 0 ? proc.scopeInNeg[idx].load (std::memory_order_relaxed)  : 0.0f;
        const float o  = total > 0 ? proc.scopeOut[idx].load (std::memory_order_relaxed)    : 0.0f;
        const float on = total > 0 ? proc.scopeOutNeg[idx].load (std::memory_order_relaxed) : 0.0f;
        auto h = [&] (float v) { return dbToHeight (juce::Decibels::gainToDecibels (v, -60.0f), geo.half); };
        iP[(size_t) k] = h (a);  iN[(size_t) k] = h (an);
        oP[(size_t) k] = h (o);  oN[(size_t) k] = h (on);
        if (juce::jmax (a, an) > 0.0005f)
            gainDb[(size_t) k] = juce::Decibels::gainToDecibels (juce::jmax (o, on), -90.0f) - juce::Decibels::gainToDecibels (juce::jmax (a, an), -90.0f);
        if (j >= total - cols && j < total && total > 0 && j >= 0)
            flagsAt[(size_t) k] = proc.scopeFlag[idx].load (std::memory_order_relaxed);
    }

    // marqueurs de temps (mesures, temps)
    const double ppq = proc.scopePpq.load();
    const double barLen = juce::jmax (0.001, proc.scopeBarLenPpq.load());
    const int beats = juce::jmax (1, proc.scopeBeatsPerBar.load());
    const float barsWin = juce::jmax (0.25f, proc.apvts.getRawParameterValue ("scopebars")->load());
    // position de lecture extrapolee avec la meme tete que la forme d'onde : marqueurs et signal restent solidaires
    const double ppqNow = ppq >= 0.0 ? ppq + (head - proc.scopePpqHead.load()) * proc.scopePpqPerCol.load() : -1.0;
    auto forEachMarker = [&] (auto&& fn)
    {
        if (ppqNow >= 0.0)
        {
            const double barsNow = ppqNow / barLen;
            for (int k = (int) std::floor (barsNow - barsWin) - 1; k <= (int) std::ceil (barsNow); ++k)
                for (int j = 0; j < beats; ++j)
                {
                    const double pos = k + (double) j / beats;
                    const float x = W - (float) ((barsNow - pos) / barsWin) * W;
                    if (x >= 0.0f && x <= W) fn (x, j == 0);
                }
        }
        else
        {
            for (int k = 0; k <= (int) std::ceil (barsWin); ++k)
                for (int j = 0; j < beats; ++j)
                {
                    const float x = (float) ((k + (double) j / beats) / barsWin) * W;
                    if (x >= 0.0f && x < W) fn (x, j == 0);
                }
        }
    };

    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (getLocalBounds());

        // fenetre de traitement entre Min et Max
        g.setColour (juce::Colours::white.withAlpha (0.018f));
        g.fillRect (0.0f, geo.lineY[0], W, geo.lineY[2] - geo.lineY[0]);
        g.fillRect (0.0f, 2.0f * cy - geo.lineY[2], W, geo.lineY[2] - geo.lineY[0]);

        // grille : un filet tous les 6 dB, un peu plus marque tous les 12 dB
        for (int db = 0; db >= -54; db -= 6)
        {
            const float hh = dbToHeight ((float) db, geo.half);
            g.setColour (juce::Colours::white.withAlpha ((db % 12 == 0) ? 0.065f : 0.03f));
            bool underLine = false;   // pas de doublon sous un tiret de seuil
            for (int li = 0; li < 3; ++li) underLine = underLine || std::abs (std::round (geo.lineY[(size_t) li]) - std::round (cy - hh)) < 1.5f;
            if (! underLine) g.fillRect (0.0f, std::round (cy - hh), W, 1.0f);
            g.fillRect (0.0f, std::round (cy + hh), W, 1.0f);
        }
        g.setColour (juce::Colours::white.withAlpha (0.065f));
        g.fillRect (0.0f, std::round (cy), W, 1.0f);
        forEachMarker ([&] (float x, bool isBar)
        {
            if (isBar)                 { g.setColour (juce::Colours::white.withAlpha (0.11f)); g.fillRect (std::round (x), 0.0f, 1.0f, H); }
            else if (barsWin <= 2.0f)  { g.setColour (juce::Colours::white.withAlpha (0.04f)); g.fillRect (std::round (x), 0.0f, 1.0f, H); }
        });

        auto fullEnv = [&] (const std::vector<float>& top, const std::vector<float>& bot)
        {
            juce::Path p;
            p.startNewSubPath (xs[0], cy - top[0]);
            for (int k = 1; k < N; ++k) p.lineTo (xs[(size_t) k], cy - top[(size_t) k]);
            for (int k = N - 1; k >= 0; --k) p.lineTo (xs[(size_t) k], cy + bot[(size_t) k]);
            p.closeSubPath();
            return p;
        };
        // entree : fantome a 8 %, sortie : 17 niveaux de gain (gris neutre au centre, boost a l'accent, cut decale)
        g.setColour (juce::Colour (0xff6fb8b0).withAlpha (0.08f));
        g.fillPath (fullEnv (iP, iN));

        constexpr int NB = 17;
        const auto heat = heatPalette (proc.accentIndex);
        std::vector<char> valid ((size_t) N, 0);
        for (int k = 0; k < N; ++k)
            valid[(size_t) k] = (juce::jmax (iP[(size_t) k], iN[(size_t) k]) >= 0.4f || juce::jmax (oP[(size_t) k], oN[(size_t) k]) >= 0.4f) ? 1 : 0;
        std::vector<float> gs ((size_t) N, 0.0f);   // gain moyenne sur +-4 colonnes : evite le papillotement entre niveaux voisins
        for (int k = 0; k < N; ++k)
        {
            float sum = 0.0f; int cnt = 0;
            for (int j = juce::jmax (0, k - 4); j <= juce::jmin (N - 1, k + 4); ++j)
                if (valid[(size_t) j]) { sum += gainDb[(size_t) j]; ++cnt; }
            gs[(size_t) k] = cnt > 0 ? sum / (float) cnt : 0.0f;
        }
        std::vector<int> bucket ((size_t) N, 8);
        for (int k = 0; k < N; ++k)
            bucket[(size_t) k] = valid[(size_t) k] ? heatBucket (gs[(size_t) k]) : -1;   // -1 : silence
        juce::Path paths[NB];
        for (int i = 0; i < N;)
        {
            const int b0 = bucket[(size_t) i];
            int j = i;
            while (j + 1 < N && bucket[(size_t) (j + 1)] == b0) ++j;
            if (b0 >= 0)
            {
                const int e = juce::jmin (N - 1, j + 1);   // une colonne de recouvrement pour eviter les jours
                auto& p = paths[b0];
                p.startNewSubPath (xs[(size_t) i], cy - oP[(size_t) i]);
                for (int k = i + 1; k <= e; ++k) p.lineTo (xs[(size_t) k], cy - oP[(size_t) k]);
                for (int k = e; k >= i; --k) p.lineTo (xs[(size_t) k], cy + oN[(size_t) k]);
                p.closeSubPath();
            }
            i = j + 1;
        }
        for (int k = 0; k < NB; ++k) { g.setColour (heat[(size_t) k]); g.fillPath (paths[k]); }

        // coups : traites (triangle plein) ou ignores (triangle creux), en bas du scope
        for (int c = 0; c < N; ++c)
        {
            const auto flags = flagsAt[(size_t) c];
            if (flags == 0) continue;
            const float x = xs[(size_t) c] + colW * 0.5f;
            if (flags & 1)
            {
                juce::Path t;
                t.addTriangle (x - 4.0f, H - 5.0f, x + 4.0f, H - 5.0f, x, H - 11.0f);
                g.setColour (hitMark.withAlpha (0.75f));
                g.fillPath (t);
            }
            else if (flags & 2)
            {
                juce::Path t;
                t.addTriangle (x - 3.4f, H - 5.6f, x + 3.4f, H - 5.6f, x, H - 10.7f);
                g.setColour (gridText);
                g.strokePath (t, juce::PathStrokeType (1.2f));
            }
        }

        // echelle en dB, a droite (les valeurs des seuils sont dans les cadres, a gauche)
        g.setColour (gridText);
        g.setFont (font (9.0f));
        for (int db : { 0, -12, -24, -36 })
        {
            const float yy = cy - dbToHeight ((float) db, geo.half);
            bool taken = false;
            for (int li = 0; li < 3; ++li) taken = taken || std::abs (geo.lineY[(size_t) li] - yy) < 9.0f;
            if (! taken)
                g.drawText (juce::String (db), juce::Rectangle<float> (W - 48.0f, yy + 2.0f, 40.0f, 11.0f), juce::Justification::centredRight);
        }

        // seuils Max / Target / Min : tirets transparents, cadre transparent colle au bord gauche
        for (int i = 0; i < 3; ++i)
        {
            const bool active = (hover == i || dragging == i);
            const auto col = lineColour (i);
            const float yy = std::round (geo.lineY[(size_t) i]) + 0.5f;

            juce::Path line, dashed;
            line.startNewSubPath (dashStart, yy);
            line.lineTo (W, yy);
            const float dashes[2] = { 6.0f, 4.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, line, dashes, 2);
            g.setColour (col.withAlpha (active ? 0.6f : 0.32f));
            g.fillPath (dashed);

            const float t = yy - frameHalfH, bt = yy + frameHalfH, r = 4.0f;
            juce::Path frame;
            frame.startNewSubPath (0.0f, t);
            frame.lineTo (frameW - r, t);
            frame.quadraticTo (frameW, t, frameW, t + r);
            frame.lineTo (frameW, bt - r);
            frame.quadraticTo (frameW, bt, frameW - r, bt);
            frame.lineTo (0.0f, bt);
            frame.closeSubPath();
            if (active) { g.setColour (col.withAlpha (0.08f)); g.fillPath (frame); }
            g.setColour (col.withAlpha (active ? 0.85f : 0.5f));
            g.strokePath (frame, juce::PathStrokeType (0.75f, juce::PathStrokeType::curved));

            g.setColour (col);
            g.setFont (font (9.5f));
            g.drawText (dbText (getDb (i)), juce::Rectangle<float> (3.0f, yy - 6.0f, 28.0f, 12.0f), juce::Justification::centred);
            g.setColour (col.withAlpha (0.75f));
            g.fillEllipse (32.0f - 1.5f, yy - 1.5f, 3.0f, 3.0f);

            g.setColour (col.withAlpha (0.5f));
            g.setFont (font (8.5f));
            g.drawText (juce::String (lines[(size_t) i].label).toLowerCase(), juce::Rectangle<float> (0.0f, yy + frameHalfH + 0.5f, frameW, 11.0f), juce::Justification::centred);
        }
    }

    // filets haut et bas du scope
    g.setColour (hair);
    g.fillRect (0.0f, 0.0f, W, 1.0f);
    g.fillRect (0.0f, H - 1.0f, W, 1.0f);

    // ---------- en haut : dernier coup a gauche, longueur du scope a droite ----------
    {
        const float peak = proc.lastPeakDb.load(), gdb = proc.lastGainDb.load();
        float x = 46.0f;
        const float y = 8.0f, h = 16.0f;
        auto seg = [&] (const juce::String& s, const juce::Font& f, juce::Colour c, float gap)
        {
            const float w = textWidth (f, s);
            g.setFont (f);
            g.setColour (c);
            g.drawText (s, juce::Rectangle<float> (x, y, w + 2.0f, h), juce::Justification::centredLeft);
            x += w + gap;
        };
        seg ("Last hit", font (11.0f), dim, 8.0f);
        seg (peak > -90.0f ? juce::String (peak, 1) + " dB" : juce::String ("-"), font (12.0f), value, 10.0f);
        seg ("gain", font (11.0f), dim, 8.0f);
        seg ((gdb > 0.05f ? "+" : "") + juce::String (gdb, 1) + " dB", font (12.0f), value, 0.0f);

        // vitesse du scope : curseur continu (echelle log) + bouton qui ouvre la liste des valeurs fixes
        const float cur = proc.apvts.getRawParameterValue ("scopebars")->load();
        const float right = W - 14.0f;
        speedButton = { right - 22.0f, 6.0f, 22.0f, 22.0f };
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.fillRoundedRectangle (speedButton, 5.0f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawRoundedRectangle (speedButton.reduced (0.5f), 5.0f, 1.0f);
        {
            juce::Path chev;
            const float bx = speedButton.getCentreX(), by = speedButton.getCentreY();
            chev.startNewSubPath (bx - 3.0f, by - 1.5f); chev.lineTo (bx, by + 1.5f); chev.lineTo (bx + 3.0f, by - 1.5f);
            g.setColour (title);
            g.strokePath (chev, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        const float roRight = speedButton.getX() - 10.0f;
        g.setFont (font (11.0f));
        g.setColour (dim);
        const float barsW = textWidth (font (11.0f), "bars");
        g.drawText ("bars", juce::Rectangle<float> (roRight - barsW - 2.0f, 6.0f, barsW + 2.0f, 22.0f), juce::Justification::centredRight);
        g.setFont (font (12.0f));
        g.setColour (text);
        g.drawText (juce::String (cur, 2), juce::Rectangle<float> (roRight - 58.0f, 6.0f, 58.0f - barsW - 4.0f, 22.0f), juce::Justification::centredRight);
        speedTrack = { roRight - 58.0f - 10.0f - 150.0f, 6.0f, 150.0f, 22.0f };
        g.setFont (font (11.0f));
        g.setColour (dim);
        g.drawText ("Scope", juce::Rectangle<float> (speedTrack.getX() - 56.0f, 6.0f, 46.0f, 22.0f), juce::Justification::centredRight);
        {
            const float tx = speedTrack.getX() + speedPos() * speedTrack.getWidth();
            g.setColour (juce::Colours::white.withAlpha (0.10f));
            g.fillRoundedRectangle (speedTrack.getX(), 16.0f, speedTrack.getWidth(), 2.0f, 1.0f);
            g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.12f), speedTrack.getX(), 0.0f, accent, tx, 0.0f, false));
            g.fillRoundedRectangle (speedTrack.getX(), 16.0f, juce::jmax (1.0f, tx - speedTrack.getX()), 2.0f, 1.0f);
            g.setColour (accent.withAlpha (0.12f));
            g.fillRoundedRectangle (tx - 5.0f, 11.0f, 10.0f, 12.0f + 0.0f, 4.0f);
            g.setColour (text);
            g.fillRoundedRectangle (tx - 2.0f, 11.0f, 4.0f, 12.0f, 2.0f);
        }
    }

    // ---------- legende, discrete, en bas a gauche ----------
    {
        float x = 14.0f;
        const float y = H - 36.0f, h = 14.0f;
        auto word = [&] (const char* t, const juce::Font& f, juce::Colour c, float gap)
        {
            const float w = textWidth (f, t);
            g.setFont (f);
            g.setColour (c);
            g.drawText (t, juce::Rectangle<float> (x, y, w + 2.0f, h), juce::Justification::centredLeft);
            x += w + gap;
        };
        const auto heat = heatPalette (proc.accentIndex);
        word ("Cut", font (10.5f), faint, 8.0f);
        word ("-6 dB", font (10.0f), quiet, 8.0f);
        const juce::Rectangle<float> bar (x, y + 3.5f, 132.0f, 7.0f);
        juce::ColourGradient grad (heat[0], bar.getX(), 0.0f, heat[16], bar.getRight(), 0.0f, false);
        for (int i = 1; i < 16; ++i) grad.addColour ((double) i / 16.0, heat[(size_t) i]);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (bar, 3.5f);
        x += 132.0f + 8.0f;
        word ("+6 dB", font (10.0f), quiet, 8.0f);
        word ("Boost", font (10.5f), faint, 0.0f);
    }

}
//==============================================================================
AboutPanel::AboutPanel() { setInterceptsMouseClicks (true, false); }

void AboutPanel::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRoundedRectangle (b.translated (0.0f, 6.0f).expanded (2.0f), 10.0f);
    g.setColour (popup.withAlpha (0.94f));   // verre : quasi opaque, sans flou
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (panelBd);
    g.drawRoundedRectangle (b, 8.0f, 1.0f);

    // logo : arc ouvert, trois coups et la ligne de cible en pointilles
    g.setColour (accent);
    const float ox = 20.0f, oy = 22.0f, sc = 52.0f / 28.0f;
    juce::Path arc;
    arc.addCentredArc (ox + 14.0f * sc, oy + 14.0f * sc, 11.0f * sc, 11.0f * sc, 0.0f, juce::degreesToRadians (-30.0f), juce::degreesToRadians (270.0f) + 0.0f, true);
    g.strokePath (arc, juce::PathStrokeType (1.6f * sc, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    for (float bx : { 9.5f, 14.0f, 18.5f })
    {
        const float top = bx == 14.0f ? 9.5f : 12.0f, bot = bx == 14.0f ? 19.0f : 16.5f;
        g.drawLine (ox + bx * sc, oy + top * sc, ox + bx * sc, oy + bot * sc, 1.6f * sc);
    }

    g.setColour (text);
    g.setFont (font (22.0f, true));
    g.drawText ("Hit Leveler", 84, 24, 240, 28, juce::Justification::centredLeft, false);
    g.setColour (dim);
    g.setFont (font (12.0f));
    g.drawText ("Per-hit leveler for drums", 84, 54, 240, 16, juce::Justification::centredLeft, false);

    auto row = [&] (const char* k, const juce::String& v, int y)
    {
        g.setColour (dim);
        g.setFont (font (13.0f));
        g.drawText (k, 20, y, 90, 18, juce::Justification::centredLeft, false);
        g.setColour (text);
        g.drawText (v, 110, y, 210, 18, juce::Justification::centredLeft, false);
    };
    row ("Version", JucePlugin_VersionString, 92);
    row ("Developer", juce::String::fromUTF8 ("Ga\xc3\xabtan Bonnard"), 118);
    row ("Formats", "VST3, AU", 144);

    g.setColour (dim);
    g.setFont (font (11.0f));
    g.drawText ("ACCENT", 20, 186, 100, 14, juce::Justification::centredLeft, false);
    g.drawText ("WINDOW SIZE", 20, 238, 120, 14, juce::Justification::centredLeft, false);
    for (int i = 0; i < 6; ++i)
    {
        const auto r = juce::Rectangle<float> (20.0f + 36.0f * (float) i, 204.0f, 30.0f, 30.0f).reduced (2.0f);
        g.setColour (kAccents[i]);
        g.fillEllipse (r.reduced (3.0f));
        if (i == accentIndex) { g.setColour (text); g.drawEllipse (r, 2.0f); }
    }
    for (int i = 0; i < 5; ++i)
    {
        const auto r = juce::Rectangle<float> (20.0f + 60.0f * (float) i, 258.0f, 52.0f, 28.0f);
        g.setColour (juce::Colours::white.withAlpha (0.0f));
        g.setFont (font (12.0f));
        g.setColour (text);
        g.drawText (juce::String (sizePct[i]) + "%", r, juce::Justification::centred, false);
    }
}

void AboutPanel::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < 6; ++i)
        if (juce::Rectangle<int> (20 + 36 * i, 204, 30, 30).contains (e.getPosition()) && onAccent)
            onAccent (i);
    for (int i = 0; i < 5; ++i)
        if (juce::Rectangle<int> (20 + 60 * i, 258, 52, 28).contains (e.getPosition()) && onSize)
            onSize (sizePct[i]);
}

//==============================================================================
HitLevelerAudioProcessorEditor::KnobCell::KnobCell (HitLevelerAudioProcessor& p, const char* id, const char* cap,
                                                    int tint, int size, int)
    : knobSize (size)
{
    caption.setText (juce::String (cap).toUpperCase(), juce::dontSendNotification);
    caption.setJustificationType (juce::Justification::centred);
    caption.setFont (font (10.0f));
    caption.setBorderSize (juce::BorderSize<int> (0));
    caption.setColour (juce::Label::textColourId, dim);
    addAndMakeVisible (caption);

    slider.getProperties().set ("size", size);
    slider.getProperties().set ("tint", tint);
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
    slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxTextColourId, value);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, id, slider);
    if (auto* prm = p.apvts.getParameter (id))
        slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    addAndMakeVisible (slider);
}

void HitLevelerAudioProcessorEditor::KnobCell::resized()
{
    auto r = getLocalBounds();
    caption.setBounds (r.removeFromTop (14));
    r.removeFromTop (6);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (70, getWidth()), 18);
    slider.setBounds (r.removeFromTop (knobSize + 7 + 18));
}

void HitLevelerAudioProcessorEditor::Panel::paint (juce::Graphics&) {}

void HitLevelerAudioProcessorEditor::Panel::resized()
{
    int x = 0, i = 0;
    for (auto* c : cells)
    {
        c->setBounds (x, 20, cellWidth, 14 + 6 + c->knobSize + 7 + 18);
        x += cellWidth + (i == 0 ? midGap : 0);
        ++i;
    }
}

HitLevelerAudioProcessorEditor::KnobCell* HitLevelerAudioProcessorEditor::addKnob (Panel& panelRef, const char* id, const char* cap,
                                                                                    int tint, int knobSize, int cellWidth,
                                                                                    const char* hint)
{
    auto cell = std::make_unique<KnobCell> (proc, id, cap, tint, knobSize, cellWidth);
    cell->hint = hint;
    cell->addMouseListener (this, true);
    auto* raw = cell.get();
    panelRef.cellWidth = cellWidth;
    raw->slider.setLookAndFeel (&laf);
    panelRef.addAndMakeVisible (raw);
    panelRef.cells.push_back (raw);
    cells.push_back (std::move (cell));
    return raw;
}

HitLevelerAudioProcessorEditor::HitLevelerAudioProcessorEditor (HitLevelerAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), scope (p)
{
    setLookAndFeel (&laf);
    hintText = idleHint;
    hlcol::accent = kAccents[juce::jlimit (0, 5, p.accentIndex)];

    addAndMakeVisible (scope);
    addAndMakeVisible (levelPanel);
    addAndMakeVisible (limitPanel);
    addAndMakeVisible (detectPanel);
    addAndMakeVisible (timingPanel);
    addAndMakeVisible (controlsToggle);
    detectPanel.addAndMakeVisible (listenButton);
    detectPanel.midGap = 24;

    addKnob (levelPanel, "target",   "Target", 0, 62, 80, "Target: the level every detected hit is brought to.");
    addKnob (levelPanel, "minthr",   "Min",    1, 62, 80, "Min: hits quieter than this are left untouched (ghost notes, bleed).");
    addKnob (levelPanel, "maxthr",   "Max",    2, 62, 80, "Max: hits louder than this are left untouched.");
    addKnob (levelPanel, "amount",   "Amount", 0, 62, 80, "Amount: how far each hit is moved toward the target (0 = off, 100 % = exact).");

    addKnob (limitPanel, "maxboost", "Boost",  0, 50, 70, "Boost: the most gain a quiet hit can receive.");
    addKnob (limitPanel, "maxcut",   "Cut",    0, 50, 70, "Cut: the most gain a loud hit can lose.");

    addKnob (detectPanel, "dethp",   "HP",     0, 50, 70, "Detect HP: high-pass on the detection signal only, the audio is not filtered. Off at the minimum.");
    addKnob (detectPanel, "detlp",   "LP",     0, 50, 70, "Detect LP: low-pass on the detection signal only, the audio is not filtered. Off at the maximum.");

    addKnob (timingPanel, "attack",  "Attack",    0, 44, 64, "Attack: how fast the gain moves into a hit.");
    addKnob (timingPanel, "release", "Release",   0, 44, 64, "Release: how fast the gain returns to 0 dB after a hit.");
    addKnob (timingPanel, "look",    "Lookahead", 0, 44, 64, "Lookahead: the delay used to see each hit coming. This is the plugin latency.");
    addKnob (timingPanel, "window",  "Window",    0, 44, 64, "Window: how long after a hit starts its peak is measured.");
    addKnob (timingPanel, "hold",    "Hold",      0, 44, 64, "Hold: the longest time one gain value is kept on a hit.");
    addKnob (timingPanel, "retrig",  "Retrig",    0, 44, 64, "Retrigger: how much louder a new hit must be to count as a new one during a decay.");

    aboutButton.getProperties().set ("style", "title");
    for (auto* b : { &prevButton, &nextButton }) b->getProperties().set ("style", "arrow");
    presetButton.getProperties().set ("style", "field");
    for (auto* b : { &abA, &abB }) b->getProperties().set ("style", "ab");
    abCopy.getProperties().set ("style", "copy");
    bypassButton.getProperties().set ("style", "power");
    for (auto* b : { &aboutButton, &prevButton, &nextButton, &presetButton, &abA, &abCopy, &abB, &bypassButton })
        addAndMakeVisible (b);

    aboutButton.onClick = [this] { aboutPanel.setVisible (! aboutPanel.isVisible()); if (aboutPanel.isVisible()) aboutPanel.toFront (false); };
    presetButton.setButtonText (proc.getPresetName (proc.getCurrentPreset()));
    presetButton.onClick = [this] { showPresetMenu(); };
    prevButton.onClick = [this] { loadPresetAndRefresh ((proc.getCurrentPreset() - 1 + proc.getNumPresets()) % proc.getNumPresets()); };
    nextButton.onClick = [this] { loadPresetAndRefresh ((proc.getCurrentPreset() + 1) % proc.getNumPresets()); };

    abA.setClickingTogglesState (true);
    abB.setClickingTogglesState (true);
    abA.setRadioGroupId (101);
    abB.setRadioGroupId (101);
    abA.setToggleState (proc.getABSlot() == 0, juce::dontSendNotification);
    abB.setToggleState (proc.getABSlot() == 1, juce::dontSendNotification);
    abA.onClick = [this] { if (abA.getToggleState()) proc.selectAB (0); abCopy.setToggleState (false, juce::dontSendNotification); abCopy.repaint(); };
    abB.onClick = [this] { if (abB.getToggleState()) proc.selectAB (1); abCopy.setToggleState (true, juce::dontSendNotification); abCopy.repaint(); };
    abCopy.setToggleState (proc.getABSlot() == 1, juce::dontSendNotification);
    abCopy.onClick = [this] { proc.copyAB(); };
    abCopy.setTooltip ("Copy the active setting (A or B) to the other slot");

    bypassButton.setClickingTogglesState (true);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "bypass", bypassButton);

    // ecoute du signal de detection : jamais memorisee, on repart toujours sur l'audio normal
    proc.listenOn.store (false);
    listenButton.onClick = [this] { proc.listenOn.store (listenButton.getToggleState()); };
    listenButton.addMouseListener (this, false);

    controlsToggle.controlsShown = proc.controlsVisible;
    controlsToggle.onClick = [this]
    {
        proc.controlsVisible = ! proc.controlsVisible;
        applyControlsVisibility();
    };
    controlsToggle.addMouseListener (this, false);

    addChildComponent (aboutPanel);
    aboutPanel.accentIndex = proc.accentIndex;
    aboutPanel.onAccent = [this] (int i) { proc.accentIndex = i; applyAccent(); };
    aboutPanel.onSize = [this] (int pct) { setSize ((int) std::lround (1120 * pct / 100.0), (int) std::lround (700 * pct / 100.0)); };

    constrainer.setSizeLimits (900, 560, 2400, 1600);
    setConstrainer (&constrainer);
    setResizable (true, false);
    addAndMakeVisible (resizer);
    setSize (juce::jlimit (900, 2400, proc.uiWidth), juce::jlimit (560, 1600, proc.uiHeight));
    applyControlsVisibility();
    startTimerHz (10);
}

HitLevelerAudioProcessorEditor::~HitLevelerAudioProcessorEditor()
{
    proc.listenOn.store (false);
    for (auto& c : cells) c->slider.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void HitLevelerAudioProcessorEditor::applyAccent()
{
    hlcol::accent = kAccents[juce::jlimit (0, 5, proc.accentIndex)];
    aboutPanel.accentIndex = proc.accentIndex;
    repaint();
}

void HitLevelerAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    // un clic en dehors du panneau About le referme
    if (aboutPanel.isVisible() && e.originalComponent != &aboutButton
        && ! aboutPanel.getBounds().contains (e.getEventRelativeTo (this).getPosition()))
        aboutPanel.setVisible (false);
}

void HitLevelerAudioProcessorEditor::applyControlsVisibility()
{
    const bool vis = proc.controlsVisible;
    controlsToggle.controlsShown = vis;
    for (auto* p : { &levelPanel, &limitPanel, &detectPanel, &timingPanel })
        p->setVisible (vis);
    controlsToggle.repaint();
    resized();
    repaint();
}

void HitLevelerAudioProcessorEditor::timerCallback()
{
    repaint (0, 0, getWidth(), headerH);
    const auto name = proc.getPresetName (proc.getCurrentPreset());
    if (presetButton.getButtonText() != name) presetButton.setButtonText (name);
    abA.setToggleState (proc.getABSlot() == 0, juce::dontSendNotification);
    abB.setToggleState (proc.getABSlot() == 1, juce::dontSendNotification);
    abCopy.setToggleState (proc.getABSlot() == 1, juce::dontSendNotification);
}

void HitLevelerAudioProcessorEditor::showPresetMenu()
{
    juce::PopupMenu m;
    for (int i = 0; i < proc.getNumPresets(); ++i)
        m.addItem (i + 1, proc.getPresetName (i), true, i == proc.getCurrentPreset());
    juce::Component::SafePointer<HitLevelerAudioProcessorEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetButton).withMinimumWidth (presetButton.getWidth()),
                     [safe] (int result) { if (safe != nullptr && result > 0) safe->loadPresetAndRefresh (result - 1); });
}

void HitLevelerAudioProcessorEditor::loadPresetAndRefresh (int index)
{
    proc.loadPreset (index);
    presetButton.setButtonText (proc.getPresetName (index));
}

void HitLevelerAudioProcessorEditor::mouseEnter (const juce::MouseEvent& e)
{
    if (e.originalComponent == &listenButton)
        hintText = "Listen: hear the filtered detection signal (what the detector sees) instead of the audio. Switch it off before playing.";
    else if (e.originalComponent == &controlsToggle)
        hintText = "Show or hide the controls under the scope.";
    else
    {
        bool found = false;
        for (auto& c : cells)
            if (c.get() == e.originalComponent || c->isParentOf (e.originalComponent))
            {
                hintText = c->hint;
                found = true;
                break;
            }
        if (! found) return;
    }
    repaint (0, getHeight() - statusH, getWidth(), statusH);
}

void HitLevelerAudioProcessorEditor::mouseExit (const juce::MouseEvent&)
{
    hintText = idleHint;
    repaint (0, getHeight() - statusH, getWidth(), statusH);
}

void HitLevelerAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (winTop, 0.0f, 0.0f, winBot, 0.0f, (float) getHeight(), false));
    g.fillAll();

    // halo : une lueur douce au centre de la fenetre (ellipse 60 % x 55 %, centree a 50 % / 42 %)
    {
        juce::Graphics::ScopedSaveState ss (g);
        const float W = (float) getWidth(), H = (float) getHeight();
        const float cx = W * 0.5f, cy = H * 0.42f, rx = W * 0.60f * 0.7f, ry = H * 0.55f * 0.7f;
        g.addTransform (juce::AffineTransform::scale (1.0f, ry / rx, cx, cy));
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.045f), cx, cy,
                                                 juce::Colours::white.withAlpha (0.0f), cx + rx, cy, true));
        g.fillRect (cx - rx, cy - rx, rx * 2.0f, rx * 2.0f);
    }

    // logo : arc ouvert, trois coups et la ligne de cible en pointilles
    g.setColour (accent);
    const float lx = 14.0f, ly = 12.0f;
    juce::Path arc;
    arc.addCentredArc (lx + 14.0f, ly + 14.0f, 11.0f, 11.0f, 0.0f, juce::degreesToRadians (-30.0f), juce::degreesToRadians (270.0f), true);
    g.strokePath (arc, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    for (float bx : { 9.5f, 14.0f, 18.5f })
    {
        const float top = bx == 14.0f ? 9.5f : 12.0f, bot = bx == 14.0f ? 19.0f : 16.5f;
        g.drawLine (lx + bx, ly + top, lx + bx, ly + bot, 2.2f);
    }

    // latence
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0;
    const auto latency = "Latency " + juce::String ((double) proc.getLatencySamples() / sr * 1000.0, 1) + " ms";
    g.setFont (font (11.0f));
    g.setColour (quiet);
    g.drawText (latency, juce::Rectangle<int> (getWidth() - 14 - 4 - 200, 0, 200, headerH), juce::Justification::centredRight);

    // traits fins entre les groupes de potards
    if (proc.controlsVisible)
    {
        Panel* ps[4] = { &levelPanel, &limitPanel, &detectPanel, &timingPanel };
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        for (int i = 0; i < 3; ++i)
        {
            const int x = (ps[i]->getRight() + ps[i + 1]->getX()) / 2;
            g.fillRect (x, ps[i]->getY() + 22, 1, 104);
        }
    }

    // pied de page : filet et aide contextuelle
    const int sy = getHeight() - statusH;
    g.setColour (hair);
    g.fillRect (24, sy, getWidth() - 48, 1);
    g.setColour (dim);
    g.setFont (font (11.0f));
    g.drawText (hintText, 24, sy + 1, getWidth() - 80, statusH - 1, juce::Justification::centredLeft);
}

void HitLevelerAudioProcessorEditor::resized()
{
    const int W = getWidth(), H = getHeight();
    proc.uiWidth = W;
    proc.uiHeight = H;
    const bool vis = proc.controlsVisible;

    // en-tete, comme Pre-T : nom, presets, A/B, bypass ; la latence est dessinee a droite
    aboutButton.setBounds (50, 9, 100, 34);
    prevButton.setBounds (182, 11, 22, 30);
    presetButton.setBounds (204, 9, 210, 34);
    nextButton.setBounds (414, 11, 22, 30);
    abA.setBounds (450, 9, 34, 34);
    abCopy.setBounds (484, 11, 26, 30);
    abB.setBounds (510, 9, 34, 34);
    bypassButton.setBounds (556, 8, 36, 36);

    // scope pleine largeur, bouton Controls dessous, puis les potards
    const int scopeH = H - headerH - toggleH - (vis ? controlsH : 0) - statusH;
    scope.setBounds (0, headerH, W, juce::jmax (120, scopeH));
    controlsToggle.setBounds ((W - 110) / 2, scope.getBottom(), 110, toggleH);

    const int top = controlsToggle.getBottom() + 4;
    Panel* panels[4] = { &levelPanel, &limitPanel, &detectPanel, &timingPanel };
    int widths[4], total = 0;
    for (int i = 0; i < 4; ++i)
    {
        widths[i] = (int) panels[i]->cells.size() * panels[i]->cellWidth + panels[i]->midGap;
        total += widths[i];
    }
    const int avail = W - 48;
    const int gap = juce::jmax (0, (avail - total) / 3);
    int px = 24;
    for (int i = 0; i < 4; ++i)
    {
        panels[i]->setBounds (px, top, widths[i], controlsH - 4);
        px += widths[i] + gap;
    }
    {
        const int kS = detectPanel.cells.empty() ? 50 : detectPanel.cells[0]->knobSize;
        listenButton.setBounds (detectPanel.cellWidth + detectPanel.midGap / 2 - 11, 20 + 14 + 6 + kS / 2 - 11, 22, 22);
    }

    aboutPanel.setBounds (24, 56, 340, 300);
    resizer.setBounds (W - 20, H - 22, 16, 16);
}
