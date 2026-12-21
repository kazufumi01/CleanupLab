#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "ScalingEditor.h"

#include "JpkFlat.h"

namespace ui
{
// Flat Instrument tokens (jpk::flat::col) under the old names, so the analyser code keeps its logic.
inline const juce::Colour kBg       = jpk::flat::col::bg;
inline const juce::Colour kPanel    = jpk::flat::col::panel;
inline const juce::Colour kRackTop  = jpk::flat::col::raised;
inline const juce::Colour kRackBot  = jpk::flat::col::panel;
inline const juce::Colour kWell     = jpk::flat::col::ring;
inline const juce::Colour kLine     = jpk::flat::col::line;
inline const juce::Colour kText     = jpk::flat::col::text;
inline const juce::Colour kMuted    = jpk::flat::col::sub;
inline const juce::Colour kAccent   = jpk::flat::col::data;      // processed
inline const juce::Colour kDirty    = jpk::flat::col::gr;        // dirty
inline const juce::Colour kClean    = jpk::flat::col::sub;       // clean
inline const juce::Colour kCurve    = jpk::flat::col::text;      // composite EQ curve
inline const juce::Colour kWarn     = jpk::flat::col::target;    // over-cut / programme change
inline const juce::Colour kPass     = jpk::flat::col::text;      // pass (white = value)
inline const juce::Colour kGold     = jpk::flat::col::target;    // target / reference / Q
inline const juce::Colour kAmber    = jpk::flat::col::gr;        // gain reduction / dynamic / suppressor

constexpr float kTextScale = 1.0f;
constexpr int kBrandW = 330;

inline juce::Font uiFont (float s, bool bold = false) { return jpk::flat::sans (s * 1.12f, bold); }
}

class CleanupView;

/** Modern wide EQ & spectrum analyzer canvas + individual band shading + inline readout pill. */
class SpectrumView : public juce::Component
{
public:
    void tick();   // once per GUI frame: ballistics and the level reference of the drawn spectra
    SpectrumView (CleanupProcessor& p, CleanupView& e) : proc (p), editor (e) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    static juce::String tr2 (bool isJa, const char* jaText, const char* enText);

    float xForFreq (double f) const;
    double freqForX (float x) const;
    float yForEqDb (double db) const;
    double eqDbForY (float y) const;

private:
    enum { kHpfNode = 100, kLpfNode = 101, kDynNode0 = 200 };
    int hitNode (juce::Point<float> pos) const;
    juce::Point<float> nodePos (int node, const cl::ChainParams& p) const;
    void beginGestures (int node);
    void endGestures (int node);
    void resetNodeToDefault (int node);

    CleanupProcessor& proc;
    CleanupView& editor;
    int dragNode = -1, hoverNode = -1;
    float specRef = -20.0f;
    static constexpr int kSpecPts = 121;                 // 1/12 oct from 20 Hz to 20 kHz
    jpk::SpecBallistics bal[3];                          // Clean, Dirty, Processed
    long long lastSamples = -1; int staleTicks = 0; bool refSet = false;
};

/** Modal card behind the STEP 1 method-question buttons. */
class MethodPanel : public juce::Component
{
public:
    juce::String title, body;
    void paint (juce::Graphics& g) override
    {
        g.setColour (jpk::flat::col::panel); g.fillRect (getLocalBounds());
        auto a = getLocalBounds().reduced (20, 12);
        jpk::flat::drawCaps (g, title, a.removeFromTop (24), jpk::flat::col::target, juce::Justification::centredLeft, 12.0f);
        a.removeFromTop (6);
        jpk::flat::drawLines (g, body, a.removeFromTop (60), ui::uiFont (11.0f), ui::kText, 3);
    }
};

/** Hardware-inspired + modern EQ LookAndFeel for Cleanup Lab / Dynamic Cleanup Lab. */
class LabLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawLabel (juce::Graphics&, juce::Label&) override;
    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override { g.fillAll (jpk::flat::col::raised); g.setColour (jpk::flat::col::selected); g.drawRect (0, 0, w, h, 1); }
};

class CleanupView : public juce::Component, private juce::Timer
{
public:
    explicit CleanupView (CleanupProcessor&);
    ~CleanupView() override;
    ZoomButton zoom;                                   // used by ScalingEditor
    std::function<void (int, int)> onBaseSizeChanged;  // used by ScalingEditor
    void paint (juce::Graphics&) override;
    void resized() override;

    void selectBand (int b);
    int selectedBand() const { return selBand; }
    void selectDyn (int k);
    int selectedDyn() const { return selDyn; }
    bool ja() const { return proc.isJapanese(); }
    bool needsMethodChoice() const;
    void tickForSnapshot() { timerCallback(); }   // tests: render without a running timer
    juce::String tr (const char* jaText, const char* enText) const { return juce::String::fromUTF8 (ja() ? jaText : enText); }

private:
    void timerCallback() override;
    void rebindBandControls();
    void rebindDynControls();
    void refreshTexts();
    void refreshMissionBox();
    void updateOutputMeter();
    void layoutTools (juce::Rectangle<int> area);
    void paintMissionCard (juce::Graphics&, juce::Rectangle<int>);
    void paintMyMixCard (juce::Graphics&, juce::Rectangle<int>);
    void paintGuide (juce::Graphics&, juce::Rectangle<int>);
    void paintMonitorBar (juce::Graphics&, juce::Rectangle<int>);
    void paintResultPanel (juce::Graphics&, juce::Rectangle<int>);
    void paintToolHeaders (juce::Graphics&);
    void paintOutputMeter (juce::Graphics&, juce::Rectangle<int>);
    juce::String revealText() const;
    juce::String coachText() const;
    juce::String criteriaText() const;
    juce::String toolSignature() const;
    float toolsHash() const;
    void judge();

    CleanupProcessor& proc;
    LabLookAndFeel labLookAndFeel;   // declared before the child components so it outlives them
    SpectrumView spectrum;
    int selBand = 0, selDyn = 0, toolTab = 0;
    juce::String lastToolSig;

    float outPeakDb = -120.0f, outRmsDb = -120.0f, outHoldDb = -120.0f;
    int outHoldTicks = 0;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    juce::ComboBox missionBox, sourceBox, demoBox, sampleBox;
    juce::TextButton modeMyBtn, modeLessonBtn, compareBtn;   // header: My Mix | Lessons, hold to hear the input
    juce::ComboBox roleBox;
    std::vector<jpk::lab::GuideItem> guide;
    int lastMode = -1, guideTick = 0;
    juce::TextButton matchBtn, playBtn, calibBtn;
    juce::Array<juce::File> sampleFiles;
    void refreshSampleList();
    int sampleListTick = 0;
    juce::TextButton prevBtn, retryBtn, nextBtn, revealBtn, langBtn, hintBtn, judgeBtn;
    juce::ToggleButton liveBtn;
    std::array<juce::TextButton, 3> srcBtns;                 // DEMO / TRACK / SAMPLE
    juce::ToggleButton autoBtn;                              // AUTO: switch to TRACK when the DAW plays
    juce::TextButton helpBtn;
    bool helpOn = true;
    jpk::flat::HelpBubble help;
    jpk::flat::CreditLabel credit;
    int sepX[4] { 0, 0, 0, 0 };
    jpk::flat::StepList stepList;
    juce::Rectangle<int> lCode, lTitle, lGoalLbl, lGoal, lCritLbl, lCrit, lHowLbl, lHow, lSrcLbl, lSongR, lAutoR, lHintBox, lProgR, lRoleLbl, lDesc, lCheck, lNote;
    void setupHelp();
    float lastHash = 0.0f;
    juce::ComboBox levelBox;
    int hintLevel = 0, lastMission = -1;
    uint32_t lastSeed = 0;
    std::array<juce::TextButton, 4> monBtns;

    // method question (overlay on the spectrum) / answer slots (MultiAnswer)
    MethodPanel methodPanel;
    std::array<juce::TextButton, 3> methodBtns;
    juce::TextButton saveSlotBtn;

    juce::ToggleButton hpfOn, lpfOn, bandOn;
    jpk::flat::ArcKnob hpfFreq, lpfFreq, outGain;
    juce::ComboBox hpfSlope, lpfSlope;
    std::array<juce::TextButton, cl::kNumBands> bandBtns;
    jpk::flat::ArcKnob bFreq, bGain, bQ;
    juce::Label lFreq, lGain, lQ, lOut, lHpfF, lLpfF;
    // dynamic band (dynamic EQ / de-esser)
    juce::ToggleButton dynOn;
    juce::ComboBox dynType;
    std::array<juce::TextButton, cl::kNumDyn> dynBtns;
    std::array<jpk::flat::ArcKnob, 7> dynKnobs;           // Freq, Q, Thr, Range, Ratio, Atk, Rel
    std::array<juce::Label, 7> dynLabels;
    std::array<juce::TextButton, 5> tabBtns;         // when not everything fits: Filters / Bells / Dynamic / Gate / Suppressor
    std::unique_ptr<BA> dynOnAtt;
    std::unique_ptr<CA> dynTypeAtt;
    std::array<std::unique_ptr<SA>, 7> dynAtts;
    juce::Rectangle<int> dynArea, grArea, gateArea, gateGrArea;
    juce::ToggleButton gateOn;
    std::array<jpk::flat::ArcKnob, 6> gateKnobs;          // Thr, Range, Ratio, Atk, Hold, Rel
    std::array<juce::Label, 6> gateLabels;
    std::unique_ptr<BA> gateOnAtt;
    std::array<std::unique_ptr<SA>, 6> gateAtts;
    // resonance suppressor (Dynamic Cleanup Lab)
    juce::ToggleButton resoOn;
    std::array<jpk::flat::ArcKnob, 7> resoKnobs;          // Depth, Selectivity, Max GR, Lo, Hi, Attack, Release
    std::array<juce::Label, 7> resoLabels;
    std::unique_ptr<BA> resoOnAtt;
    std::array<std::unique_ptr<SA>, 7> resoAtts;
    juce::Rectangle<int> resoArea, resoGrArea;
    int lastPassedCount = -1;

    std::unique_ptr<CA> sourceAtt, hpfSlopeAtt, lpfSlopeAtt;
    std::unique_ptr<BA> hpfOnAtt, lpfOnAtt, bandOnAtt;
    std::unique_ptr<SA> hpfFreqAtt, lpfFreqAtt, outAtt, bFreqAtt, bGainAtt, bQAtt;

    juce::Rectangle<int> headerArea, monitorBarArea, cardArea, resultArea, toolsArea;
    juce::Rectangle<int> hpfArea, lpfArea, bandArea, outArea, outMeterArea, methodArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CleanupView)
};

/** Window with whole-UI zoom (menu + resizable corner), see ScalingEditor.h. */
class CleanupEditor : public ScalingEditor<CleanupView, CleanupProcessor>
{
public:
    explicit CleanupEditor (CleanupProcessor& p) : ScalingEditor (p, 1600, 840, cl::kDynamicEdition ? "DynamicCleanupLab" : "CleanupLab") {}
};
