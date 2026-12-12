#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
using Param = juce::AudioParameterFloat;

std::unique_ptr<Param> makeFloat (const char* id, const char* name, float lo, float hi, float step,
                                  float def, const juce::String& suffix, float skewCentre = -1.0f,
                                  int decimals = 1)
{
    juce::NormalisableRange<float> range (lo, hi, step);
    if (skewCentre > 0.0f)
        range.setSkewForCentre (skewCentre);

    auto attrs = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction ([suffix, decimals] (float v, int) { return juce::String (v, decimals) + suffix; })
        .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); });

    return std::make_unique<Param> (juce::ParameterID { id, 1 }, name, range, def, attrs);
}

// Filtres de detection : affichent "Off" en position ouverte
std::unique_ptr<Param> makeFilter (const char* id, const char* name, float lo, float hi, float def,
                                   float skewCentre, bool offAtLow)
{
    juce::NormalisableRange<float> range (lo, hi, 1.0f);
    range.setSkewForCentre (skewCentre);

    auto attrs = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction ([offAtLow, lo, hi] (float v, int)
        {
            if (offAtLow ? v <= lo + 0.5f : v >= hi - 0.5f) return juce::String ("Off");
            return juce::String ((int) std::round (v)) + " Hz";
        })
        .withValueFromStringFunction ([offAtLow, lo, hi] (const juce::String& t)
        {
            if (t.trim().startsWithIgnoreCase ("off")) return offAtLow ? lo : hi;
            return t.getFloatValue();
        });

    return std::make_unique<Param> (juce::ParameterID { id, 1 }, name, range, def, attrs);
}

struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };

const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list =
    {
        { "Default Setting", {} },
        { "Snare, tight", { { "target", -10.0f }, { "amount", 100.0f }, { "minthr", -32.0f }, { "maxthr", 0.0f },
                            { "dethp", 150.0f }, { "detlp", 8000.0f } } },
        { "Kick, even",   { { "target", -10.0f }, { "amount", 100.0f }, { "minthr", -35.0f }, { "maxthr", 0.0f },
                            { "dethp", 20.0f }, { "detlp", 250.0f }, { "release", 80.0f } } },
        { "Gentle, 50 %", { { "target", -12.0f }, { "amount", 50.0f }, { "minthr", -35.0f }, { "maxthr", 0.0f } } }
    };
    return list;
}
}

juce::AudioProcessorValueTreeState::ParameterLayout HitLevelerAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (makeFloat ("target",  "Target",           -60.0f,   0.0f, 0.1f, -12.0f, " dB"));
    l.add (makeFloat ("amount",  "Amount",             0.0f, 100.0f, 1.0f, 100.0f, " %", -1.0f, 0));
    l.add (makeFloat ("minthr",  "Min threshold",    -60.0f,   0.0f, 0.1f, -35.0f, " dB"));
    l.add (makeFloat ("maxthr",  "Max threshold",    -60.0f,   0.0f, 0.1f,   0.0f, " dB"));
    l.add (makeFloat ("maxboost","Max boost",          0.0f,  24.0f, 0.1f,  12.0f, " dB"));
    l.add (makeFloat ("maxcut",  "Max cut",            0.0f,  24.0f, 0.1f,  12.0f, " dB"));
    l.add (makeFilter ("dethp",  "Detect HP",         20.0f, 2000.0f,  20.0f, 200.0f, true));
    l.add (makeFilter ("detlp",  "Detect LP",        200.0f, 20000.0f, 20000.0f, 2000.0f, false));
    l.add (makeFloat ("attack",  "Gain attack",        0.1f,   5.0f, 0.1f,   0.5f, " ms"));
    l.add (makeFloat ("release", "Gain release",       5.0f, 500.0f, 1.0f,  60.0f, " ms", 80.0f, 0));
    l.add (makeFloat ("look",    "Lookahead",          5.0f,  30.0f, 0.5f,  15.0f, " ms"));
    l.add (makeFloat ("window",  "Peak window",        2.0f,  20.0f, 0.5f,   8.0f, " ms"));
    l.add (makeFloat ("hold",    "Max hold",          20.0f, 1000.0f, 10.0f, 250.0f, " ms", 200.0f, 0));
    l.add (makeFloat ("retrig",  "Retrigger",          2.0f,  12.0f, 0.5f,   5.0f, " dB"));
    l.add (makeFloat ("scopebars","Scope length",      0.25f,  8.0f, 0.01f,  2.0f, " bars", 1.414f, 2));   // continu, echelle log (milieu geometrique)
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

HitLevelerAudioProcessor::HitLevelerAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (auto& a : scopeGain) a.store (1.0f);
}

bool HitLevelerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

hl::Params HitLevelerAudioProcessor::readParams() const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    hl::Params p;
    p.targetDb    = v ("target");
    p.amountPct   = v ("amount");
    p.minDb       = v ("minthr");
    p.maxDb       = v ("maxthr");
    p.maxBoostDb  = v ("maxboost");
    p.maxCutDb    = v ("maxcut");
    p.detectHpHz  = v ("dethp");
    p.detectLpHz  = v ("detlp");
    p.attackMs    = v ("attack");
    p.releaseMs   = v ("release");
    p.lookaheadMs = v ("look");
    p.windowMs    = v ("window");
    p.holdMs      = v ("hold");
    p.retrigDb    = v ("retrig");
    return p;
}

void HitLevelerAudioProcessor::prepareToPlay (double sampleRate, int)
{
    sampleRateHz = sampleRate;
    dsp.prepare (sampleRate);
    dsp.setParams (readParams());
    currentLatency = dsp.getLatencySamples();
    setLatencySamples (currentLatency);
    accIn = accInN = accOut = accOutN = 0.0f;
    accFlag = 0;
    seenHits = seenIgnored = 0;
    accCount = 0;
}

void HitLevelerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh = juce::jmin (buffer.getNumChannels(), 2);
    const int n = buffer.getNumSamples();
    if (numCh == 0) return;

    dsp.setParams (readParams());
    dsp.setBypass (apvts.getRawParameterValue ("bypass")->load() > 0.5f);
    dsp.setListen (listenOn.load());
    if (dsp.getLatencySamples() != currentLatency)
    {
        currentLatency = dsp.getLatencySamples();
        setLatencySamples (currentLatency);
    }

    // duree d'une mesure et position de lecture d'apres l'hote
    double bpm = 120.0;
    int tsNum = 4, tsDen = 4;
    double ppq = -1.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm())  if (*b > 0.0) bpm = *b;
            if (auto ts = pos->getTimeSignature())
            {
                if (ts->numerator > 0)   tsNum = ts->numerator;
                if (ts->denominator > 0) tsDen = ts->denominator;
            }
            if (auto p = pos->getPpqPosition())
                ppq = *p + (double) n / sampleRateHz * bpm / 60.0;
        }
    const double barQuarters = tsNum * (4.0 / tsDen);
    const double barSec = barQuarters * 60.0 / bpm;
    const double bars = apvts.getRawParameterValue ("scopebars")->load();
    const int dec = juce::jmax (1, (int) std::floor (bars * barSec * sampleRateHz / scopeCols));
    scopeBarLenPpq.store (barQuarters);
    scopeBeatsPerBar.store (tsNum);

    float* l = buffer.getWritePointer (0);
    float* r = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < n; ++i)
    {
        dsp.process (l + i, r != nullptr ? r + i : nullptr, 1);

        accIn   = juce::jmax (accIn,   dsp.getScopeInPos());
        accInN  = juce::jmax (accInN,  dsp.getScopeInNeg());
        accOut  = juce::jmax (accOut,  dsp.getScopeOutPos());
        accOutN = juce::jmax (accOutN, dsp.getScopeOutNeg());
        if (dsp.getHitCount() != seenHits)         { seenHits = dsp.getHitCount();         accFlag |= 1; }
        if (dsp.getIgnoredCount() != seenIgnored)  { seenIgnored = dsp.getIgnoredCount();  accFlag |= 2; }
        if (++accCount >= dec)
        {
            const int w = scopeWrite.load (std::memory_order_relaxed);
            scopeIn[(size_t) w].store (accIn);
            scopeInNeg[(size_t) w].store (accInN);
            scopeOut[(size_t) w].store (accOut);
            scopeOutNeg[(size_t) w].store (accOutN);
            scopeFlag[(size_t) w].store (accFlag);
            scopeGain[(size_t) w].store (dsp.getCurrentGain());
            scopeTotal.fetch_add (1, std::memory_order_release);
            scopeWrite.store ((w + 1) % scopeCols, std::memory_order_release);
            accIn = accInN = accOut = accOutN = 0.0f;
            accFlag = 0;
            accCount = 0;
        }
    }

    {
        const float phase = (float) accCount / (float) dec;
        scopePhase.store (phase);
        scopeColsPerSec.store (sampleRateHz / (double) dec);
        scopePpqPerCol.store ((double) dec / sampleRateHz * bpm / 60.0);
        scopePpq.store (ppq);
        scopePpqHead.store ((double) scopeTotal.load (std::memory_order_relaxed) + (double) phase);
    }
    lastPeakDb.store (dsp.getLastPeakDb());
    lastGainDb.store (dsp.getLastGainDb());
}

//==============================================================================
int HitLevelerAudioProcessor::getNumPresets() const { return (int) presets().size(); }

juce::String HitLevelerAudioProcessor::getPresetName (int index) const
{
    return presets()[(size_t) juce::jlimit (0, getNumPresets() - 1, index)].name;
}

void HitLevelerAudioProcessor::setParam (const char* id, float plainValue)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
        p->endChangeGesture();
    }
}

void HitLevelerAudioProcessor::loadPreset (int index)
{
    index = juce::jlimit (0, getNumPresets() - 1, index);
    currentPreset = index;

    // on repart des valeurs par defaut, puis on applique le preset
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (rp->paramID != "scopebars" && rp->paramID != "bypass")
            {
                rp->beginChangeGesture();
                rp->setValueNotifyingHost (rp->getDefaultValue());
                rp->endChangeGesture();
            }

    for (auto& kv : presets()[(size_t) index].values)
        setParam (kv.first, kv.second);
}

void HitLevelerAudioProcessor::selectAB (int slot)
{
    slot = juce::jlimit (0, 1, slot);
    if (slot == abSlot) return;

    abState[abSlot] = apvts.copyState();
    if (! abState[slot].isValid())
        abState[slot] = abState[abSlot].createCopy();

    abSlot = slot;
    apvts.replaceState (abState[slot].createCopy());
}

void HitLevelerAudioProcessor::copyAB()
{
    abState[1 - abSlot] = apvts.copyState();
}

//==============================================================================
juce::AudioProcessorEditor* HitLevelerAudioProcessor::createEditor()
{
    return new HitLevelerAudioProcessorEditor (*this);
}

void HitLevelerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("uiW", uiWidth, nullptr);
    state.setProperty ("uiH", uiHeight, nullptr);
    state.setProperty ("preset", currentPreset, nullptr);
    state.setProperty ("ctl", controlsVisible ? 1 : 0, nullptr);
    state.setProperty ("acc", accentIndex, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void HitLevelerAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            uiWidth  = juce::jlimit (900, 2400, (int) tree.getProperty ("uiW", 1120));
            uiHeight = juce::jlimit (560, 1600, (int) tree.getProperty ("uiH", 700));
            currentPreset = juce::jlimit (0, getNumPresets() - 1, (int) tree.getProperty ("preset", 0));
            controlsVisible = (int) tree.getProperty ("ctl", 1) != 0;
            accentIndex = juce::jlimit (0, 5, (int) tree.getProperty ("acc", 0));
            apvts.replaceState (tree);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HitLevelerAudioProcessor();
}
