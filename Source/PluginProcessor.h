#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include "HitLevelerDSP.h"

class HitLevelerAudioProcessor : public juce::AudioProcessor
{
public:
    HitLevelerAudioProcessor();
    ~HitLevelerAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Hit Leveler"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Historique du scope, ecrit par le thread audio, lu par l'interface
    static constexpr int scopeCols = 1024;
    std::array<std::atomic<float>, scopeCols> scopeIn {}, scopeOut {}, scopeGain {};
    std::atomic<int> scopeWrite { 0 };
    std::atomic<float> lastPeakDb { -99.0f }, lastGainDb { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    hl::Params readParams() const;

    hl::HitLevelerDSP dsp;
    double sampleRateHz = 44100.0;
    int currentLatency = -1;

    float accIn = 0.0f, accOut = 0.0f;
    int accCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HitLevelerAudioProcessor)
};
