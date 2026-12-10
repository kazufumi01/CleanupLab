#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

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
const juce::Colour kWarn    (0xff6fa0ff);   // over-cut

inline juce::Font uiFont (float s, bool bold = false)
{
   #if JUCE_MAC
    return juce::Font (juce::FontOptions ("Hiragino Sans", s, bold ? juce::Font::bold : juce::Font::plain));
   #else
    return juce::Font (juce::FontOptions (s, bold ? juce::Font::bold : juce::Font::plain));
   #endif
}
}

class CleanupEditor;

/** Spectrum + EQ curve + draggable band nodes + reveal markers. */
class SpectrumView : public juce::Component
{
public:
    SpectrumView (CleanupProcessor& p, CleanupEditor& e) : proc (p), editor (e) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    float xForFreq (double f) const;
    double freqForX (float x) const;
    float yForEqDb (double db) const;
    double eqDbForY (float y) const;

private:
    enum { kHpfNode = 100, kLpfNode = 101 };
    int hitNode (juce::Point<float> pos) const;
    juce::Point<float> nodePos (int node, const cl::ChainParams& p) const;
    void beginGestures (int node);
    void endGestures (int node);

    CleanupProcessor& proc;
    CleanupEditor& editor;
    int dragNode = -1;
    float specRef = -20.0f;
};

class CleanupEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit CleanupEditor (CleanupProcessor&);
    ~CleanupEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    void selectBand (int b);
    int selectedBand() const { return selBand; }
    juce::String tr (const char* ja, const char* en) const { return juce::String::fromUTF8 (proc.isJapanese() ? ja : en); }

private:
    void timerCallback() override;
    void rebindBandControls();
    void refreshTexts();
    void paintScorePanel (juce::Graphics&, juce::Rectangle<int>);
    juce::String revealText() const;
    juce::String lessonText() const;

    CleanupProcessor& proc;
    SpectrumView spectrum;
    int selBand = 0;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    juce::ComboBox stageBox, sourceBox, demoBox;
    juce::TextButton newBtn, revealBtn, langBtn;
    std::array<juce::TextButton, 4> monBtns;

    juce::ToggleButton hpfOn { "HPF" }, lpfOn { "LPF" };
    juce::Slider hpfFreq, lpfFreq, outGain;
    juce::ComboBox hpfSlope, lpfSlope;

    std::array<juce::TextButton, cl::kNumBands> bandBtns;
    juce::ToggleButton bandOn { "On" };
    juce::Slider bFreq, bGain, bQ;
    juce::Label lHpf, lLpf, lBand, lFreq, lGain, lQ, lOut;

    std::unique_ptr<CA> stageAtt, sourceAtt, demoAtt, hpfSlopeAtt, lpfSlopeAtt;
    std::unique_ptr<BA> hpfOnAtt, lpfOnAtt, bandOnAtt;
    std::unique_ptr<SA> hpfFreqAtt, lpfFreqAtt, outAtt, bFreqAtt, bGainAtt, bQAtt;

    juce::Rectangle<int> scoreArea, headerArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CleanupEditor)
};
