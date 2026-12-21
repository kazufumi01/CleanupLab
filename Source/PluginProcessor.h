#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "CleanDSP.h"
#include "Analyzer.h"
#include "Missions.h"
#include "Meters.h"
#include "StemSynth.h"
#include "LevelMatch.h"
#include "SampleSource.h"
#include "MyMix.h"

namespace pid
{
static const char* stage    = "stage";     // legacy (v0.1.x); missions replace it. Kept so saved sessions load.
static const char* monitor  = "monitor";   // 0 Clean, 1 Dirty, 2 Processed, 3 Delta
static const char* source   = "source";    // 0 Input, 1 Demo, 2 Sample (WAV in ~/Music/JPK Lab Samples)
static const char* demoVar  = "demoVar";   // 0..4
static const char* hpfOn    = "hpfOn";
static const char* hpfFreq  = "hpfFreq";
static const char* hpfSlope = "hpfSlope";  // 0..3 = 6/12/24/48 dB/oct
static const char* lpfOn    = "lpfOn";
static const char* lpfFreq  = "lpfFreq";
static const char* lpfSlope = "lpfSlope";
static const char* outGain  = "outGain";
static const char* vuRef    = "vuRef";     // 0VU = 0:-18, 1:-14, 2:-20 dBFS (sine)
static const char* matchLvl = "matchLvl";
// gate / expander (appended after matchLvl): gOn, gThr, gRange, gRatio, gAtk, gHold, gRel
static const char* inTrim   = "inTrim";    // Input source trim (dB), appended after the gate  // level-matched A/B: Processed is brought to the loudness of Dirty (appended after the dynamic bands)
// resonance suppressor (Dynamic Cleanup Lab only, after inTrim): rOn, rDepth, rThr, rRange, rLo, rHi, rAtk, rRel
// Cleanup Lab (static edition) has no dynamic, gate or suppressor parameters.
// dynamic bands: d1On, d1Type, d1Freq, d1Q, d1Thr, d1Ratio, d1Range, d1Atk, d1Rel (and d2…) — appended after vuRef
}

inline juce::String bandId (int b, const char* what) { return "b" + juce::String (b + 1) + what; } // b1On, b1Freq, b1Gain, b1Q
inline juce::String dynId (int k, const char* what) { return "d" + juce::String (k + 1) + what; }

struct MissionResult
{
    bool valid = false, pass = false;
    float score = 0.0f;
    float analysedSeconds = 0.0f;
    cl::Analyzer::NoiseResult noise;
    cl::ScoreResult match;
    cl::DynMeasure::Result dyn;
    cl::GateMeasure::Result gate;
    cl::ResoMeasure::Result reso;
};

struct AnswerSlot
{
    bool saved = false;
    cl::ChainParams params;
    cl::Analyzer::NoiseResult noise;
    cl::DynMeasure::Result dyn;
    cl::ResoMeasure::Result reso;
};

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
    const juce::String getName() const override
    {
       #ifdef JucePlugin_Name
        return JucePlugin_Name;   // MSN020 Cleanup / MSN025 Dynamic Cleanup (CMakeLists.txt)
       #else
        return cl::kDynamicEdition ? "MSN025 Dynamic Cleanup" : "MSN020 Cleanup";
       #endif
    }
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

    // ---- missions (message thread) ----
    int getMissionIndex() const { return missionIdx; }
    const cl::Mission& mission() const { return isMyMix() ? cl::myMixMission() : cl::missionAt (missionIdx); }
    void setMission (int idx);                 // new problem for this mission, tools reset
    void retryMission() { setMission (missionIdx); }
    int getMethodChoice() const { return methodChoice; }
    void chooseMethod (int choice);            // method question answer, or answer slot for MultiAnswer
    int correctMethod() const { return cl::correctMethod (mission(), challenge); }
    cl::ToolSet getTools() const { return isMyMix() ? cl::myMixTools() : cl::toolsFor (mission(), challenge, methodChoice); }

    // ---- My Mix / Lessons (common spec: Claude doc "MSN共通仕様案：自分の曲モード") ----
    jpk::lab::Mode getMode() const { return (jpk::lab::Mode) modeA.load(); }
    bool isMyMix() const { return modeA.load() == (int) jpk::lab::Mode::MyMix; }
    void setMode (jpk::lab::Mode m);
    int getRole() const { return juce::jlimit (0, jpk::lab::kNumRoles - 1, (int) uiState.getProperty ("role", 0)); }
    void setRole (int r) { uiState.setProperty ("role", juce::jlimit (0, jpk::lab::kNumRoles - 1, r), nullptr); }
    bool useSuppressor() const { return resoOnA.load(); }          // Dynamic edition, My Mix: off = latency 0
    void setUseSuppressor (bool b);
    void syncSuppressor();   // My Mix: the suppressor (and its latency) follows the ON button; message thread
    std::vector<jpk::lab::GuideItem> guideItems() const;
    std::atomic<bool> compareHeld { false };
    const MissionResult& getResult() const { return result; }
    const std::array<AnswerSlot, 3>& getSlots() const { return slots; }
    void saveSlot();                           // MultiAnswer: store the current answer

    const cl::DirtSpec& getChallenge() const { return challenge; }
    cl::ChainParams readChainParams() const;   // parameters with the mission's tool limits applied
    const cl::Analyzer& getAnalyzer() const { return analyzer; }
    jpk::MeterBank& getMeters() { return meters; }
    float getGainReduction (int k) const { return chain.gainReduction (k); }
    float levelMatchGainDb() const { return levelMatch.gainDbForUi(); }
    float getGateReduction() const { return chain.gateReduction(); }
    float resoDisplayGr (int i) const { return reso.displayGr (i); }   // suppressor gain (dB ≤ 0) on a log axis, see jpk::ResonanceSuppressor
    float resoMaxGr() const { return reso.maxGr(); }
    float recentResoGrMax() const { return resoRecent; }
    // progress: missions passed (kept in the session and in the shared JPK settings file)
    bool isPassed (int missionIdx) const;
    void markPassed (int missionIdx);
    // practice material (message thread)
    jpk::SampleSource& getSamples() { return samples; }
    bool loadSample (const juce::File& f);
    // transport for Demo / Sample
    bool isAutoSource() const { return autoSrc.load(); }
    void setAutoSource (bool a) { autoSrc = a; uiState.setProperty ("autoSrc", a, nullptr); }
    bool isHostPlaying() const { return hostPlaying.load(); }
    bool isPlaying() const { return playing.load(); }
    void setPlaying (bool p) { if (p && ! playing.load()) restartSource = true; playing = p; }
    // Input level: measure ≈3 s and set inTrim so the input sits at −18 dBFS RMS (≈ 0 VU)
    void startInputCalibration() { calibDone = false; calibRequested = true; }
    bool isCalibrating() const { return calibRequested.load() || calibRunning.load(); }
    static constexpr float kRefRmsDb = -18.0f;
    // Demo peak limit (2026-12-17, jpk-lab-core DemoLevel.h rule: peak <= -6 dBFS): extra dB on top of the -18 dBFS RMS calibration,
    // [0 = mix, 1 = kick, 2 = bass, 3 = snare, 4 = lead]. Fixed (worst case over the five patterns) so that the mission answer guides stay valid.
    static constexpr float kDemoTrimDb[5] { -4.0f, -1.0f, 0.0f, -8.0f, -3.0f };
    juce::String currentSampleName() const { return samples.name(); }
    double vuRefDb() const { static const double v[3] { -18.0, -14.0, -20.0 }; return v[juce::jlimit (0, 2, (int) apvts.getRawParameterValue (pid::vuRef)->load())]; }
    double getSampleRateSafe() const { return sr; }

    bool isJapanese() const { return (bool) uiState.getProperty ("ja", true); }
    void setJapanese (bool ja) { uiState.setProperty ("ja", ja, nullptr); }
    int getLevel() const { return juce::jlimit (0, 2, (int) uiState.getProperty ("level", 0)); }
    void setLevel (int l) { uiState.setProperty ("level", juce::jlimit (0, 2, l), nullptr); }
    cl::Limits limits() const { return cl::limitsFor (mission(), getLevel()); }
    float recentGrMax (int k) const { return grRecent[(size_t) juce::jlimit (0, cl::kNumDyn - 1, k)]; }
    float recentGateGrMin() const { return gateRecentMin; }
    float recentGateGrMax() const { return gateRecentMax; }
    // judging: "game" = the result appears only after Judge (default, same as Pan & Width Lab), "live" = always shown
    bool isLiveScore() const { return (bool) uiState.getProperty ("liveScore", false); }
    void setLiveScore (bool b) { uiState.setProperty ("liveScore", b, nullptr); }
    MissionResult judged;                 // snapshot taken by Judge
    bool hasJudged = false, judgedStale = false;
    double judgePendingAt = 0.0;          // ms (Time::getMillisecondCounterHiRes) when a requested judgement is taken
    double lastToolChange = 0.0;
    void clearJudgement() { hasJudged = judgedStale = false; judgePendingAt = 0.0; }

    bool isRevealed() const { return revealed; }
    void setRevealed (bool r) { revealed = r; }

    void pollAnalysis();                       // called by the 30 Hz timer (public for tests)

    juce::AudioProcessorValueTreeState apvts;
    juce::ValueTree uiState { "UI" };

private:
    void timerCallback() override;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void applyMission (int idx, uint32_t seed, int choice);
    void prepareTools();                       // reset chain and switch on the tools the mission allows
    void publishTools();
    void updateLatency();
    void resetMyMixTools();
    static juce::StringArray myMixIds();
    void setParam (const juce::String& id, float plain);

    double sr = 48000.0;
    cl::DirtEngine dirt;
    cl::CleanChain chain, chainNoise, chainClean;
    cl::Analyzer analyzer;
    jpk::MeterBank meters;
    cl::DynMeasure dynMeasure;
    cl::GateMeasure gateMeasure;
    cl::ResoMeasure resoMeasure;
    jpk::ResonanceSuppressor reso;
    std::array<cl::FixedDelay, 11> refDelay;   // Dynamic edition: clean, dirty, noise, noiseOut, cleanOut (L/R) + activity, by the suppressor latency
    float resoRecent = 0.0f;
    MissionResult result;
    StemSynth demo;
    jpk::LevelMatch levelMatch;
    jpk::SampleSource samples;
    std::atomic<bool> loadSampleLater { false };
    std::atomic<bool> playing { true }, restartSource { false };
    std::atomic<bool> autoSrc { true }, hostPlaying { false }, hostWasPlaying { false }, autoSwitchPending { false };
    std::atomic<bool> calibRequested { false }, calibRunning { false }, calibDone { false };
    std::atomic<float> calibResultDb { 0.0f };
    double calibSum = 0.0; long long calibBlocks = 0; int calibSamples = 0, calibBlockPos = 0; double calibBlockE = 0.0;
    std::array<std::array<float, 5>, StemSynth::kNumVariations> demoGain {};   // [variation][0 = mix, 1..4 = stem] → −18 dBFS RMS
    void calibrateDemoLevels();

    int missionIdx = 0, methodChoice = -1;
    std::array<AnswerSlot, 3> slots;
    cl::DirtSpec challenge;              // message-thread copy
    cl::DirtSpec pendingDirt;            // handed to the audio thread
    juce::SpinLock dirtLock;
    std::atomic<bool> dirtPending { false }, analyzerResetPending { false };
    bool revealed = false;
    std::array<float, cl::kNumDyn> grRecent {};
    float gateRecentMin = 0.0f, gateRecentMax = 0.0f;

    // tool limits for the audio thread
    std::atomic<bool> allowHpf { true }, allowLpf { true }, allowGate { true }, allowReso { true };
    std::atomic<int> demoStem { -1 };   // −1 = full mix, 0..3 = one stem (gate missions)
    std::atomic<int> allowBands { cl::kNumBands }, lockSlope { -1 }, allowDyn { cl::kNumDyn }, lockDynType { -1 };
    std::atomic<float> lockQ { 0.0f };
    std::atomic<int> modeA { (int) jpk::lab::Mode::MyMix };
    std::atomic<bool> resoOnA { false };

    juce::AudioBuffer<float> cleanBuf, dirtyBuf, noiseBuf, noiseOutBuf, cleanOutBuf;
    std::array<std::vector<float>, cl::kNumSig> mono;
    std::vector<float> activity;
    juce::SmoothedValue<float> outSmooth;
    int lastDemoVar = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CleanupProcessor)
};
