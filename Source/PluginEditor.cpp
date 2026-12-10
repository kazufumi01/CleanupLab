#include "PluginEditor.h"

using namespace ui;

namespace
{
constexpr double kFMin = 20.0, kFMax = 20000.0;
constexpr double kEqRange = 24.0;      // EQ curve: ±24 dB over the view height
constexpr double kSpecRange = 72.0;    // spectra: 72 dB over the view height

juce::String fmtHz (double f) { return f >= 1000.0 ? juce::String (f / 1000.0, f >= 10000.0 ? 1 : 2) + " kHz" : juce::String ((int) std::round (f)) + " Hz"; }

const char* peakName (int cat, bool ja)
{
    static const char* jn[4] = { "こもり", "箱鳴り", "鼻詰まり", "刺さり" };
    static const char* en[4] = { "Mud", "Boxiness", "Nasal", "Harshness" };
    return (ja ? jn : en)[juce::jlimit (0, 3, cat)];
}
}

//==============================================================================
// SpectrumView
float SpectrumView::xForFreq (double f) const
{
    return (float) (std::log (f / kFMin) / std::log (kFMax / kFMin)) * (float) getWidth();
}
double SpectrumView::freqForX (float x) const
{
    return kFMin * std::pow (kFMax / kFMin, juce::jlimit (0.0, 1.0, (double) x / getWidth()));
}
float SpectrumView::yForEqDb (double db) const
{
    return (float) (getHeight() * (0.5 - db / (2.0 * kEqRange)));
}
double SpectrumView::eqDbForY (float y) const
{
    return (0.5 - (double) y / getHeight()) * 2.0 * kEqRange;
}

juce::Point<float> SpectrumView::nodePos (int node, const cl::ChainParams& p) const
{
    if (node == kHpfNode) return { xForFreq (p.hpfFreq), yForEqDb (0.0) };
    if (node == kLpfNode) return { xForFreq (p.lpfFreq), yForEqDb (0.0) };
    return { xForFreq (p.bFreq[(size_t) node]), yForEqDb (p.bGain[(size_t) node]) };
}

int SpectrumView::hitNode (juce::Point<float> pos) const
{
    const auto p = proc.readChainParams();
    int best = -1; float bestD = 14.0f;
    auto test = [&] (int node) { const float d = nodePos (node, p).getDistanceFrom (pos); if (d < bestD) { bestD = d; best = node; } };
    for (int b = 0; b < cl::kNumBands; ++b) if (p.bOn[(size_t) b]) test (b);
    if (p.hpfOn) test (kHpfNode);
    if (p.lpfOn) test (kLpfNode);
    if (best < 0) for (int b = 0; b < cl::kNumBands; ++b) test (b); // also allow grabbing off bands
    return best;
}

void SpectrumView::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff111316)); g.fillRoundedRectangle (r, 6.0f);

    // grid
    g.setFont (uiFont (10.0f));
    for (double f : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        const float x = xForFreq (f);
        g.setColour (kLine); g.drawVerticalLine ((int) x, 0.0f, r.getBottom());
        g.setColour (kMuted); g.drawText (f >= 1000.0 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f), (int) x + 3, getHeight() - 16, 40, 14, juce::Justification::left);
    }
    for (double db : { -18.0, -12.0, -6.0, 0.0, 6.0 })
    {
        const float y = yForEqDb (db);
        g.setColour (db == 0.0 ? kLine.brighter (0.3f) : kLine); g.drawHorizontalLine ((int) y, 0.0f, r.getRight());
        g.setColour (kMuted); g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), getWidth() - 34, (int) y - 13, 30, 12, juce::Justification::right);
    }

    // spectra
    const auto& an = proc.getAnalyzer();
    const int W = getWidth();
    float peak = -200.0f;
    for (int x = 0; x < W; x += 4) peak = std::max (peak, an.displayDb (cl::kClean, freqForX ((float) x)));
    specRef += 0.15f * (peak - specRef);
    auto drawSpec = [&] (int sig, juce::Colour c, bool fill)
    {
        juce::Path path;
        for (int x = 0; x <= W; x += 2)
        {
            const float db = an.displayDb (sig, freqForX ((float) x)) - specRef;
            const float y = juce::jlimit (0.0f, (float) getHeight(), (float) (getHeight() * (0.06 - db / kSpecRange)));
            if (x == 0) path.startNewSubPath ((float) x, y); else path.lineTo ((float) x, y);
        }
        if (fill)
        {
            juce::Path f (path); f.lineTo ((float) W, (float) getHeight()); f.lineTo (0.0f, (float) getHeight()); f.closeSubPath();
            g.setColour (c.withAlpha (0.12f)); g.fillPath (f);
        }
        g.setColour (c); g.strokePath (path, juce::PathStrokeType (1.3f));
    };
    drawSpec (cl::kDirty, kDirty.withAlpha (0.8f), false);
    drawSpec (cl::kClean, kClean.withAlpha (0.7f), false);
    drawSpec (cl::kProc, kAccent, true);

    // reveal markers
    const bool ja = proc.isJapanese();
    if (proc.isRevealed())
    {
        g.setFont (uiFont (11.0f, true));
        for (const auto& it : proc.getChallenge().items)
        {
            if (it.type == cl::DirtType::None) continue;
            juce::String label; juce::Array<double> fs;
            if (it.type == cl::DirtType::Peak)   { fs.add (it.freq); label = juce::String::fromUTF8 (peakName (it.category, ja)) + " +" + juce::String (it.gainDb, 1) + "dB Q" + juce::String (it.q, 1); }
            if (it.type == cl::DirtType::Hum)    { for (int h = 1; h <= (int) it.q; ++h) fs.add (it.freq * h); label = juce::String::fromUTF8 (ja ? "ハム " : "Hum ") + juce::String ((int) it.freq) + "Hz"; }
            if (it.type == cl::DirtType::Rumble) { fs.add (it.freq); label = juce::String::fromUTF8 (ja ? "ランブル ≤" : "Rumble ≤") + fmtHz (it.freq); }
            if (it.type == cl::DirtType::Hiss)   { fs.add (it.freq); label = juce::String::fromUTF8 (ja ? "ヒス ≥" : "Hiss ≥") + fmtHz (it.freq); }
            g.setColour (juce::Colours::yellow.withAlpha (0.75f));
            for (double f : fs) { const float x = xForFreq (f); g.drawLine (x, 18.0f, x, (float) getHeight() - 18.0f, 1.0f); }
            const float x0 = xForFreq (fs[0]);
            g.drawText (label, (int) x0 + 4, 4, 220, 14, juce::Justification::left);
        }
    }

    // EQ curve
    const auto p = proc.readChainParams();
    const double sr = proc.getSampleRateSafe();
    juce::Path curve;
    for (int x = 0; x <= W; x += 2)
    {
        const double db = juce::Decibels::gainToDecibels (cl::CleanChain::magnitudeAt (p, sr, freqForX ((float) x)), -60.0);
        const float y = juce::jlimit (-2.0f, (float) getHeight() + 2.0f, yForEqDb (db));
        if (x == 0) curve.startNewSubPath ((float) x, y); else curve.lineTo ((float) x, y);
    }
    g.setColour (kCurve); g.strokePath (curve, juce::PathStrokeType (2.0f));

    // nodes
    g.setFont (uiFont (10.5f, true));
    for (int b = 0; b < cl::kNumBands; ++b)
    {
        const auto pos = nodePos (b, p);
        const bool on = p.bOn[(size_t) b], sel = editor.selectedBand() == b;
        const float rad = sel ? 9.0f : 7.5f;
        g.setColour (on ? kAccent : kMuted.withAlpha (0.35f));
        if (on) g.fillEllipse (pos.x - rad, pos.y - rad, rad * 2, rad * 2);
        else g.drawEllipse (pos.x - rad, pos.y - rad, rad * 2, rad * 2, 1.2f);
        if (sel) { g.setColour (kCurve); g.drawEllipse (pos.x - rad - 2, pos.y - rad - 2, rad * 2 + 4, rad * 2 + 4, 1.2f); }
        g.setColour (on ? juce::Colours::black : kMuted);
        g.drawText (juce::String (b + 1), juce::Rectangle<float> (pos.x - rad, pos.y - rad, rad * 2, rad * 2), juce::Justification::centred);
    }
    for (int node : { (int) kHpfNode, (int) kLpfNode })
    {
        const bool on = node == kHpfNode ? p.hpfOn : p.lpfOn;
        if (! on) continue;
        const auto pos = nodePos (node, p);
        g.setColour (kCurve); g.fillRect (pos.x - 7, pos.y - 7, 14.0f, 14.0f);
        g.setColour (juce::Colours::black); g.drawText (node == kHpfNode ? "H" : "L", juce::Rectangle<float> (pos.x - 7, pos.y - 7, 14, 14), juce::Justification::centred);
    }

    // legend
    g.setFont (uiFont (10.5f));
    int lx = 8;
    for (auto [c, t] : { std::pair<juce::Colour, juce::String> { kClean, "Clean" }, { kDirty, "Dirty" }, { kAccent, "Processed" }, { kCurve, "EQ" } })
    {
        g.setColour (c); g.fillRect (lx, getHeight() - 30, 10, 3);
        g.setColour (kMuted); g.drawText (t, lx + 14, getHeight() - 36, 70, 14, juce::Justification::left);
        lx += 82;
    }
}

void SpectrumView::beginGestures (int node)
{
    auto beg = [this] (const juce::String& id) { if (auto* pr = proc.apvts.getParameter (id)) pr->beginChangeGesture(); };
    if (node == kHpfNode) beg (pid::hpfFreq);
    else if (node == kLpfNode) beg (pid::lpfFreq);
    else { beg (bandId (node, "Freq")); beg (bandId (node, "Gain")); }
}
void SpectrumView::endGestures (int node)
{
    auto end = [this] (const juce::String& id) { if (auto* pr = proc.apvts.getParameter (id)) pr->endChangeGesture(); };
    if (node == kHpfNode) end (pid::hpfFreq);
    else if (node == kLpfNode) end (pid::lpfFreq);
    else { end (bandId (node, "Freq")); end (bandId (node, "Gain")); }
}

void SpectrumView::mouseDown (const juce::MouseEvent& e)
{
    dragNode = hitNode (e.position);
    if (dragNode >= 0 && dragNode < cl::kNumBands) editor.selectBand (dragNode);
    if (dragNode >= 0) beginGestures (dragNode);
}

void SpectrumView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragNode < 0) return;
    auto set = [this] (const juce::String& id, float v) { if (auto* pr = proc.apvts.getParameter (id)) pr->setValueNotifyingHost (pr->convertTo0to1 (v)); };
    const double f = freqForX (e.position.x);
    if (dragNode == kHpfNode) { set (pid::hpfFreq, (float) f); return; }
    if (dragNode == kLpfNode) { set (pid::lpfFreq, (float) f); return; }
    set (bandId (dragNode, "Freq"), (float) f);
    if (! e.mods.isShiftDown()) set (bandId (dragNode, "Gain"), (float) juce::jlimit (-24.0, 12.0, eqDbForY (e.position.y)));
    if (auto* on = proc.apvts.getParameter (bandId (dragNode, "On")); on != nullptr && on->getValue() < 0.5f) on->setValueNotifyingHost (1.0f);
}

void SpectrumView::mouseUp (const juce::MouseEvent&)
{
    if (dragNode >= 0) endGestures (dragNode);
    dragNode = -1;
}

void SpectrumView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int n = hitNode (e.position);
    auto toggle = [this] (const juce::String& id) { if (auto* pr = proc.apvts.getParameter (id)) pr->setValueNotifyingHost (pr->getValue() > 0.5f ? 0.0f : 1.0f); };
    if (n == kHpfNode) toggle (pid::hpfOn);
    else if (n == kLpfNode) toggle (pid::lpfOn);
    else if (n >= 0) toggle (bandId (n, "On"));
}

void SpectrumView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    int b = hitNode (e.position);
    if (b < 0 || b >= cl::kNumBands) b = editor.selectedBand();
    if (auto* pr = proc.apvts.getParameter (bandId (b, "Q")))
    {
        const float q = pr->convertFrom0to1 (pr->getValue()) * std::pow (1.15f, w.deltaY * 6.0f);
        pr->beginChangeGesture(); pr->setValueNotifyingHost (pr->convertTo0to1 (juce::jlimit (0.3f, 100.0f, q))); pr->endChangeGesture();
    }
}

//==============================================================================
// Editor
CleanupEditor::CleanupEditor (CleanupProcessor& p)
    : AudioProcessorEditor (&p), proc (p), spectrum (p, *this)
{
    setLookAndFeel (nullptr);
    getLookAndFeel().setColour (juce::Slider::rotarySliderFillColourId, kAccent);
    getLookAndFeel().setColour (juce::Slider::thumbColourId, kAccent);
    getLookAndFeel().setColour (juce::TextButton::buttonColourId, kPanel);
    getLookAndFeel().setColour (juce::TextButton::buttonOnColourId, kAccent.darker (0.3f));
    getLookAndFeel().setColour (juce::ComboBox::backgroundColourId, kPanel);

    addAndMakeVisible (spectrum);

    auto setupCombo = [this] (juce::ComboBox& c, juce::StringArray items) { c.addItemList (items, 1); addAndMakeVisible (c); };
    setupCombo (stageBox, { "Stage 0: HPF / LPF", "Stage 1: EQ" });
    setupCombo (sourceBox, { "Input", "Demo" });
    juce::StringArray pats; for (int i = 0; i < StemSynth::kNumVariations; ++i) pats.add (juce::String::fromUTF8 (StemSynth::variationName (i, false)));
    setupCombo (demoBox, pats);
    setupCombo (hpfSlope, { "6 dB", "12 dB", "24 dB", "48 dB" });
    setupCombo (lpfSlope, { "6 dB", "12 dB", "24 dB", "48 dB" });

    stageAtt    = std::make_unique<CA> (proc.apvts, pid::stage, stageBox);
    sourceAtt   = std::make_unique<CA> (proc.apvts, pid::source, sourceBox);
    hpfSlopeAtt = std::make_unique<CA> (proc.apvts, pid::hpfSlope, hpfSlope);
    lpfSlopeAtt = std::make_unique<CA> (proc.apvts, pid::lpfSlope, lpfSlope);
    demoBox.setSelectedItemIndex ((int) proc.apvts.getRawParameterValue (pid::demoVar)->load(), juce::dontSendNotification);
    demoBox.onChange = [this] { if (auto* pr = proc.apvts.getParameter (pid::demoVar)) pr->setValueNotifyingHost (pr->convertTo0to1 ((float) demoBox.getSelectedItemIndex())); };

    for (auto* b : { &newBtn, &revealBtn, &langBtn }) addAndMakeVisible (*b);
    newBtn.onClick = [this] { proc.newChallenge(); revealBtn.setToggleState (false, juce::dontSendNotification); };
    revealBtn.setClickingTogglesState (true);
    revealBtn.onClick = [this] { proc.setRevealed (revealBtn.getToggleState()); };
    langBtn.onClick = [this] { proc.setJapanese (! proc.isJapanese()); refreshTexts(); };
    stageBox.onChange = [this] { refreshTexts(); };

    const char* monNames[4] = { "Clean", "Dirty", "Processed", "Delta" };
    for (int i = 0; i < 4; ++i)
    {
        auto& b = monBtns[(size_t) i];
        b.setButtonText (monNames[i]);
        b.setClickingTogglesState (false);
        b.onClick = [this, i] { if (auto* pr = proc.apvts.getParameter (pid::monitor)) pr->setValueNotifyingHost (pr->convertTo0to1 ((float) i)); };
        addAndMakeVisible (b);
    }

    auto setupKnob = [this] (juce::Slider& s)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 18);
        addAndMakeVisible (s);
    };
    for (auto* s : { &hpfFreq, &lpfFreq, &outGain, &bFreq, &bGain, &bQ }) setupKnob (*s);
    for (auto* t : { &hpfOn, &lpfOn, &bandOn }) addAndMakeVisible (*t);
    hpfOnAtt   = std::make_unique<BA> (proc.apvts, pid::hpfOn, hpfOn);
    lpfOnAtt   = std::make_unique<BA> (proc.apvts, pid::lpfOn, lpfOn);
    hpfFreqAtt = std::make_unique<SA> (proc.apvts, pid::hpfFreq, hpfFreq);
    lpfFreqAtt = std::make_unique<SA> (proc.apvts, pid::lpfFreq, lpfFreq);
    outAtt     = std::make_unique<SA> (proc.apvts, pid::outGain, outGain);

    for (int b = 0; b < cl::kNumBands; ++b)
    {
        auto& bt = bandBtns[(size_t) b];
        bt.setButtonText (juce::String (b + 1));
        bt.setRadioGroupId (77);
        bt.setClickingTogglesState (true);
        bt.onClick = [this, b] { selectBand (b); };
        addAndMakeVisible (bt);
    }
    for (auto* l : { &lHpf, &lLpf, &lBand, &lFreq, &lGain, &lQ, &lOut })
    {
        l->setColour (juce::Label::textColourId, kMuted);
        l->setFont (uiFont (11.0f, true));
        l->setJustificationType (juce::Justification::centred);
        addAndMakeVisible (*l);
    }
    lFreq.setText ("Freq", juce::dontSendNotification); lGain.setText ("Gain", juce::dontSendNotification);
    lQ.setText ("Q", juce::dontSendNotification);       lOut.setText ("Output", juce::dontSendNotification);

    selectBand (0);
    refreshTexts();
    setSize (1000, 680);
    startTimerHz (30);
}

CleanupEditor::~CleanupEditor() { stopTimer(); }

void CleanupEditor::selectBand (int b)
{
    selBand = juce::jlimit (0, cl::kNumBands - 1, b);
    bandBtns[(size_t) selBand].setToggleState (true, juce::dontSendNotification);
    rebindBandControls();
    spectrum.repaint();
}

void CleanupEditor::rebindBandControls()
{
    bandOnAtt.reset(); bFreqAtt.reset(); bGainAtt.reset(); bQAtt.reset();
    bandOnAtt = std::make_unique<BA> (proc.apvts, bandId (selBand, "On"), bandOn);
    bFreqAtt  = std::make_unique<SA> (proc.apvts, bandId (selBand, "Freq"), bFreq);
    bGainAtt  = std::make_unique<SA> (proc.apvts, bandId (selBand, "Gain"), bGain);
    bQAtt     = std::make_unique<SA> (proc.apvts, bandId (selBand, "Q"), bQ);
    lBand.setText (tr ("バンド ", "Band ") + juce::String (selBand + 1), juce::dontSendNotification);
}

void CleanupEditor::refreshTexts()
{
    newBtn.setButtonText (tr ("新しい課題", "New Challenge"));
    revealBtn.setButtonText (tr ("答え合わせ", "Reveal"));
    langBtn.setButtonText (proc.isJapanese() ? "EN" : "JA");
    lHpf.setText (tr ("ローカット", "Low Cut"), juce::dontSendNotification);
    lLpf.setText (tr ("ハイカット", "High Cut"), juce::dontSendNotification);
    lBand.setText (tr ("バンド ", "Band ") + juce::String (selBand + 1), juce::dontSendNotification);
    repaint();
}

void CleanupEditor::timerCallback()
{
    const int mon = (int) proc.apvts.getRawParameterValue (pid::monitor)->load();
    for (int i = 0; i < 4; ++i) monBtns[(size_t) i].setToggleState (i == mon, juce::dontSendNotification);
    const int dv = (int) proc.apvts.getRawParameterValue (pid::demoVar)->load();
    if (demoBox.getSelectedItemIndex() != dv) demoBox.setSelectedItemIndex (dv, juce::dontSendNotification);
    demoBox.setEnabled (proc.apvts.getRawParameterValue (pid::source)->load() > 0.5f);
    if (revealBtn.getToggleState() != proc.isRevealed()) revealBtn.setToggleState (proc.isRevealed(), juce::dontSendNotification);
    spectrum.repaint();
    repaint (scoreArea);
}

void CleanupEditor::resized()
{
    auto r = getLocalBounds().reduced (12);
    headerArea = r.removeFromTop (40);
    {
        auto h = headerArea;
        h.removeFromLeft (250); // title
        langBtn.setBounds (h.removeFromRight (44).reduced (2, 6));
        h.removeFromRight (6);
        demoBox.setBounds (h.removeFromRight (120).reduced (2, 6));
        sourceBox.setBounds (h.removeFromRight (90).reduced (2, 6));
        h.removeFromRight (10);
        revealBtn.setBounds (h.removeFromRight (100).reduced (2, 6));
        newBtn.setBounds (h.removeFromRight (110).reduced (2, 6));
        stageBox.setBounds (h.removeFromRight (170).reduced (2, 6));
    }
    auto monRow = r.removeFromTop (30);
    for (int i = 0; i < 4; ++i) monBtns[(size_t) i].setBounds (monRow.removeFromLeft (96).reduced (2, 2));
    r.removeFromTop (6);

    auto bottom = r.removeFromBottom (210);
    spectrum.setBounds (r.reduced (0, 2));

    bottom.removeFromTop (10);
    scoreArea = bottom.removeFromRight (380);
    auto ctrl = bottom;

    auto col = [&] (int w) { auto c = ctrl.removeFromLeft (w); ctrl.removeFromLeft (8); return c; };
    {   // filters
        auto c = col (190);
        lHpf.setBounds (c.removeFromTop (16));
        auto row = c.removeFromTop (90);
        auto left = row.removeFromLeft (84);
        hpfOn.setBounds (left.removeFromTop (24)); hpfSlope.setBounds (left.removeFromTop (26).reduced (0, 2));
        hpfFreq.setBounds (row);
        lLpf.setBounds (c.removeFromTop (16));
        row = c.removeFromTop (90);
        left = row.removeFromLeft (84);
        lpfOn.setBounds (left.removeFromTop (24)); lpfSlope.setBounds (left.removeFromTop (26).reduced (0, 2));
        lpfFreq.setBounds (row);
    }
    {   // band
        auto c = col (300);
        auto top = c.removeFromTop (26);
        lBand.setBounds (top.removeFromLeft (70));
        for (auto& b : bandBtns) b.setBounds (top.removeFromLeft (30).reduced (1));
        bandOn.setBounds (top.reduced (4, 0));
        c.removeFromTop (8);
        auto labels = c.removeFromTop (16);
        const int w = c.getWidth() / 3;
        lFreq.setBounds (labels.removeFromLeft (w)); lGain.setBounds (labels.removeFromLeft (w)); lQ.setBounds (labels);
        bFreq.setBounds (c.removeFromLeft (w).withHeight (110));
        bGain.setBounds (c.removeFromLeft (w).withHeight (110));
        bQ.setBounds (c.withHeight (110));
    }
    {   // output
        auto c = col (80);
        lOut.setBounds (c.removeFromTop (16));
        outGain.setBounds (c.removeFromTop (100));
    }
}

void CleanupEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBg);
    auto h = headerArea;
    g.setColour (kText); g.setFont (uiFont (20.0f, true));
    g.drawText ("CLEANUP LAB", h.removeFromLeft (150), juce::Justification::centredLeft);
    g.setColour (kMuted); g.setFont (uiFont (11.0f));
    g.drawText ("by Johan Plus Kei", h.removeFromLeft (110), juce::Justification::centredLeft);
    paintScorePanel (g, scoreArea);
}

juce::String CleanupEditor::lessonText() const
{
    if (proc.getStage() == 0)
        return tr ("Dirty と Clean を切り替え、低域のゴロゴロ／高域のサーッを聴き分けます。HPF/LPF は汚れの帯域ぎりぎりに。上げすぎると「削りすぎ」が増えます。",
                   "Switch Dirty/Clean to hear the low rumble or the hiss. Put the HPF/LPF just at the edge of the problem; going too far adds over-cut.");
    return tr ("+10dB・Q4前後のブーストで周波数を探し、見つけたらカットに反転。量は汚れと同じくらいが正解。ハムは Q80 以上の深いノッチを倍音ごとに。Delta で削った成分だけを確認。",
               "Sweep with a +10 dB, Q≈4 boost, then flip it to a cut. Cut about as much as the problem. For hum, notch each harmonic with Q ≥ 80. Use Delta to hear what you removed.");
}

juce::String CleanupEditor::revealText() const
{
    const auto p = proc.readChainParams();
    const bool ja = proc.isJapanese();
    juce::StringArray lines;
    for (const auto& it : proc.getChallenge().items)
    {
        if (it.type == cl::DirtType::Peak)
        {
            int best = -1; double bestOct = 99.0;
            for (int b = 0; b < cl::kNumBands; ++b)
                if (p.bOn[(size_t) b] && p.bGain[(size_t) b] < 0.0f)
                {
                    const double o = std::abs (std::log2 (p.bFreq[(size_t) b] / it.freq));
                    if (o < bestOct && o <= 1.0) { bestOct = o; best = b; }
                }
            juce::String s = juce::String::fromUTF8 (peakName (it.category, ja)) + ": " + fmtHz (it.freq) + " +" + juce::String (it.gainDb, 1) + "dB Q" + juce::String (it.q, 1);
            if (best >= 0)
            {
                const double dOct = std::log2 (p.bFreq[(size_t) best] / it.freq);
                const double dDb = p.bGain[(size_t) best] + it.gainDb;
                const bool ok = std::abs (dOct) <= 1.0 / 6.0 && std::abs (dDb) <= 1.5;
                s << "  →  #" << (best + 1) << " " << (dOct >= 0 ? "+" : "") << juce::String (dOct, 2) << "oct, "
                  << (dDb >= 0 ? "+" : "") << juce::String (dDb, 1) << "dB " << juce::String::fromUTF8 (ok ? "✓" : "×");
            }
            else s << juce::String::fromUTF8 (ja ? "  →  未処理" : "  →  untreated");
            lines.add (s);
        }
        else if (it.type == cl::DirtType::Hum)
        {
            int hit = 0;
            for (int h = 1; h <= (int) it.q; ++h)
                for (int b = 0; b < cl::kNumBands; ++b)
                    if (p.bOn[(size_t) b] && p.bGain[(size_t) b] < -6.0f && std::abs (std::log2 (p.bFreq[(size_t) b] / (it.freq * h))) < 0.03) { ++hit; break; }
            lines.add (juce::String::fromUTF8 (ja ? "ハム " : "Hum ") + juce::String ((int) it.freq) + "Hz ×" + juce::String ((int) it.q)
                       + juce::String::fromUTF8 (ja ? "  →  ノッチ " : "  →  notched ") + juce::String (hit) + "/" + juce::String ((int) it.q));
        }
        else if (it.type == cl::DirtType::Rumble)
            lines.add (juce::String::fromUTF8 (ja ? "ランブル ≤ " : "Rumble ≤ ") + fmtHz (it.freq) + "  →  HPF " + (p.hpfOn ? fmtHz (p.hpfFreq) : juce::String ("off")));
        else if (it.type == cl::DirtType::Hiss)
            lines.add (juce::String::fromUTF8 (ja ? "ヒス ≥ " : "Hiss ≥ ") + fmtHz (it.freq) + "  →  LPF " + (p.lpfOn ? fmtHz (p.lpfFreq) : juce::String ("off")));
    }
    return lines.joinIntoString ("\n");
}

void CleanupEditor::paintScorePanel (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (kPanel); g.fillRoundedRectangle (area.toFloat(), 6.0f);
    auto r = area.reduced (12, 8);
    const auto& s = proc.getScore();

    auto top = r.removeFromTop (54);
    if (! s.valid)
    {
        g.setColour (kMuted); g.setFont (uiFont (13.0f, true));
        g.drawText (tr ("解析中… 再生してください (", "Analysing… play audio (") + juce::String (s.analysedSeconds, 1) + " / 2.0 s)", top, juce::Justification::centredLeft);
    }
    else
    {
        const juce::Colour sc = s.score >= 85 ? kAccent : (s.score >= 60 ? juce::Colours::orange : kDirty);
        g.setColour (sc); g.setFont (uiFont (40.0f, true));
        g.drawText (juce::String ((int) std::round (s.score)), top.removeFromLeft (80), juce::Justification::centredLeft);
        g.setFont (uiFont (11.5f));
        g.setColour (kText);
        g.drawText (tr ("処理前 ", "Before ") + juce::String ((int) std::round (s.beforeScore)), top.removeFromTop (18), juce::Justification::left);
        g.setColour (kDirty);
        g.drawText (tr ("残り汚れ ", "Residual ") + juce::String (s.residualDb, 1) + " dB", top.removeFromTop (18), juce::Justification::left);
        g.setColour (kWarn);
        g.drawText (tr ("削りすぎ ", "Over-cut ") + juce::String (s.overDb, 1) + " dB", top.removeFromTop (18), juce::Justification::left);
    }

    // band error bars: up = problem left (red), down = over-cut (blue)
    auto bars = r.removeFromTop (46);
    const float mid = (float) bars.getCentreY();
    const float bw = (float) bars.getWidth() / cl::kNumScoreBands;
    g.setColour (kLine); g.drawHorizontalLine ((int) mid, (float) bars.getX(), (float) bars.getRight());
    if (s.valid)
        for (int k = 0; k < cl::kNumScoreBands; ++k)
        {
            const float e = juce::jlimit (-12.0f, 12.0f, s.bandErr[(size_t) k]);
            const float hgt = std::abs (e) / 12.0f * (bars.getHeight() * 0.5f);
            const float x = bars.getX() + k * bw;
            if (s.dirtBand[(size_t) k] && proc.isRevealed()) { g.setColour (juce::Colours::yellow.withAlpha (0.15f)); g.fillRect (x, (float) bars.getY(), bw, (float) bars.getHeight()); }
            g.setColour (e > 0.5f ? kDirty : (e < -1.0f ? kWarn : kMuted));
            if (e >= 0) g.fillRect (x + 1, mid - hgt, bw - 2, hgt); else g.fillRect (x + 1, mid, bw - 2, hgt);
        }
    r.removeFromTop (6);

    g.setFont (uiFont (11.0f));
    if (proc.isRevealed())
    {
        g.setColour (juce::Colours::yellow.withAlpha (0.85f));
        g.drawMultiLineText (revealText(), r.getX(), r.getY() + 12, r.getWidth());
    }
    else
    {
        g.setColour (kMuted);
        g.drawFittedText (lessonText(), r, juce::Justification::topLeft, 6);
    }
}
