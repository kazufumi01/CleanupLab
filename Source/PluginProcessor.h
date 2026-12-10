#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "CleanDSP.h"
#include "Analyzer.h"
#include "StemSynth.h"

namespace pid
{
static const char* stage    = "stage";     // 0: Stage 0 HPF/LPF, 1: Stage 1 EQ
static const char* monitor  = "monitor";   // 0 Clean, 1 Dirty, 2 Processed, 3 Delta
static const char* source   = "source";    // 0 Input, 1 Demo
static const char* demoVar  = "demoVar";   // 0..4
static const char* hpfOn    = "hpfOn";
static const char* hpfFreq  = "hpfFreq";
static const char* hpfSlope = "hpfSlope";  // 0..3 = 6/12/24/48 dB/oct
static const char* lpfOn    = "lpfOn";
static const char* lpfFreq  = "lpfFreq";
static const char* lpfSlope = "lpfSlope";
static const char* outGain  = "outGain";
}

inline juce::String bandId (int b, const char* what) { return "b" + juce::String (b + 1) + what; } // b1On, b1Freq, b1Gain, b1Q

class CleanupProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    CleanupProcessor();
    ~CleanupProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Cleanup Lab"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- message thread API (editor) ----
    void newChallenge();                       // random dirt for the current stage, resets user EQ
    void resetUserChain();
    const cl::DirtSpec& getChallenge() const { return challenge; }
    cl::ChainParams readChainParams() const;
    const cl::Analyzer& getAnalyzer() const { return analyzer; }
    const cl::ScoreResult& getScore() const { return score; }
    double getSampleRateSafe() const { return sr; }
    int getStage() const { return (int) apvts.getRawParameterValue (pid::stage)->load(); }

    bool isJapanese() const { return (bool) uiState.getProperty ("ja", true); }
    void setJapanese (bool ja) { uiState.setProperty ("ja", ja, nullptr); }
    bool isRevealed() const { return revealed; }
    void setRevealed (bool r) { revealed = r; }

    void pollAnalysis();                       // called by the 30 Hz timer (public for tests)

    juce::AudioProcessorValueTreeState apvts;
    juce::ValueTree uiState { "UI" };

private:
    void timerCallback() override;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void setChallenge (const cl::DirtSpec& s);
    void setParam (const juce::String& id, float plain);

    double sr = 48000.0;
    cl::DirtEngine dirt;
    cl::CleanChain chain;
    cl::Analyzer analyzer;
    cl::ScoreResult score;
    StemSynth demo;

    cl::DirtSpec challenge;              // message-thread copy
    cl::DirtSpec pendingDirt;            // handed to the audio thread
    juce::SpinLock dirtLock;
    std::atomic<bool> dirtPending { false }, analyzerResetPending { false };
    bool revealed = false;

    juce::AudioBuffer<float> cleanBuf, dirtyBuf;
    std::vector<float> monoX, monoD, monoY;
    juce::SmoothedValue<float> outSmooth;
    int lastDemoVar = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CleanupProcessor)
};
