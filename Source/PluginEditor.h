#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "ScalingEditor.h"

namespace ui
{
const juce::Colour kBg      (0xff15171b);
const juce::Colour kPanel   (0xff1d2026);
const juce::Colour kLine    (0xff2c3038);
const juce::Colour kText    (0xffe6e8ec);
const juce::Colour kMuted   (0xff8b919c);
const juce::Colour kAccent  (0xff5fd1c4);   // processed
const juce::Colour kDirty   (0xffe5785a);   // dirty
const juce::Colour kClean   (0xff9aa3b5);   // clean
const juce::Colour kCurve   (0xfff2f2f2);
const juce::Colour kWarn    (0xff6fa0ff);   // over-cut / programme change
const juce::Colour kPass    (0xff7bd88f);
const juce::Colour kGold    (0xffe8c15a);

constexpr float kTextScale = 1.20f;   // all UI text a bit larger than the other Lab plugins

inline juce::Font uiFont (float s, bool bold = false)
{
   #if JUCE_MAC
    return juce::Font (juce::FontOptions ("Hiragino Sans", s * kTextScale, bold ? juce::Font::bold : juce::Font::plain));
   #else
    return juce::Font (juce::FontOptions (s * kTextScale, bold ? juce::Font::bold : juce::Font::plain));
   #endif
}
}

class CleanupView;

/** Spectrum + EQ curve + draggable handles for the tools the mission allows. */
class SpectrumView : public juce::Component
{
public:
    SpectrumView (CleanupProcessor& p, CleanupView& e) : proc (p), editor (e) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove (const juce::MouseEvent&) override;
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

    CleanupProcessor& proc;
    CleanupView& editor;
    int dragNode = -1, hoverNode = -1;
    float specRef = -20.0f;
};

/** Meter bridge: analog VU needle for the monitored signal + table of Peak/RMS/VU/LUFS/band meters for Clean, Dirty, Processed. */
class MeterPanel : public juce::Component
{
public:
    explicit MeterPanel (CleanupProcessor& p) : proc (p) { for (auto& row : val) row.fill (-200.0f); }
    void update();                    // 30 Hz from the editor
    void paint (juce::Graphics&) override;
    std::function<bool()> hideHints;   // true while a quiz is open (don't give the answer away)
    juce::Rectangle<int> footerArea() const { return getLocalBounds().reduced (10, 8).removeFromBottom (26); }

private:
    void paintVu (juce::Graphics&, juce::Rectangle<int>);
    CleanupProcessor& proc;
    std::array<std::array<float, jpk::kNumMeterKinds>, 3> val {};
    std::array<float, 3> peakHold { -200.0f, -200.0f, -200.0f };
    std::array<int, 3> holdTicks {};
    float needle = -20.0f;
};

/** Box behind the method-question buttons. */
class MethodPanel : public juce::Component
{
public:
    juce::String title, body;
    void paint (juce::Graphics& g) override
    {
        g.setColour (ui::kPanel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
        g.setColour (ui::kGold); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.75f), 8.0f, 1.5f);
        auto a = getLocalBounds().reduced (20, 14);
        g.setFont (ui::uiFont (13.0f, true)); g.drawText (title, a.removeFromTop (20), juce::Justification::centredLeft);
        g.setColour (ui::kText); g.setFont (ui::uiFont (12.0f));
        g.drawFittedText (body, a.removeFromTop (36), juce::Justification::topLeft, 2);
    }
};

/** Shared control styling for the Cleanup Lab family. Keeps JUCE controls visually consistent. */
class LabLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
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
    void layoutTools (juce::Rectangle<int> area);
    void paintMissionCard (juce::Graphics&, juce::Rectangle<int>);
    void paintResultPanel (juce::Graphics&, juce::Rectangle<int>);
    void paintToolHeaders (juce::Graphics&);
    juce::String revealText() const;
    juce::String coachText() const;
    juce::String criteriaText() const;
    juce::String toolSignature() const;

    CleanupProcessor& proc;
    LabLookAndFeel labLookAndFeel;   // declared before the child components so it outlives them
    SpectrumView spectrum;
    MeterPanel meterPanel;
    juce::ComboBox vuRefBox;
    juce::TextButton resetIBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> vuRefAtt;
    int selBand = 0, selDyn = 0, toolTab = 0;
    juce::String lastToolSig;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    juce::ComboBox missionBox, sourceBox, demoBox, sampleBox;
    juce::TextButton matchBtn, playBtn, calibBtn;
    juce::Array<juce::File> sampleFiles;
    void refreshSampleList();
    int sampleListTick = 0;
    juce::TextButton retryBtn, nextBtn, revealBtn, langBtn, hintBtn;
    juce::ComboBox levelBox;
    int hintLevel = 0, lastMission = -1;
    uint32_t lastSeed = 0;
    std::array<juce::TextButton, 4> monBtns;

    // method question (overlay on the spectrum) / answer slots (MultiAnswer)
    MethodPanel methodPanel;
    std::array<juce::TextButton, 3> methodBtns;
    juce::TextButton saveSlotBtn;

    juce::ToggleButton hpfOn, lpfOn, bandOn;
    juce::Slider hpfFreq, lpfFreq, outGain;
    juce::ComboBox hpfSlope, lpfSlope;
    std::array<juce::TextButton, cl::kNumBands> bandBtns;
    juce::Slider bFreq, bGain, bQ;
    juce::Label lFreq, lGain, lQ, lOut, lHpfF, lLpfF;
    // dynamic band (dynamic EQ / de-esser)
    juce::ToggleButton dynOn;
    juce::ComboBox dynType;
    std::array<juce::TextButton, cl::kNumDyn> dynBtns;
    std::array<juce::Slider, 7> dynKnobs;           // Freq, Q, Thr, Range, Ratio, Atk, Rel
    std::array<juce::Label, 7> dynLabels;
    std::array<juce::TextButton, 5> tabBtns;         // when not everything fits: Filters / Bells / Dynamic / Gate / Suppressor
    std::unique_ptr<BA> dynOnAtt;
    std::unique_ptr<CA> dynTypeAtt;
    std::array<std::unique_ptr<SA>, 7> dynAtts;
    juce::Rectangle<int> dynArea, grArea, gateArea, gateGrArea;
    juce::ToggleButton gateOn;
    std::array<juce::Slider, 6> gateKnobs;          // Thr, Range, Ratio, Atk, Hold, Rel
    std::array<juce::Label, 6> gateLabels;
    std::unique_ptr<BA> gateOnAtt;
    std::array<std::unique_ptr<SA>, 6> gateAtts;
    // resonance suppressor (Dynamic Cleanup Lab)
    juce::ToggleButton resoOn;
    std::array<juce::Slider, 7> resoKnobs;          // Depth, Selectivity, Max GR, Lo, Hi, Attack, Release
    std::array<juce::Label, 7> resoLabels;
    std::unique_ptr<BA> resoOnAtt;
    std::array<std::unique_ptr<SA>, 7> resoAtts;
    juce::Rectangle<int> resoArea, resoGrArea;
    int lastPassedCount = -1;

    std::unique_ptr<CA> sourceAtt, hpfSlopeAtt, lpfSlopeAtt;
    std::unique_ptr<BA> hpfOnAtt, lpfOnAtt, bandOnAtt;
    std::unique_ptr<SA> hpfFreqAtt, lpfFreqAtt, outAtt, bFreqAtt, bGainAtt, bQAtt;

    juce::Rectangle<int> headerArea, cardArea, resultArea, toolsArea, hpfArea, lpfArea, bandArea, methodArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CleanupView)
};

/** Window with whole-UI zoom (menu + resizable corner), see ScalingEditor.h. */
class CleanupEditor : public ScalingEditor<CleanupView, CleanupProcessor>
{
public:
    explicit CleanupEditor (CleanupProcessor& p) : ScalingEditor (p, 1180, 800, cl::kDynamicEdition ? "DynamicCleanupLab" : "CleanupLab") {}
};
