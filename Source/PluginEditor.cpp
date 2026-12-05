#include "PluginEditor.h"

using namespace hlcol;

namespace
{
constexpr int headerH = 52;
constexpr int statusH = 30;
constexpr int controlsH = 140;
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
}

//==============================================================================
HitLookAndFeel::HitLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, controlOn);
    setColour (juce::Label::textColourId, text);
    setColour (juce::PopupMenu::backgroundColourId, control);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, controlOn);
    setColour (juce::PopupMenu::highlightedTextColourId, textBright);
    setColour (juce::TextEditor::backgroundColourId, plotBg);
    setColour (juce::TextEditor::textColourId, textBright);
    setColour (juce::TextEditor::outlineColourId, controlBd);
    setColour (juce::TextEditor::focusedOutlineColourId, steel);
    setColour (juce::TextEditor::highlightColourId, controlOn);
    setColour (juce::CaretComponent::caretColourId, textBright);
}

juce::Label* HitLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    const bool primary = (bool) s.getProperties().getWithDefault ("primary", false);
    l->setFont (font (primary ? 12.0f : 11.0f));
    l->setJustificationType (juce::Justification::centred);
    return l;
}

void HitLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                       float startAngle, float endAngle, juce::Slider& s)
{
    const bool primary = (bool) s.getProperties().getWithDefault ("primary", false);
    const float d = juce::jmin (primary ? 64.0f : 46.0f, (float) juce::jmin (w, h));
    const auto c = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).getCentre();
    const float r = d * 0.5f - 3.0f;
    const float body = d * 0.5f - 8.0f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float tw = primary ? 2.2f : 2.0f;
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);

    juce::Path track;
    track.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff2a2f38));
    g.strokePath (track, juce::PathStrokeType (tw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (pos > 0.01f)
    {
        juce::Path val;
        val.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, angle, true);
        g.setColour (accent);
        g.strokePath (val, juce::PathStrokeType (tw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    g.setColour (juce::Colour (0xff262a33));
    g.fillEllipse (c.x - body, c.y - body, body * 2.0f, body * 2.0f);

    juce::Path p;
    p.startNewSubPath (0.0f, -body * 0.3f);
    p.lineTo (0.0f, -body * 0.88f);
    g.setColour (textBright);
    g.strokePath (p, juce::PathStrokeType (primary ? 1.6f : 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                  juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

void HitLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hover, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    auto fill = b.getToggleState() ? controlOn : control;
    if (hover || down) fill = fill.brighter (0.08f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (controlBd);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
}

void HitLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool bypassOn = b.getButtonText() == "Bypass" && b.getToggleState();
    const bool isAB = b.getButtonText() == "A" || b.getButtonText() == "B";
    g.setFont (font (isAB ? 11.0f : 12.0f, isAB));
    juce::Colour c = text;
    if (bypassOn)                       c = amber;
    else if (isAB)                      c = b.getToggleState() ? textBright : dim;
    else if (b.getButtonText().length() == 1) c = dim;   // fleches
    g.setColour (c);
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}

void HitLookAndFeel::drawCornerResizer (juce::Graphics& g, int w, int h, bool over, bool dragging)
{
    g.setColour ((over || dragging) ? dim : faint);
    const float ox = (float) w - 14.0f, oy = (float) h - 14.0f;
    g.drawLine (ox + 12.0f, oy + 4.0f, ox + 4.0f, oy + 12.0f, 1.4f);
    g.drawLine (ox + 12.0f, oy + 8.0f, ox + 8.0f, oy + 12.0f, 1.4f);
}

//==============================================================================
const std::array<ScopePanel::Line, 3> ScopePanel::lines = {{
    { "maxthr", "MAX",    coral },
    { "target", "TARGET", teal  },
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
    const float padX = 14.0f, gutter = 138.0f, gainH = 72.0f, axisH = 12.0f;
    const float top = 10.0f + 26.0f + 8.0f;
    const float waveH = juce::jmax (80.0f, b.getHeight() - 8.0f - axisH - 8.0f - gainH - 8.0f - top);
    const float w = b.getWidth() - 2.0f * padX - gutter;

    g.wave = { padX, top, w, waveH };
    g.gain = { padX, g.wave.getBottom() + 8.0f, w, gainH };
    g.axis = { padX, g.gain.getBottom() + 2.0f, w, axisH - 2.0f };
    g.cy = g.wave.getCentreY();
    g.half = g.wave.getHeight() * 0.5f - 1.0f;

    // etiquettes : au niveau de leur ligne, ecartees si elles se chevauchent
    const float chipH = 20.0f, chipW = 120.0f, chipX = g.wave.getRight() + 16.0f;
    std::array<int, 3> order { 0, 1, 2 };
    for (int i = 0; i < 3; ++i)
        g.lineY[(size_t) i] = g.cy - dbToHeight (getDb (i), g.half);
    std::sort (order.begin(), order.end(), [&] (int a, int c) { return g.lineY[(size_t) a] < g.lineY[(size_t) c]; });

    std::array<float, 3> cyChip {};
    float prev = -1.0e9f;
    for (int idx : order)
    {
        float y = juce::jmax (g.lineY[(size_t) idx], prev + chipH + 2.0f);
        y = juce::jmax (y, g.wave.getY() + chipH * 0.5f);
        cyChip[(size_t) idx] = y;
        prev = y;
    }
    float next = g.wave.getBottom() - chipH * 0.5f;
    for (int k = 2; k >= 0; --k)
    {
        const int idx = order[(size_t) k];
        cyChip[(size_t) idx] = juce::jmin (cyChip[(size_t) idx], next);
        next = cyChip[(size_t) idx] - chipH - 2.0f;
    }
    for (int i = 0; i < 3; ++i)
        g.chip[(size_t) i] = { chipX, cyChip[(size_t) i] - chipH * 0.5f, chipW, chipH };
    return g;
}

int ScopePanel::hitTest (juce::Point<float> p, const Geometry& g) const
{
    int best = -1;
    float bestD = 1.0e9f;
    for (int i = 0; i < 3; ++i)
    {
        const float ly = g.lineY[(size_t) i];
        const float dDot = p.getDistanceFrom ({ g.wave.getRight(), ly });
        if (dDot <= 10.0f && dDot < bestD) { best = i; bestD = dDot; }
        if (g.chip[(size_t) i].contains (p) && 0.5f < bestD) { best = i; bestD = 0.5f; }
        if (p.x >= g.wave.getX() && p.x <= g.wave.getRight())
        {
            const float dy = juce::jmin (std::abs (p.y - ly), std::abs (p.y - (2.0f * g.cy - ly)));
            if (dy <= 4.0f && dy + 1.0f < bestD) { best = i; bestD = dy + 1.0f; }
        }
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
        dragSign = e.position.y > g.cy ? -1.0f : 1.0f;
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
    setDb (dragging, dragStartDb + dragSign * (-dy) / g.half * 60.0f * scale);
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
    editor.setColour (juce::TextEditor::outlineColourId, lines[(size_t) i].colour);
    editor.setColour (juce::TextEditor::focusedOutlineColourId, lines[(size_t) i].colour);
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

void ScopePanel::resized() {}

void ScopePanel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (b, 10.0f);
    g.setColour (border);
    g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);

    const auto geo = computeGeometry();
    const float padX = 14.0f;

    // ---------- en-tete : dernier coup, legende, longueur du scope ----------
    {
        const float peak = proc.lastPeakDb.load(), gdb = proc.lastGainDb.load();
        float x = padX;
        const float y = 10.0f, h = 26.0f;
        auto seg = [&] (const juce::String& s, const juce::Font& f, juce::Colour c, float gap)
        {
            const float w = textWidth (f, s);
            g.setFont (f);
            g.setColour (c);
            g.drawText (s, juce::Rectangle<float> (x, y, w + 2.0f, h), juce::Justification::centredLeft);
            x += w + gap;
        };
        seg ("LAST HIT", font (10.0f, true), dim, 10.0f);
        seg (peak > -90.0f ? juce::String (peak, 1) + " dB" : juce::String ("-"), font (12.0f), text, 10.0f);
        {
            juce::Path a;
            a.startNewSubPath (x + 1.0f, y + h * 0.5f);   a.lineTo (x + 12.0f, y + h * 0.5f);
            a.startNewSubPath (x + 8.5f, y + h * 0.5f - 3.5f);  a.lineTo (x + 12.0f, y + h * 0.5f);  a.lineTo (x + 8.5f, y + h * 0.5f + 3.5f);
            g.setColour (faint);
            g.strokePath (a, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            x += 24.0f;
        }
        seg ("GAIN", font (10.0f, true), dim, 10.0f);
        seg ((gdb > 0.05f ? "+" : "") + juce::String (gdb, 1) + " dB", font (12.0f), violet, 14.0f);
        g.setColour (controlBd);
        g.fillRect (x, y + 6.0f, 1.0f, 14.0f);
        x += 16.0f;
        g.setColour (inFill.brighter (0.15f));
        g.fillRoundedRectangle (x, y + 8.0f, 10.0f, 10.0f, 2.0f);
        x += 16.0f;
        seg ("In", font (11.0f), dim, 14.0f);
        g.setColour (outFill);
        g.fillRoundedRectangle (x, y + 8.0f, 10.0f, 10.0f, 2.0f);
        x += 16.0f;
        seg ("Out", font (11.0f), dim, 0.0f);

        // longueur du scope : segments a droite
        const float cur = proc.apvts.getRawParameterValue ("scopebars")->load();
        const float right = b.getWidth() - padX;
        const float barsW = textWidth (font (11.0f), "bars");
        const float segW = 34.0f, segH = 24.0f;
        const float segsRight = right - barsW - 8.0f;
        const float segsLeft = segsRight - 6.0f * segW;
        g.setFont (font (11.0f));
        g.setColour (dim);
        g.drawText ("bars", juce::Rectangle<float> (right - barsW - 2.0f, y, barsW + 2.0f, h), juce::Justification::centredRight);
        g.setFont (font (10.0f, true));
        g.drawText ("SCOPE", juce::Rectangle<float> (segsLeft - 60.0f, y, 52.0f, h), juce::Justification::centredRight);

        const juce::Rectangle<float> all (segsLeft, y + 1.0f, 6.0f * segW, segH);
        g.setColour (control);
        g.fillRoundedRectangle (all, 6.0f);
        for (int k = 0; k < 6; ++k)
        {
            juce::Rectangle<float> r (segsLeft + (float) k * segW, y + 1.0f, segW, segH);
            segRects[k] = r;
            const bool on = std::abs (cur - segValues[k]) < 0.001f;
            if (on)
            {
                g.setColour (controlOn);
                g.fillRect (r.reduced (0.0f, 0.5f));
            }
            if (k > 0)
            {
                g.setColour (controlBd);
                g.fillRect (r.getX(), r.getY(), 1.0f, r.getHeight());
            }
            g.setColour (on ? textBright : dim);
            g.setFont (font (11.0f, on));
            g.drawText (segLabels[k], r, juce::Justification::centred);
        }
        g.setColour (controlBd);
        g.drawRoundedRectangle (all, 6.0f, 1.0f);
    }

    // ---------- donnees ----------
    const int cols = HitLevelerAudioProcessor::scopeCols;
    const int W = juce::jmax (2, (int) geo.wave.getWidth());
    const int w0 = proc.scopeWrite.load (std::memory_order_acquire);
    std::vector<float> hin ((size_t) W), hout ((size_t) W), gdbv ((size_t) W);
    for (int px = 0; px < W; ++px)
    {
        const int c0 = (int) ((int64_t) px * cols / W);
        const int c1 = juce::jmax (c0 + 1, (int) ((int64_t) (px + 1) * cols / W));
        float mi = 0.0f, mo = 0.0f, gBest = 0.0f;
        for (int c = c0; c < c1; ++c)
        {
            const size_t k = (size_t) ((w0 + c) % cols);
            mi = juce::jmax (mi, proc.scopeIn[k].load (std::memory_order_relaxed));
            mo = juce::jmax (mo, proc.scopeOut[k].load (std::memory_order_relaxed));
            const float gd = juce::jlimit (-12.0f, 12.0f, juce::Decibels::gainToDecibels (proc.scopeGain[k].load (std::memory_order_relaxed), -24.0f));
            if (std::abs (gd) >= std::abs (gBest)) gBest = gd;
        }
        hin[(size_t) px]  = dbToHeight (juce::Decibels::gainToDecibels (mi, -60.0f), geo.half);
        hout[(size_t) px] = dbToHeight (juce::Decibels::gainToDecibels (mo, -60.0f), geo.half);
        gdbv[(size_t) px] = gBest;
    }

    // marqueurs de temps (mesures, temps)
    const double ppq = proc.scopePpq.load();
    const double barLen = juce::jmax (0.001, proc.scopeBarLenPpq.load());
    const int beats = juce::jmax (1, proc.scopeBeatsPerBar.load());
    const float barsWin = juce::jmax (0.25f, proc.apvts.getRawParameterValue ("scopebars")->load());
    auto forEachMarker = [&] (auto&& fn)
    {
        const float left = geo.wave.getX(), width = geo.wave.getWidth();
        if (ppq >= 0.0)
        {
            const double barsNow = ppq / barLen;
            for (int k = (int) std::floor (barsNow - barsWin) - 1; k <= (int) std::ceil (barsNow); ++k)
                for (int j = 0; j < beats; ++j)
                {
                    const double pos = k + (double) j / beats;
                    const float x = left + width - (float) ((barsNow - pos) / barsWin) * width;
                    if (x >= left && x <= left + width) fn (x, j == 0, k);
                }
        }
        else
        {
            for (int k = 0; k <= (int) std::ceil (barsWin); ++k)
                for (int j = 0; j < beats; ++j)
                {
                    const float x = left + (float) ((k + (double) j / beats) / barsWin) * width;
                    if (x >= left && x < left + width) fn (x, j == 0, k);
                }
        }
    };
    auto drawMarkers = [&] (const juce::Rectangle<float>& area)
    {
        forEachMarker ([&] (float x, bool isBar, int)
        {
            if (isBar)               { g.setColour (juce::Colour (0xff2f3541)); g.fillRect (x, area.getY(), 1.0f, area.getHeight()); }
            else if (barsWin <= 2.0f) { g.setColour (juce::Colour (0xff181c22)); g.fillRect (x, area.getY(), 1.0f, area.getHeight()); }
        });
    };

    // ---------- zone de niveau ----------
    g.setColour (plotBg);
    g.fillRoundedRectangle (geo.wave, 6.0f);
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (geo.wave.toNearestInt());

        // fenetre de traitement entre Min et Max
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        g.fillRect (geo.wave.getX(), geo.lineY[0], geo.wave.getWidth(), geo.lineY[2] - geo.lineY[0]);
        g.fillRect (geo.wave.getX(), 2.0f * geo.cy - geo.lineY[2], geo.wave.getWidth(), geo.lineY[2] - geo.lineY[0]);

        g.setColour (juce::Colour (0xff1b1f26));
        for (float db : { -12.0f, -24.0f, -36.0f, -48.0f })
        {
            const float hh = dbToHeight (db, geo.half);
            g.fillRect (geo.wave.getX(), geo.cy - hh, geo.wave.getWidth(), 1.0f);
            g.fillRect (geo.wave.getX(), geo.cy + hh, geo.wave.getWidth(), 1.0f);
        }
        g.setColour (juce::Colour (0xff2a2f38));
        g.fillRect (geo.wave.getX(), geo.cy, geo.wave.getWidth(), 1.0f);
        drawMarkers (geo.wave);

        // entree puis sortie (aplats opaques)
        auto envelope = [&] (const std::vector<float>& h)
        {
            juce::Path p;
            p.startNewSubPath (geo.wave.getX(), geo.cy - h[0]);
            for (int px = 1; px < W; ++px) p.lineTo (geo.wave.getX() + (float) px, geo.cy - h[(size_t) px]);
            for (int px = W - 1; px >= 0; --px) p.lineTo (geo.wave.getX() + (float) px, geo.cy + h[(size_t) px]);
            p.closeSubPath();
            return p;
        };
        g.setColour (inFill);
        g.fillPath (envelope (hin));
        g.setColour (outFill);
        g.fillPath (envelope (hout));

        // liseres discrets sur la sortie, seulement ou il y a du signal
        juce::Path edgeTop, edgeBot;
        bool run = false;
        for (int px = 0; px < W; ++px)
        {
            const float x = geo.wave.getX() + (float) px;
            if (hout[(size_t) px] > 0.4f)
            {
                if (! run) { edgeTop.startNewSubPath (x, geo.cy - hout[(size_t) px]); edgeBot.startNewSubPath (x, geo.cy + hout[(size_t) px]); run = true; }
                else       { edgeTop.lineTo (x, geo.cy - hout[(size_t) px]);          edgeBot.lineTo (x, geo.cy + hout[(size_t) px]); }
            }
            else run = false;
        }
        g.setColour (outEdge.withAlpha (0.35f));
        g.strokePath (edgeTop, juce::PathStrokeType (1.0f));
        g.strokePath (edgeBot, juce::PathStrokeType (1.0f));

        // lignes Max / Target / Min
        for (int i = 0; i < 3; ++i)
        {
            const float a = (hover == i || dragging == i) ? 1.0f : 0.75f;
            g.setColour (lines[(size_t) i].colour.withAlpha (a));
            g.fillRect (geo.wave.getX(), geo.lineY[(size_t) i], geo.wave.getWidth(), 1.0f);
            g.setColour (lines[(size_t) i].colour.withAlpha (0.35f));
            const float mirror = 2.0f * geo.cy - geo.lineY[(size_t) i];
            const float dashes[] = { 4.0f, 4.0f };
            g.drawDashedLine ({ geo.wave.getX(), mirror, geo.wave.getRight(), mirror }, dashes, 2, 1.0f);
        }

        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.fillRect (geo.wave.getRight() - 1.0f, geo.wave.getY(), 1.0f, geo.wave.getHeight());

        g.setColour (faint);
        g.setFont (font (9.0f));
        for (float db : { -12.0f, -24.0f, -36.0f })
            g.drawText (juce::String ((int) db), juce::Rectangle<float> (geo.wave.getX() + 8.0f, geo.cy - dbToHeight (db, geo.half) + 1.0f, 40.0f, 11.0f), juce::Justification::centredLeft);
        g.drawText ("-48 dB", juce::Rectangle<float> (geo.wave.getX() + 8.0f, geo.cy - dbToHeight (-48.0f, geo.half) + 1.0f, 48.0f, 11.0f), juce::Justification::centredLeft);
    }
    g.setColour (plotBd);
    g.drawRoundedRectangle (geo.wave.reduced (0.5f), 6.0f, 1.0f);

    // ---------- piste de gain ----------
    g.setColour (plotBg);
    g.fillRoundedRectangle (geo.gain, 6.0f);
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (geo.gain.toNearestInt());
        const float gcy = geo.gain.getCentreY();
        const float gHalf = geo.gain.getHeight() * 0.5f - 4.0f;

        g.setColour (juce::Colour (0xff1b1f26));
        g.fillRect (geo.gain.getX(), gcy - gHalf, geo.gain.getWidth(), 1.0f);
        g.fillRect (geo.gain.getX(), gcy + gHalf, geo.gain.getWidth(), 1.0f);
        g.setColour (juce::Colour (0xff2a2f38));
        g.fillRect (geo.gain.getX(), gcy, geo.gain.getWidth(), 1.0f);
        drawMarkers (geo.gain);

        juce::Path fill, line;
        fill.startNewSubPath (geo.gain.getX(), gcy);
        for (int px = 0; px < W; ++px)
        {
            const float x = geo.gain.getX() + (float) px;
            const float y = gcy - gdbv[(size_t) px] / 12.0f * gHalf;
            fill.lineTo (x, y);
            if (px == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
        }
        fill.lineTo (geo.gain.getX() + (float) (W - 1), gcy);
        fill.closeSubPath();
        g.setColour (gainFill);
        g.fillPath (fill);
        g.setColour (gainEdge.withAlpha (0.7f));
        g.strokePath (line, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved));

        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.fillRect (geo.gain.getRight() - 1.0f, geo.gain.getY(), 1.0f, geo.gain.getHeight());

        g.setColour (faint);
        g.setFont (font (9.0f));
        g.drawText ("+12", juce::Rectangle<float> (geo.gain.getX() + 8.0f, geo.gain.getY() + 1.0f, 40.0f, 11.0f), juce::Justification::centredLeft);
        g.drawText ("0", juce::Rectangle<float> (geo.gain.getX() + 8.0f, gcy - 5.0f, 40.0f, 11.0f), juce::Justification::centredLeft);
        g.drawText ("-12 dB", juce::Rectangle<float> (geo.gain.getX() + 8.0f, geo.gain.getBottom() - 12.0f, 48.0f, 11.0f), juce::Justification::centredLeft);
    }
    g.setColour (plotBd);
    g.drawRoundedRectangle (geo.gain.reduced (0.5f), 6.0f, 1.0f);

    // ---------- libelles de mesures ----------
    g.setColour (faint);
    g.setFont (font (9.0f));
    forEachMarker ([&] (float x, bool isBar, int k)
    {
        if (isBar && k >= 0)
            g.drawText ("Bar " + juce::String (k + 1), juce::Rectangle<float> (x + 3.0f, geo.axis.getY(), 50.0f, geo.axis.getHeight()), juce::Justification::centredLeft);
    });

    // ---------- poignees et etiquettes ----------
    for (int i = 0; i < 3; ++i)
    {
        const auto col = lines[(size_t) i].colour;
        const auto chip = geo.chip[(size_t) i];
        const juce::Point<float> dot (geo.wave.getRight(), geo.lineY[(size_t) i]);
        const bool active = (hover == i || dragging == i);

        if (std::abs (chip.getCentreY() - dot.y) > 1.0f)
        {
            g.setColour (col.withAlpha (0.5f));
            g.drawLine (dot.x, dot.y, chip.getX(), chip.getCentreY(), 1.0f);
        }
        g.setColour (juce::Colour (0xff1c2027));
        g.fillRoundedRectangle (chip, 5.0f);
        g.setColour (active ? col : col.withAlpha (0.85f));
        g.drawRoundedRectangle (chip.reduced (0.5f), 5.0f, 1.0f);

        g.setFont (font (10.0f, true));
        g.setColour (col.brighter (0.25f));
        g.drawText (lines[(size_t) i].label, chip.withTrimmedLeft (8.0f), juce::Justification::centredLeft);
        g.setFont (font (11.0f));
        g.setColour (text);
        g.drawText (juce::String (getDb (i), 1) + " dB", chip.withTrimmedRight (8.0f), juce::Justification::centredRight);

        g.setColour (panel);
        g.fillEllipse (dot.x - 8.0f, dot.y - 8.0f, 16.0f, 16.0f);
        g.setColour (col);
        const float rr = active ? 7.0f : 6.0f;
        g.fillEllipse (dot.x - rr, dot.y - rr, rr * 2.0f, rr * 2.0f);
    }

    // etiquette du gain, en face de la piste de gain
    {
        const juce::Rectangle<float> chip (geo.wave.getRight() + 16.0f, geo.gain.getCentreY() - 10.0f, 120.0f, 20.0f);
        const float gdb = proc.lastGainDb.load();
        g.setColour (juce::Colour (0xff1c2027));
        g.fillRoundedRectangle (chip, 5.0f);
        g.setColour (juce::Colour (0xff2f3541));
        g.drawRoundedRectangle (chip.reduced (0.5f), 5.0f, 1.0f);
        g.setFont (font (10.0f, true));
        g.setColour (violet);
        g.drawText ("GAIN", chip.withTrimmedLeft (8.0f), juce::Justification::centredLeft);
        g.setFont (font (11.0f));
        g.setColour (text);
        g.drawText ((gdb > 0.05f ? "+" : "") + juce::String (gdb, 1) + " dB", chip.withTrimmedRight (8.0f), juce::Justification::centredRight);
    }
}

//==============================================================================
HitLevelerAudioProcessorEditor::KnobCell::KnobCell (HitLevelerAudioProcessor& p, const char* id, const char* cap,
                                                    juce::Colour accent, bool primary)
{
    caption.setText (cap, juce::dontSendNotification);
    caption.setJustificationType (juce::Justification::centred);
    caption.setFont (font (10.0f, true));
    caption.setColour (juce::Label::textColourId, dim);
    addAndMakeVisible (caption);

    slider.getProperties().set ("primary", primary);
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 18);
    slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxTextColourId, text);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, id, slider);
    if (auto* prm = p.apvts.getParameter (id))
        slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    addAndMakeVisible (slider);
}

void HitLevelerAudioProcessorEditor::KnobCell::resized()
{
    // le potard est colle sous le titre, avec sa valeur juste en dessous
    const bool primary = (bool) slider.getProperties().getWithDefault ("primary", false);
    auto r = getLocalBounds();
    caption.setBounds (r.removeFromTop (14));
    r.removeFromTop (2);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (84, getWidth()), 18);
    slider.setBounds (r.removeFromTop ((primary ? 64 : 46) + 6 + 18));
}

void HitLevelerAudioProcessorEditor::Panel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (b, 10.0f);
    g.setColour (border);
    g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);
    g.setColour (dim);
    g.setFont (font (10.0f, true));
    g.drawText (title, 12, 8, getWidth() - 24, 14, juce::Justification::centredLeft);
}

void HitLevelerAudioProcessorEditor::Panel::resized()
{
    auto r = getLocalBounds().withTrimmedTop (26).reduced (12, 0);
    if (cells.empty()) return;
    const int cw = r.getWidth() / (int) cells.size();
    for (auto* c : cells)
        c->setBounds (r.removeFromLeft (cw));
}

HitLevelerAudioProcessorEditor::KnobCell* HitLevelerAudioProcessorEditor::addKnob (Panel& panelRef, const char* id, const char* cap,
                                                                                    juce::Colour accent, bool primary, const char* hint)
{
    auto cell = std::make_unique<KnobCell> (proc, id, cap, accent, primary);
    cell->hint = hint;
    cell->addMouseListener (this, true);
    auto* raw = cell.get();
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

    addAndMakeVisible (scope);
    addAndMakeVisible (levelPanel);
    addAndMakeVisible (limitPanel);
    addAndMakeVisible (detectPanel);
    addAndMakeVisible (timingPanel);

    addKnob (levelPanel, "target",   "TARGET", teal,  true, "Target: the level every detected hit is brought to.");
    addKnob (levelPanel, "minthr",   "MIN",    amber, true, "Min: hits quieter than this are left untouched (ghost notes, bleed).");
    addKnob (levelPanel, "maxthr",   "MAX",    coral, true, "Max: hits louder than this are left untouched.");
    addKnob (levelPanel, "amount",   "AMOUNT", teal,  true, "Amount: how far each hit is moved toward the target (0 = off, 100 % = exact).");

    addKnob (limitPanel, "maxboost", "BOOST",  steel, false, "Boost: the most gain a quiet hit can receive.");
    addKnob (limitPanel, "maxcut",   "CUT",    steel, false, "Cut: the most gain a loud hit can lose.");

    addKnob (detectPanel, "dethp",   "HP",     steel, false, "Detect HP: high-pass on the detection signal only, the audio is not filtered. Off at the minimum.");
    addKnob (detectPanel, "detlp",   "LP",     steel, false, "Detect LP: low-pass on the detection signal only, the audio is not filtered. Off at the maximum.");

    addKnob (timingPanel, "attack",  "ATTACK",    steel, false, "Attack: how fast the gain moves into a hit.");
    addKnob (timingPanel, "release", "RELEASE",   steel, false, "Release: how fast the gain returns to 0 dB after a hit.");
    addKnob (timingPanel, "look",    "LOOKAHEAD", steel, false, "Lookahead: the delay used to see each hit coming. This is the plugin latency.");
    addKnob (timingPanel, "window",  "WINDOW",    steel, false, "Window: how long after a hit starts its peak is measured.");
    addKnob (timingPanel, "hold",    "HOLD",      steel, false, "Hold: the longest time one gain value is kept on a hit.");
    addKnob (timingPanel, "retrig",  "RETRIG",    steel, false, "Retrigger: how much louder a new hit must be to count as a new one during a decay.");

    for (auto* b : { &prevButton, &nextButton, &presetButton, &abA, &abB, &bypassButton })
        addAndMakeVisible (b);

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
    abA.onClick = [this] { if (abA.getToggleState()) proc.selectAB (0); };
    abB.onClick = [this] { if (abB.getToggleState()) proc.selectAB (1); };

    bypassButton.setClickingTogglesState (true);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "bypass", bypassButton);

    constrainer.setSizeLimits (1040, 600, 2000, 1300);
    setConstrainer (&constrainer);
    setResizable (true, false);
    addAndMakeVisible (resizer);
    setSize (juce::jlimit (1040, 2000, proc.uiWidth), juce::jlimit (600, 1300, proc.uiHeight));
    startTimerHz (10);
}

HitLevelerAudioProcessorEditor::~HitLevelerAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void HitLevelerAudioProcessorEditor::timerCallback()
{
    repaint (0, 0, getWidth(), headerH);
    const auto name = proc.getPresetName (proc.getCurrentPreset());
    if (presetButton.getButtonText() != name) presetButton.setButtonText (name);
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
    for (auto& c : cells)
        if (c.get() == e.originalComponent || c->isParentOf (e.originalComponent))
        {
            hintText = c->hint;
            repaint (0, getHeight() - statusH, getWidth(), statusH);
            return;
        }
}

void HitLevelerAudioProcessorEditor::mouseExit (const juce::MouseEvent&)
{
    hintText = idleHint;
    repaint (0, getHeight() - statusH, getWidth(), statusH);
}

void HitLevelerAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient::vertical (bgTop, 0.0f, bgBottom, (float) getHeight()));
    g.fillAll();

    // en-tete
    g.setColour (bar);
    g.fillRect (0, 0, getWidth(), headerH);
    g.setColour (border);
    g.fillRect (0, headerH - 1, getWidth(), 1);

    g.setColour (teal);
    const float lx = 16.0f, ly = 15.0f;
    g.fillRoundedRectangle (lx + 2.0f,  ly + 8.0f, 3.0f, 6.0f,  1.5f);
    g.fillRoundedRectangle (lx + 7.0f,  ly + 5.0f, 3.0f, 12.0f, 1.5f);
    g.fillRoundedRectangle (lx + 12.0f, ly + 3.0f, 3.0f, 16.0f, 1.5f);
    g.fillRoundedRectangle (lx + 17.0f, ly + 7.0f, 3.0f, 8.0f,  1.5f);
    g.setColour (text);
    g.setFont (font (15.0f, true));
    g.drawText ("Hit Leveler", 48, 0, 200, headerH, juce::Justification::centredLeft);

    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0;
    const auto latency = juce::String ((double) proc.getLatencySamples() / sr * 1000.0, 1) + " ms";
    g.setFont (font (11.0f));
    g.setColour (dim);
    const int latRight = bypassButton.getX() - 16;
    const float lw = textWidth (font (11.0f), latency);
    g.setColour (juce::Colour (0xffc9cfdb));
    g.drawText (latency, juce::Rectangle<float> ((float) latRight - lw - 2.0f, 0.0f, lw + 4.0f, (float) headerH), juce::Justification::centredRight);
    g.setColour (dim);
    g.drawText ("Latency", juce::Rectangle<float> ((float) latRight - lw - 54.0f, 0.0f, 50.0f, (float) headerH), juce::Justification::centredRight);

    // barre d'etat
    const int sy = getHeight() - statusH;
    g.setColour (bar);
    g.fillRect (0, sy, getWidth(), statusH);
    g.setColour (border);
    g.fillRect (0, sy, getWidth(), 1);
    g.setColour (dim);
    g.setFont (font (11.0f));
    g.drawText (hintText, 16, sy, getWidth() - 60, statusH, juce::Justification::centredLeft);
}

void HitLevelerAudioProcessorEditor::resized()
{
    const int W = getWidth(), H = getHeight();
    proc.uiWidth = W;
    proc.uiHeight = H;

    // en-tete : presets, A/B, bypass
    const int cw = 28 + 6 + 230 + 6 + 28 + 12 + 70;
    int x = (W - cw) / 2;
    prevButton.setBounds (x, 12, 28, 28);   x += 34;
    presetButton.setBounds (x, 12, 230, 28); x += 236;
    nextButton.setBounds (x, 12, 28, 28);   x += 40;
    abA.setBounds (x, 13, 34, 26);
    abB.setBounds (x + 36, 13, 34, 26);
    bypassButton.setBounds (W - 16 - 66, 13, 66, 26);

    // scope puis potards
    const int top = headerH + 14;
    const int scopeH = H - top - 12 - controlsH - 10 - statusH;
    scope.setBounds (16, top, W - 32, scopeH);

    const int cy = top + scopeH + 12;
    const float weights[4] = { 5.4f, 2.0f, 2.0f, 6.0f };
    const float total = weights[0] + weights[1] + weights[2] + weights[3];
    const int avail = W - 32 - 3 * 8;
    Panel* panels[4] = { &levelPanel, &limitPanel, &detectPanel, &timingPanel };
    int px = 16;
    for (int i = 0; i < 4; ++i)
    {
        const int pw = (i == 3) ? (W - 16 - px) : (int) std::round (avail * weights[i] / total);
        panels[i]->setBounds (px, cy, pw, controlsH);
        px += pw + 8;
    }

    resizer.setBounds (W - 20, H - 22, 16, 16);
}
