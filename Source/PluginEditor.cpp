#include "PluginEditor.h"

using namespace hlcol;

//==============================================================================
KnobLookAndFeel::KnobLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, text);
}

juce::Label* KnobLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (juce::Font (juce::FontOptions (12.5f)));
    l->setJustificationType (juce::Justification::centred);
    return l;
}

void KnobLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, juce::Slider& s)
{
    auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float d = juce::jmin (area.getWidth(), area.getHeight());
    auto c = area.withSizeKeepingCentre (d, d).getCentre();
    const float r = d * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);

    // piste
    juce::Path track;
    track.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, endAngle, true);
    g.setColour (panelHi);
    g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // arc de valeur (depuis la gauche)
    juce::Path val;
    val.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, angle, true);
    g.setColour (accent);
    g.strokePath (val, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // corps
    const float br = r - 9.0f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff343944), c.x, c.y - br,
                                             juce::Colour (0xff1b1e24), c.x, c.y + br, false));
    g.fillEllipse (c.x - br, c.y - br, br * 2, br * 2);
    g.setColour (juce::Colour (0xff0d0e11));
    g.drawEllipse (c.x - br, c.y - br, br * 2, br * 2, 1.0f);

    // repere
    juce::Path p;
    p.addRoundedRectangle (-1.5f, -br + 3.0f, 3.0f, br * 0.45f, 1.5f);
    g.setColour (juce::Colours::white);
    g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

//==============================================================================
ScopeComponent::ScopeComponent (HitLevelerAudioProcessor& p) : proc (p)
{
    startTimerHz (30);
}

void ScopeComponent::drawThresholdLine (juce::Graphics& g, juce::Rectangle<float> wave, const char* id,
                                        const char* label, juce::Colour c)
{
    const float db = proc.apvts.getRawParameterValue (id)->load();
    const float half = wave.getHeight() * 0.5f;
    const float hh = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f) * (half - 1.0f);
    const float cy = wave.getCentreY();

    g.setColour (c.withAlpha (0.75f));
    g.fillRect (wave.getX(), cy - hh, wave.getWidth(), 1.0f);
    g.fillRect (wave.getX(), cy + hh, wave.getWidth(), 1.0f);

    g.setFont (11.0f);
    int ly = (int) (cy - hh) - 14;
    if (ly < (int) wave.getY() + 1) ly = (int) (cy - hh) + 3;   // pres du bord haut : on ecrit sous la ligne
    if (juce::String (label) == "Max")
        g.drawText (label, (int) wave.getRight() - 86, ly, 80, 13, juce::Justification::right);   // a droite pour ne pas chevaucher Target
    else
        g.drawText (label, (int) wave.getX() + 6, ly, 80, 13, juce::Justification::left);
}

void ScopeComponent::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (b, 8.0f);

    auto area = b.reduced (10.0f);
    auto header = area.removeFromTop (18.0f);
    area.removeFromTop (4.0f);
    auto gainArea = area.removeFromBottom (58.0f);
    area.removeFromBottom (8.0f);
    auto wave = area;

    // lecture du dernier coup
    g.setColour (dim);
    g.setFont (12.0f);
    g.drawText ("Dernier coup : " + juce::String (proc.lastPeakDb.load(), 1) + " dB   >   gain "
                    + juce::String (proc.lastGainDb.load(), 1, false) + " dB",
                header.toNearestInt(), juce::Justification::centredLeft);

    g.setColour (grey);
    g.fillRect (header.getRight() - 150.0f, header.getCentreY() - 3.0f, 8.0f, 6.0f);
    g.setColour (dim);
    g.drawText ("avant", (int) header.getRight() - 138, (int) header.getY(), 40, (int) header.getHeight(), juce::Justification::centredLeft);
    g.setColour (green);
    g.fillRect (header.getRight() - 90.0f, header.getCentreY() - 3.0f, 8.0f, 6.0f);
    g.setColour (dim);
    g.drawText ("apres", (int) header.getRight() - 78, (int) header.getY(), 40, (int) header.getHeight(), juce::Justification::centredLeft);

    // fonds
    g.setColour (juce::Colour (0xff0f1114));
    g.fillRoundedRectangle (wave, 4.0f);
    g.fillRoundedRectangle (gainArea, 4.0f);
    g.setColour (juce::Colour (0xff2a2e37));
    g.fillRect (wave.getX(), wave.getCentreY(), wave.getWidth(), 1.0f);
    g.fillRect (gainArea.getX(), gainArea.getCentreY(), gainArea.getWidth(), 1.0f);

    // colonnes
    const int W = juce::jmax (1, (int) wave.getWidth());
    const int cols = HitLevelerAudioProcessor::scopeCols;
    const int w0 = proc.scopeWrite.load (std::memory_order_acquire);
    const float half = wave.getHeight() * 0.5f - 1.0f;
    const float cy = wave.getCentreY();
    const float gHalf = gainArea.getHeight() * 0.5f - 1.0f;
    const float gcy = gainArea.getCentreY();

    for (int px = 0; px < W; ++px)
    {
        const int k = (w0 + (int) ((int64_t) px * cols / W)) % cols;
        const float x = wave.getX() + (float) px;

        const float hin  = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (proc.scopeIn[(size_t) k].load(),  -60.0f) + 60.0f) / 60.0f) * half;
        const float hout = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (proc.scopeOut[(size_t) k].load(), -60.0f) + 60.0f) / 60.0f) * half;

        if (hin > 0.5f)
        {
            g.setColour (grey);
            g.fillRect (x, cy - hin, 1.0f, hin * 2.0f + 1.0f);
        }
        if (hout > 0.5f)
        {
            g.setColour (green);
            g.fillRect (x, cy - hout, 1.0f, hout * 2.0f + 1.0f);
        }

        const float gdb = juce::jlimit (-12.0f, 12.0f, juce::Decibels::gainToDecibels (proc.scopeGain[(size_t) k].load(), -24.0f));
        const float yy = gcy - gdb / 12.0f * gHalf;
        g.setColour (orange);
        g.fillRect (gainArea.getX() + (float) px, juce::jmin (gcy, yy), 1.0f, std::abs (gcy - yy) + 1.0f);
    }

    drawThresholdLine (g, wave, "target", "Target", green);
    drawThresholdLine (g, wave, "minthr", "Min",    orange);
    drawThresholdLine (g, wave, "maxthr", "Max",    red);

    g.setColour (dim);
    g.setFont (11.0f);
    g.drawText ("Gain  +/-12 dB", (int) gainArea.getX() + 6, (int) gainArea.getY() + 2, 120, 13, juce::Justification::left);
}

//==============================================================================
HitLevelerAudioProcessorEditor::HitLevelerAudioProcessorEditor (HitLevelerAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), scope (p)
{
    setLookAndFeel (&laf);
    addAndMakeVisible (scope);

    // rangee 1 : leveling
    addKnob ("target",   "TARGET",     green,  0);
    addKnob ("minthr",   "MIN THR",    orange, 0);
    addKnob ("maxthr",   "MAX THR",    red,    0);
    addKnob ("amount",   "AMOUNT",     green,  0);
    addKnob ("maxboost", "MAX BOOST",  blue,   0);
    addKnob ("maxcut",   "MAX CUT",    blue,   0);

    // rangee 2 : detection et timing
    addKnob ("dethp",     "DETECT HP",  blue, 1);
    addKnob ("detlp",     "DETECT LP",  blue, 1);
    addKnob ("attack",    "ATTACK",     blue, 1);
    addKnob ("release",   "RELEASE",    blue, 1);
    addKnob ("look",      "LOOKAHEAD",  blue, 1);
    addKnob ("window",    "PEAK WIN",   blue, 1);
    addKnob ("hold",      "HOLD",       blue, 1);
    addKnob ("retrig",    "RETRIGGER",  blue, 1);
    addKnob ("scopebars", "SCOPE",      blue, 1);

    setResizable (false, false);
    setSize (900, 650);
}

HitLevelerAudioProcessorEditor::~HitLevelerAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void HitLevelerAudioProcessorEditor::addKnob (const char* id, const char* name, juce::Colour accent, int row)
{
    auto k = std::make_unique<Knob>();
    k->row = row;
    k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 86, 18);
    k->slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    k->slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    k->slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k->slider.setColour (juce::Slider::textBoxBackgroundColourId, panel);
    k->slider.setColour (juce::Slider::textBoxTextColourId, text);
    k->slider.setDoubleClickReturnValue (true, proc.apvts.getParameter (id)->convertFrom0to1 (
                                                  proc.apvts.getParameter (id)->getDefaultValue()));
    k->label.setText (name, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (juce::Font (juce::FontOptions (11.5f)));
    k->label.setColour (juce::Label::textColourId, dim);
    k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k->slider);
    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    knobs.push_back (std::move (k));
}

void HitLevelerAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);

    g.setColour (text);
    g.setFont (juce::Font (juce::FontOptions (20.0f, juce::Font::bold)));
    g.drawText ("HIT LEVELER", 16, 8, 200, 28, juce::Justification::centredLeft);
    g.setColour (dim);
    g.setFont (12.0f);
    g.drawText ("egalise le niveau de chaque coup, sans compresser", 200, 8, 400, 28, juce::Justification::centredLeft);
    g.drawText ("Latence : " + juce::String (proc.getLatencySamples()) + " samples", getWidth() - 216, 8, 200, 28,
                juce::Justification::centredRight);

    // titres de section
    g.setColour (dim);
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    g.drawText ("LEVELING", 16, 322, 200, 14, juce::Justification::left);
    g.drawText ("DETECTION ET TIMING", 16, 484, 300, 14, juce::Justification::left);
}

void HitLevelerAudioProcessorEditor::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (40);
    scope.setBounds (r.removeFromTop (272).reduced (12, 0));

    const int rowY[2] = { 338, 500 };
    const int rowH[2] = { 140, 140 };

    for (int row = 0; row < 2; ++row)
    {
        std::vector<Knob*> rk;
        for (auto& k : knobs) if (k->row == row) rk.push_back (k.get());
        if (rk.empty()) continue;
        const int cw = (getWidth() - 24) / (int) rk.size();
        for (size_t i = 0; i < rk.size(); ++i)
        {
            juce::Rectangle<int> cell (12 + (int) i * cw, rowY[row], cw, rowH[row]);
            rk[i]->label.setBounds (cell.removeFromTop (16));
            rk[i]->slider.setBounds (cell);
        }
    }
}
