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

    // --- presets (factory) et A/B ---
    int getNumPresets() const;
    juce::String getPresetName (int index) const;
    void loadPreset (int index);
    int getCurrentPreset() const { return currentPreset; }
    void selectAB (int slot);
    int getABSlot() const { return abSlot; }
    void copyAB();                               // copie le reglage actif vers l'autre slot

    // --- taille de la fenetre, memorisee dans l'etat ---
    int uiWidth = 1120, uiHeight = 700;

    juce::AudioProcessorValueTreeState apvts;

    // Historique du scope, ecrit par le thread audio, lu par l'interface
    static constexpr int scopeCols = 1024;
    // crete positive / negative du signal de detection, entree et sortie, par colonne
    std::array<std::atomic<float>, scopeCols> scopeIn {}, scopeInNeg {}, scopeOut {}, scopeOutNeg {}, scopeGain {};
    std::array<std::atomic<uint8_t>, scopeCols> scopeFlag {};   // bit 0 : coup traite, bit 1 : coup ignore
    std::atomic<int> scopeWrite { 0 };
    std::atomic<int64_t> scopeTotal { 0 };         // nombre total de colonnes ecrites (pour un defilement fluide)
    std::atomic<float> scopePhase { 0.0f };        // avancement dans la colonne en cours (0..1)
    std::atomic<double> scopeColsPerSec { 0.0 };   // vitesse de defilement
    std::atomic<double> scopePpqHead { 0.0 };      // tete d'ecriture (colonnes) au moment ou scopePpq a ete publie
    std::atomic<double> scopePpqPerCol { 0.0 };    // noires par colonne
    std::atomic<float> lastPeakDb { -99.0f }, lastGainDb { 0.0f };
    std::atomic<double> scopePpq { -1.0 };          // position de lecture (noires), -1 si inconnue
    std::atomic<double> scopeBarLenPpq { 4.0 };     // longueur d'une mesure en noires
    std::atomic<int> scopeBeatsPerBar { 4 };

    std::atomic<bool> listenOn { false };      // ecoute du signal de detection (non memorise)
    int accentIndex = 0;                       // couleur d'accent de l'interface (memorisee)
    bool controlsVisible = true;               // panneau de potards affiche ou masque (memorise)

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    hl::Params readParams() const;
    void setParam (const char* id, float plainValue);

    hl::HitLevelerDSP dsp;
    double sampleRateHz = 44100.0;
    int currentLatency = -1;

    float accIn = 0.0f, accInN = 0.0f, accOut = 0.0f, accOutN = 0.0f;
    uint8_t accFlag = 0;
    unsigned seenHits = 0, seenIgnored = 0;
    int accCount = 0;

    int currentPreset = 0;
    int abSlot = 0;
    juce::ValueTree abState[2];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HitLevelerAudioProcessor)
};
