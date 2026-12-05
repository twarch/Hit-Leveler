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
}

juce::AudioProcessorValueTreeState::ParameterLayout HitLevelerAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (makeFloat ("target",  "Target",           -60.0f,   0.0f, 0.1f, -12.0f, " dB"));
    l.add (makeFloat ("amount",  "Amount",             0.0f, 100.0f, 1.0f, 100.0f, " %", -1.0f, 0));
    l.add (makeFloat ("minthr",  "Min threshold",    -80.0f,   0.0f, 0.1f, -35.0f, " dB"));
    l.add (makeFloat ("maxthr",  "Max threshold",    -60.0f,   0.0f, 0.1f,   0.0f, " dB"));
    l.add (makeFloat ("maxboost","Max boost",          0.0f,  24.0f, 0.1f,  12.0f, " dB"));
    l.add (makeFloat ("maxcut",  "Max cut",            0.0f,  24.0f, 0.1f,  12.0f, " dB"));
    l.add (makeFloat ("dethp",   "Detect HP",         20.0f, 2000.0f, 1.0f,  20.0f, " Hz", 200.0f, 0));
    l.add (makeFloat ("detlp",   "Detect LP",        200.0f, 20000.0f, 1.0f, 20000.0f, " Hz", 2000.0f, 0));
    l.add (makeFloat ("attack",  "Gain attack",        0.1f,   5.0f, 0.1f,   0.5f, " ms"));
    l.add (makeFloat ("release", "Gain release",       5.0f, 500.0f, 1.0f,  60.0f, " ms", 80.0f, 0));
    l.add (makeFloat ("look",    "Lookahead",          5.0f,  30.0f, 0.5f,  15.0f, " ms"));
    l.add (makeFloat ("window",  "Peak window",        2.0f,  20.0f, 0.5f,   8.0f, " ms"));
    l.add (makeFloat ("hold",    "Max hold",          20.0f, 1000.0f, 10.0f, 250.0f, " ms", 200.0f, 0));
    l.add (makeFloat ("retrig",  "Retrigger",          2.0f,  12.0f, 0.5f,   5.0f, " dB"));
    l.add (makeFloat ("scopebars","Scope length",      0.25f,  8.0f, 0.25f,  2.0f, " bars", -1.0f, 2));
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
    accIn = accOut = 0.0f;
    accCount = 0;
}

void HitLevelerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh = juce::jmin (buffer.getNumChannels(), 2);
    const int n = buffer.getNumSamples();
    if (numCh == 0) return;

    dsp.setParams (readParams());
    if (dsp.getLatencySamples() != currentLatency)
    {
        currentLatency = dsp.getLatencySamples();
        setLatencySamples (currentLatency);
    }

    // duree d'une mesure d'apres l'hote (tempo, signature)
    double bpm = 120.0;
    int tsNum = 4, tsDen = 4;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm())  if (*b > 0.0) bpm = *b;
            if (auto ts = pos->getTimeSignature())
            {
                if (ts->numerator > 0)   tsNum = ts->numerator;
                if (ts->denominator > 0) tsDen = ts->denominator;
            }
        }
    const double barSec = tsNum * (4.0 / tsDen) * 60.0 / bpm;
    const double bars = apvts.getRawParameterValue ("scopebars")->load();
    const int dec = juce::jmax (1, (int) std::floor (bars * barSec * sampleRateHz / scopeCols));

    float* l = buffer.getWritePointer (0);
    float* r = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < n; ++i)
    {
        dsp.process (l + i, r != nullptr ? r + i : nullptr, 1);

        accIn  = juce::jmax (accIn,  dsp.getScopeIn());
        accOut = juce::jmax (accOut, dsp.getScopeOut());
        if (++accCount >= dec)
        {
            const int w = scopeWrite.load (std::memory_order_relaxed);
            scopeIn[(size_t) w].store (accIn);
            scopeOut[(size_t) w].store (accOut);
            scopeGain[(size_t) w].store (dsp.getCurrentGain());
            scopeWrite.store ((w + 1) % scopeCols, std::memory_order_release);
            accIn = accOut = 0.0f;
            accCount = 0;
        }
    }

    lastPeakDb.store (dsp.getLastPeakDb());
    lastGainDb.store (dsp.getLastGainDb());
}

juce::AudioProcessorEditor* HitLevelerAudioProcessor::createEditor()
{
    return new HitLevelerAudioProcessorEditor (*this);
}

void HitLevelerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void HitLevelerAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HitLevelerAudioProcessor();
}
