#include "PluginEditor.h"

using namespace hlcol;

namespace
{
constexpr int headerH = 52;
constexpr int toggleH = 18;
constexpr int statusH = 32;
constexpr int controlsH = 148;
constexpr float headY = 28.0f;      // marge en haut du scope : la ligne Max (0 dB) est a cette hauteur
constexpr float chipH = 18.0f;
constexpr float segGap = 2.0f;
constexpr float segValues[6] = { 0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f };
const char* segLabels[6] = { "1/4", "1/2", "1", "2", "4", "8" };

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

// potard : disque cercle, arc d'accent fin depuis le minimum (un point a zero), pas d'aiguille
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

    const float body = 57.0f * u, r = 49.5f * u;
    g.setColour (knobBody);
    g.fillEllipse (cx - body, cy - body, body * 2.0f, body * 2.0f);
    g.setColour (knobRing);
    g.drawEllipse (cx - body, cy - body, body * 2.0f, body * 2.0f, juce::jmax (1.1f, 1.5f * u));

    const float a0 = juce::degreesToRadians (-135.0f), a1 = juce::degreesToRadians (-135.0f + pos * 270.0f);
    g.setColour (col);
    if (pos <= 0.01f)
    {
        const float dr = juce::jmax (1.4f, 1.5f * u);
        g.fillEllipse (cx + r * std::sin (a0) - dr, cy - r * std::cos (a0) - dr, dr * 2.0f, dr * 2.0f);
    }
    else
    {
        juce::Path p;
        p.addCentredArc (cx, cy, r, r, 0.0f, a0, a1, true);
        g.strokePath (p, juce::PathStrokeType (juce::jmax (2.0f, 3.0f * u), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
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
    const auto col = getToggleState() ? red : (hover ? juce::Colour (0xffb0b5be) : dim);
    const auto r = getLocalBounds().toFloat();
    const juce::AffineTransform t = juce::AffineTransform::scale (15.0f / 24.0f).translated (r.getCentreX() - 7.5f, r.getCentreY() - 7.5f);

    juce::Path band;   // arceau : de la gauche a la droite en passant par le haut
    band.startNewSubPath (5.0f, 15.5f);
    band.lineTo (5.0f, 12.0f);
    band.cubicTo (5.0f, 8.1f, 8.1f, 5.0f, 12.0f, 5.0f);
    band.cubicTo (15.9f, 5.0f, 19.0f, 8.1f, 19.0f, 12.0f);
    band.lineTo (19.0f, 15.5f);
    g.setColour (col);
    g.strokePath (band, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t);

    juce::Path cups;
    cups.addRoundedRectangle (3.0f, 13.0f, 5.0f, 8.5f, 2.0f);
    cups.addRoundedRectangle (16.0f, 13.0f, 5.0f, 8.5f, 2.0f);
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
    startTimerHz (30);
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

    // etiquettes centrees sur leur ligne, au milieu du scope ; si deux lignes sont proches,
    // l'etiquette est decalee sur le cote plutot que de quitter sa ligne
    std::array<float, 3> cw {};
    float maxW = 0.0f;
    for (int i = 0; i < 3; ++i)
    {
        cw[(size_t) i] = 9.0f + textWidth (font (10.0f, true), lines[(size_t) i].label) + 7.0f
                         + textWidth (font (11.0f, true), juce::String (getDb (i), 1) + " dB") + 9.0f;
        maxW = juce::jmax (maxW, cw[(size_t) i]);
    }
    std::array<int, 3> order { 0, 1, 2 };
    std::sort (order.begin(), order.end(), [&] (int a, int c) { return g.lineY[(size_t) a] < g.lineY[(size_t) c]; });
    std::vector<juce::Rectangle<float>> placed;
    for (int idx : order)
    {
        const int slots[] = { 0, 1, -1, 2, -2 };
        juce::Rectangle<float> r;
        for (int s : slots)
        {
            const float cx = b.getCentreX() + (float) s * (maxW + 8.0f);
            r = { cx - cw[(size_t) idx] * 0.5f, g.lineY[(size_t) idx] - chipH * 0.5f, cw[(size_t) idx], chipH };
            bool clash = false;
            for (auto& q : placed) clash = clash || q.expanded (2.0f, 1.0f).intersects (r);
            if (! clash) break;
        }
        g.chip[(size_t) idx] = r;
        placed.push_back (r);
    }
    return g;
}

int ScopePanel::hitTest (juce::Point<float> p, const Geometry& g) const
{
    int best = -1;
    float bestD = 1.0e9f;
    const float W = (float) getWidth();
    for (int i = 0; i < 3; ++i)
    {
        const float ly = g.lineY[(size_t) i];
        if (g.chip[(size_t) i].contains (p) && 0.5f < bestD) { best = i; bestD = 0.5f; }
        // poignees triangulaires aux deux bords
        if (std::abs (p.y - ly) <= 7.0f && (p.x <= 12.0f || p.x >= W - 14.0f) && 1.0f < bestD) { best = i; bestD = 1.0f; }
        const float dy = std::abs (p.y - ly);
        if (dy <= 4.0f && dy + 1.5f < bestD) { best = i; bestD = dy + 1.5f; }
    }
    return best;
}

void ScopePanel::mouseMove (const juce::MouseEvent& e)
{
    const auto g = computeGeometry();
    hover = hitTest (e.position, g);
    bool onSeg = false;
    for (auto& r : segRects) onSeg = onSeg || r.contains (e.position);
    setMouseCursor (hover >= 0 ? juce::MouseCursor::UpDownResizeCursor
                               : (onSeg ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor));
}

void ScopePanel::mouseExit (const juce::MouseEvent&) { hover = -1; }

void ScopePanel::mouseDown (const juce::MouseEvent& e)
{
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
    for (int k = 0; k < 6; ++k)
        if (segRects[k].contains (e.position))
            if (auto* prm = proc.apvts.getParameter ("scopebars"))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (prm->convertTo0to1 (segValues[k]));
                prm->endChangeGesture();
            }
}

void ScopePanel::mouseDrag (const juce::MouseEvent& e)
{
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
    if (dragging >= 0)
        if (auto* prm = proc.apvts.getParameter (lines[(size_t) dragging].id)) prm->endChangeGesture();
    dragging = -1;
}

void ScopePanel::mouseDoubleClick (const juce::MouseEvent& e)
{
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
    editor.setText (juce::String (getDb (i), 1), false);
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

    // ---------- donnees : crete positive / negative, entree et sortie ----------
    const int cols = HitLevelerAudioProcessor::scopeCols;
    const int Wp = juce::jmax (2, (int) W);
    const int w0 = proc.scopeWrite.load (std::memory_order_acquire);
    std::vector<float> iP ((size_t) Wp), iN ((size_t) Wp), oP ((size_t) Wp), oN ((size_t) Wp);
    for (int px = 0; px < Wp; ++px)
    {
        const int c0 = (int) ((int64_t) px * cols / Wp);
        const int c1 = juce::jmax (c0 + 1, (int) ((int64_t) (px + 1) * cols / Wp));
        float a = 0.0f, an = 0.0f, o = 0.0f, on = 0.0f;
        for (int c = c0; c < c1; ++c)
        {
            const size_t k = (size_t) ((w0 + c) % cols);
            a  = juce::jmax (a,  proc.scopeIn[k].load (std::memory_order_relaxed));
            an = juce::jmax (an, proc.scopeInNeg[k].load (std::memory_order_relaxed));
            o  = juce::jmax (o,  proc.scopeOut[k].load (std::memory_order_relaxed));
            on = juce::jmax (on, proc.scopeOutNeg[k].load (std::memory_order_relaxed));
        }
        auto h = [&] (float v) { return dbToHeight (juce::Decibels::gainToDecibels (v, -60.0f), geo.half); };
        iP[(size_t) px] = h (a);  iN[(size_t) px] = h (an);
        oP[(size_t) px] = h (o);  oN[(size_t) px] = h (on);
    }

    // marqueurs de temps (mesures, temps)
    const double ppq = proc.scopePpq.load();
    const double barLen = juce::jmax (0.001, proc.scopeBarLenPpq.load());
    const int beats = juce::jmax (1, proc.scopeBeatsPerBar.load());
    const float barsWin = juce::jmax (0.25f, proc.apvts.getRawParameterValue ("scopebars")->load());
    auto forEachMarker = [&] (auto&& fn)
    {
        if (ppq >= 0.0)
        {
            const double barsNow = ppq / barLen;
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
            g.fillRect (0.0f, std::round (cy - hh), W, 1.0f);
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
            p.startNewSubPath (0.0f, cy - top[0]);
            for (int px = 1; px < Wp; ++px) p.lineTo ((float) px, cy - top[(size_t) px]);
            for (int px = Wp - 1; px >= 0; --px) p.lineTo ((float) px, cy + bot[(size_t) px]);
            p.closeSubPath();
            return p;
        };
        // bande entre deux courbes (lo < hi), la ou l'ecart depasse 0,3 px
        auto band = [&] (juce::Path& p, const std::vector<float>& lo, const std::vector<float>& hi, float sgn)
        {
            int start = -1;
            auto flush = [&] (int end)
            {
                if (start < 0) return;
                p.startNewSubPath ((float) start, cy - sgn * hi[(size_t) start]);
                for (int px = start + 1; px < end; ++px) p.lineTo ((float) px, cy - sgn * hi[(size_t) px]);
                for (int px = end - 1; px >= start; --px) p.lineTo ((float) px, cy - sgn * lo[(size_t) px]);
                p.closeSubPath();
                start = -1;
            };
            for (int px = 0; px < Wp; ++px)
            {
                const bool on = hi[(size_t) px] - lo[(size_t) px] > 0.3f;
                if (on && start < 0) start = px;
                else if (! on) flush (px);
            }
            flush (Wp);
        };
        auto grad = [&] (juce::Colour edge, juce::Colour centre)
        {
            juce::ColourGradient cg (edge, 0.0f, headY, edge, 0.0f, H - headY, false);
            cg.addColour (0.5, centre);
            return cg;
        };

        // entree (presque la couleur du fond), sortie, puis ecart boost / cut
        g.setColour (inFill);
        g.fillPath (fullEnv (iP, iN));
        g.setGradientFill (grad (juce::Colour (0xff34363c), juce::Colour (0xff202126)));
        g.fillPath (fullEnv (oP, oN));

        juce::Path boost, cut;
        band (boost, iP, oP, 1.0f);   band (boost, iN, oN, -1.0f);
        band (cut,   oP, iP, 1.0f);   band (cut,   oN, iN, -1.0f);
        g.setGradientFill (grad (juce::Colour (0xff585c66), juce::Colour (0xff43464e)));
        g.fillPath (boost);
        g.setGradientFill (grad (juce::Colour (0xff1b1c20), juce::Colour (0xff16171a)));
        g.fillPath (cut);

        // contours : l'entree discrete, la sortie plus claire
        auto stroke = [&] (const std::vector<float>& top, const std::vector<float>& bot, juce::Colour col, float alpha)
        {
            juce::Path et, eb;
            bool run = false;
            for (int px = 0; px < Wp; ++px)
            {
                if (top[(size_t) px] > 0.4f || bot[(size_t) px] > 0.4f)
                {
                    if (! run) { et.startNewSubPath ((float) px, cy - top[(size_t) px]); eb.startNewSubPath ((float) px, cy + bot[(size_t) px]); run = true; }
                    else       { et.lineTo ((float) px, cy - top[(size_t) px]);          eb.lineTo ((float) px, cy + bot[(size_t) px]); }
                }
                else run = false;
            }
            g.setColour (col.withAlpha (alpha));
            g.strokePath (et, juce::PathStrokeType (1.0f));
            g.strokePath (eb, juce::PathStrokeType (1.0f));
        };
        stroke (iP, iN, inEdge, 0.9f);
        stroke (oP, oN, outEdge, 0.85f);

        // coups : traites (triangle plein) ou ignores (triangle creux), en bas du scope
        for (int c = 0; c < cols; ++c)
        {
            const auto flags = proc.scopeFlag[(size_t) ((w0 + c) % cols)].load (std::memory_order_relaxed);
            if (flags == 0) continue;
            const float x = (float) c * W / (float) cols;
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

        // lignes Max / Target / Min et poignees aux deux bords
        for (int i = 0; i < 3; ++i)
        {
            const bool active = (hover == i || dragging == i);
            const auto col = lineColour (i);
            const float y = std::round (geo.lineY[(size_t) i]);
            g.setColour (col.withAlpha (active ? 1.0f : 0.8f));
            g.fillRect (0.0f, y, W, 1.0f);
            g.setColour (col);
            juce::Path t;
            t.addTriangle (1.0f, y + 0.5f - 4.5f, 6.5f, y + 0.5f, 1.0f, y + 0.5f + 4.5f);
            t.addTriangle (W - 3.0f, y + 0.5f - 4.5f, W - 8.5f, y + 0.5f, W - 3.0f, y + 0.5f + 4.5f);
            g.fillPath (t);
        }

        // echelle en dB, dans le scope
        g.setColour (gridText);
        g.setFont (font (9.0f));
        for (int db : { 0, -12, -24, -36 })
            g.drawText (juce::String (db), juce::Rectangle<float> (8.0f, cy - dbToHeight ((float) db, geo.half) + 2.0f, 40.0f, 11.0f), juce::Justification::centredLeft);
    }

    // filets haut et bas du scope
    g.setColour (hair);
    g.fillRect (0.0f, 0.0f, W, 1.0f);
    g.fillRect (0.0f, H - 1.0f, W, 1.0f);

    // ---------- en haut : dernier coup a gauche, longueur du scope a droite ----------
    {
        const float peak = proc.lastPeakDb.load(), gdb = proc.lastGainDb.load();
        float x = 14.0f;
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

        const float cur = proc.apvts.getRawParameterValue ("scopebars")->load();
        const float right = W - 14.0f;
        const float barsW = textWidth (font (11.0f), "bars");
        const float segW = 30.0f, segH = 20.0f, sy = 6.0f;
        const float segsRight = right - barsW - 8.0f;
        const float segsLeft = segsRight - 6.0f * segW - 5.0f * segGap;
        g.setFont (font (11.0f));
        g.setColour (dim);
        g.drawText ("bars", juce::Rectangle<float> (right - barsW - 2.0f, sy, barsW + 2.0f, segH), juce::Justification::centredRight);
        g.drawText ("Scope", juce::Rectangle<float> (segsLeft - 52.0f, sy, 46.0f, segH), juce::Justification::centredRight);
        for (int k = 0; k < 6; ++k)
        {
            juce::Rectangle<float> r (segsLeft + (float) k * (segW + segGap), sy, segW, segH);
            segRects[k] = r;
            const bool on = std::abs (cur - segValues[k]) < 0.001f;
            g.setColour (on ? segOn : segOff);
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (on ? accent : dim);
            g.setFont (font (11.0f, true));
            g.drawText (segLabels[k], r, juce::Justification::centred);
        }
    }

    // ---------- legende, discrete, en bas a gauche ----------
    {
        float x = 14.0f;
        const float y = H - 36.0f, h = 14.0f;
        auto item = [&] (const char* label, juce::Colour swatch, bool outlined)
        {
            const juce::Rectangle<float> sq (x, y + 2.5f, 9.0f, 9.0f);
            if (outlined) { g.setColour (gridText); g.drawRoundedRectangle (sq.reduced (0.75f), 2.0f, 1.5f); }
            else          { g.setColour (swatch);   g.fillRoundedRectangle (sq, 2.0f); }
            x += 14.0f;
            const float w = textWidth (font (10.5f), label);
            g.setFont (font (10.5f));
            g.setColour (faint);
            g.drawText (label, juce::Rectangle<float> (x, y, w + 2.0f, h), juce::Justification::centredLeft);
            x += w + 14.0f;
        };
        item ("Input", {}, true);
        item ("Output", juce::Colour (0xff40434b), false);
        item ("Boost", juce::Colour (0xff585c66), false);
        item ("Cut", juce::Colour (0xff232429), false);
    }

    // ---------- etiquettes Max / Target / Min, centrees sur leur ligne ----------
    for (int i = 0; i < 3; ++i)
    {
        const auto col = lineColour (i);
        const auto chip = geo.chip[(size_t) i];
        const bool active = (hover == i || dragging == i);
        g.setColour (active ? col.brighter (0.12f) : col);
        g.fillRoundedRectangle (chip, 4.0f);
        g.setColour (chipText);
        g.setFont (font (10.0f, true));
        g.drawText (lines[(size_t) i].label, chip.withTrimmedLeft (9.0f), juce::Justification::centredLeft);
        g.setFont (font (11.0f, true));
        g.drawText (juce::String (getDb (i), 1) + " dB", chip.withTrimmedRight (9.0f), juce::Justification::centredRight);
    }
}

//==============================================================================
AboutPanel::AboutPanel() { setInterceptsMouseClicks (true, false); }

void AboutPanel::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRoundedRectangle (b.translated (0.0f, 6.0f).expanded (2.0f), 10.0f);
    g.setColour (popup);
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
    int x = 0;
    for (auto* c : cells)
    {
        c->setBounds (x, 20, cellWidth, 14 + 6 + c->knobSize + 7 + 18);
        x += cellWidth;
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
    g.drawLine (lx + 8.0f, ly + 7.5f, lx + 11.0f, ly + 7.5f, 1.6f);
    g.drawLine (lx + 14.0f, ly + 7.5f, lx + 17.0f, ly + 7.5f, 1.6f);

    // latence
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0;
    const auto latency = "Latency " + juce::String ((double) proc.getLatencySamples() / sr * 1000.0, 1) + " ms";
    g.setFont (font (11.0f));
    g.setColour (quiet);
    g.drawText (latency, juce::Rectangle<int> (getWidth() - 14 - 4 - 200, 0, 200, headerH), juce::Justification::centredRight);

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
        widths[i] = (int) panels[i]->cells.size() * panels[i]->cellWidth;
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
    listenButton.setBounds (detectPanel.getWidth() - 22, 0, 22, 18);

    aboutPanel.setBounds (24, 56, 340, 300);
    resizer.setBounds (W - 20, H - 22, 16, 16);
}
