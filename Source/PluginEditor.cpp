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
    static const char* jn[6] = { "こもり", "箱鳴り", "鼻詰まり", "刺さり", "歯擦音", "膨らみ" };
    static const char* en[6] = { "Mud", "Boxiness", "Nasal", "Harshness", "Sibilance", "Boom" };
    return (ja ? jn : en)[juce::jlimit (0, 5, cat)];
}
juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
}

//==============================================================================
// SpectrumView
float SpectrumView::xForFreq (double f) const  { return (float) (std::log (f / kFMin) / std::log (kFMax / kFMin)) * (float) getWidth(); }
double SpectrumView::freqForX (float x) const  { return kFMin * std::pow (kFMax / kFMin, juce::jlimit (0.0, 1.0, (double) x / getWidth())); }
float SpectrumView::yForEqDb (double db) const { return (float) (getHeight() * (0.5 - db / (2.0 * kEqRange))); }
double SpectrumView::eqDbForY (float y) const  { return (0.5 - (double) y / getHeight()) * 2.0 * kEqRange; }

juce::Point<float> SpectrumView::nodePos (int node, const cl::ChainParams& p) const
{
    if (node == kHpfNode) return { xForFreq (p.hpfFreq), yForEqDb (0.0) };
    if (node == kLpfNode) return { xForFreq (p.lpfFreq), yForEqDb (0.0) };
    if (node >= kDynNode0) return { xForFreq (p.dyn[(size_t) (node - kDynNode0)].freq), yForEqDb (0.0) };
    return { xForFreq (p.bFreq[(size_t) node]), yForEqDb (p.bGain[(size_t) node]) };
}

int SpectrumView::hitNode (juce::Point<float> pos) const
{
    const auto p = proc.readChainParams();
    const auto t = proc.getTools();
    int best = -1; float bestD = 16.0f;
    auto test = [&] (int node) { const float d = nodePos (node, p).getDistanceFrom (pos); if (d < bestD) { bestD = d; best = node; } };
    for (int b = 0; b < t.nBands; ++b) test (b);
    for (int k = 0; k < t.nDyn; ++k) test (kDynNode0 + k);
    if (t.hpf) test (kHpfNode);
    if (t.lpf) test (kLpfNode);
    return best;
}

void SpectrumView::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff111316)); g.fillRoundedRectangle (r, 6.0f);
    const bool isJa = proc.isJapanese();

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
    if (proc.isRevealed())
    {
        g.setFont (uiFont (11.0f, true));
        for (const auto& it : proc.getChallenge().items)
        {
            if (it.type == cl::DirtType::None) continue;
            juce::String label; juce::Array<double> fs;
            if (it.type == cl::DirtType::Peak)   { fs.add (it.freq); label = u8 (peakName (it.category, isJa)) + " +" + juce::String (it.gainDb, 1) + "dB Q" + juce::String (it.q, 1); }
            if (it.type == cl::DirtType::Hum)    { for (int h = 1; h <= (int) it.q; ++h) fs.add (it.freq * h); label = u8 (isJa ? "ハム " : "Hum ") + juce::String ((int) it.freq) + "Hz"; }
            if (it.type == cl::DirtType::Rumble) { fs.add (it.freq); label = u8 (isJa ? "ランブル ≤" : "Rumble ≤") + fmtHz (it.freq); }
            if (it.type == cl::DirtType::Hiss)   { fs.add (it.freq); label = u8 (isJa ? "高域ノイズ ≥" : "HF noise ≥") + fmtHz (it.freq); }
            if (it.type == cl::DirtType::MovingRes) { fs.add (it.freq); fs.add (it.freq * 3.5); label = u8 (isJa ? "動く共鳴 " : "Moving resonances ") + juce::String (it.category) + u8 (isJa ? "つ  " : "  ") + fmtHz (it.freq) + "–" + fmtHz (it.freq * 3.5) + " +" + juce::String (it.gainDb, 1) + "dB"; }
            if (it.type == cl::DirtType::DynPeak) { fs.add (it.freq); label = u8 (isJa ? "強い時だけの山 " : "Dynamic peak ") + fmtHz (it.freq) + " +" + juce::String (it.gainDb, 1) + "dB"; }
            g.setColour (kGold.withAlpha (0.8f));
            for (double f : fs) { const float x = xForFreq (f); g.drawLine (x, 18.0f, x, (float) getHeight() - 18.0f, 1.0f); }
            const float x0 = xForFreq (fs[0]);
            g.drawText (label, (int) juce::jmin (x0 + 4.0f, (float) W - 220.0f), 4, 220, 14, juce::Justification::left);
        }
    }

    // EQ curve
    const auto p = proc.readChainParams();
    const auto t = proc.getTools();
    const double sr = proc.getSampleRateSafe();
    float gr[cl::kNumDyn];
    for (int k = 0; k < cl::kNumDyn; ++k) gr[k] = proc.getGainReduction (k);
    juce::Path curve;
    for (int x = 0; x <= W; x += 2)
    {
        const double db = juce::Decibels::gainToDecibels (cl::CleanChain::magnitudeAt (p, sr, freqForX ((float) x), gr), -60.0);
        const float y = juce::jlimit (-2.0f, (float) getHeight() + 2.0f, yForEqDb (db));
        if (x == 0) curve.startNewSubPath ((float) x, y); else curve.lineTo ((float) x, y);
    }
    g.setColour (kCurve); g.strokePath (curve, juce::PathStrokeType (2.0f));

    // resonance suppressor: what it is cutting right now (orange, hanging from 0 dB) and its band (dashed)
    if (t.reso)
    {
        juce::Path rp, line;
        const float y0 = yForEqDb (0.0);
        rp.startNewSubPath (0.0f, y0);
        bool started = false;
        for (int i = 0; i < jpk::ResonanceSuppressor::kDisp; ++i)
        {
            const float grDb = proc.resoDisplayGr (i);
            const float x = xForFreq (jpk::ResonanceSuppressor::displayFreq (i));
            const float y = juce::jlimit (y0, (float) getHeight(), yForEqDb (grDb));
            rp.lineTo (x, y);
            if (grDb < -0.05f) { if (! started) { line.startNewSubPath (x, y0); started = true; } line.lineTo (x, y); }
            else if (started) { line.lineTo (x, y0); started = false; }
        }
        rp.lineTo ((float) W, y0); rp.closeSubPath();
        g.setColour (juce::Colours::orange.withAlpha (0.35f)); g.fillPath (rp);
        g.setColour (juce::Colours::orange); g.strokePath (line, juce::PathStrokeType (1.2f));   // only where it cuts, so the EQ line stays visible
        if (p.reso.on)
            for (float f : { p.reso.loHz, p.reso.hiHz })
            {
                const float x = xForFreq (f);
                const float dl[2] { 4.0f, 4.0f };
                g.setColour (juce::Colours::orange.withAlpha (0.6f));
                g.drawDashedLine (juce::Line<float> (x, 18.0f, x, (float) getHeight() - 20.0f), dl, 2, 1.0f);
            }
    }

    // handles (only the tools this mission allows)
    g.setFont (uiFont (11.0f, true));
    for (int b = 0; b < t.nBands; ++b)
    {
        const auto pos = nodePos (b, p);
        const bool on = p.bOn[(size_t) b], sel = editor.selectedBand() == b, hov = hoverNode == b;
        const float rad = (sel || hov) ? 10.0f : 8.5f;
        g.setColour (on ? kAccent : kMuted.withAlpha (0.5f));
        if (on) g.fillEllipse (pos.x - rad, pos.y - rad, rad * 2, rad * 2);
        else g.drawEllipse (pos.x - rad, pos.y - rad, rad * 2, rad * 2, 1.5f);
        if (sel && t.nBands > 1) { g.setColour (kCurve); g.drawEllipse (pos.x - rad - 2, pos.y - rad - 2, rad * 2 + 4, rad * 2 + 4, 1.2f); }
        g.setColour (on ? juce::Colours::black : kMuted);
        g.drawText (juce::String (b + 1), juce::Rectangle<float> (pos.x - rad, pos.y - rad, rad * 2, rad * 2), juce::Justification::centred);
    }
    for (int k = 0; k < t.nDyn; ++k)
    {
        const auto& d = p.dyn[(size_t) k];
        const auto pos = nodePos (kDynNode0 + k, p);
        // range (faint) and live gain reduction (orange) below the diamond
        g.setColour (kGold.withAlpha (0.18f));
        g.fillRect (pos.x - 3.0f, pos.y, 6.0f, yForEqDb (-d.rangeDb) - pos.y);
        g.setColour (juce::Colours::orange);
        g.fillRect (pos.x - 3.0f, pos.y, 6.0f, yForEqDb (-gr[k]) - pos.y);
        juce::Path dia;
        const float s2 = (hoverNode == kDynNode0 + k) ? 11.0f : 10.0f;
        dia.addQuadrilateral (pos.x, pos.y - s2, pos.x + s2, pos.y, pos.x, pos.y + s2, pos.x - s2, pos.y);
        g.setColour (d.on ? kGold : kMuted); g.fillPath (dia);
        g.setColour (juce::Colours::black); g.setFont (uiFont (10.0f, true));
        g.drawText ("D" + juce::String (k + 1), juce::Rectangle<float> (pos.x - 10, pos.y - 7, 20, 14), juce::Justification::centred);
    }
    for (int node : { (int) kHpfNode, (int) kLpfNode })
    {
        if (node == kHpfNode ? ! t.hpf : ! t.lpf) continue;
        const bool on = node == kHpfNode ? p.hpfOn : p.lpfOn;
        const auto pos = nodePos (node, p);
        const float s = hoverNode == node ? 9.0f : 8.0f;
        g.setColour (on ? kCurve : kMuted);
        g.fillRect (pos.x - s, pos.y - s, s * 2, s * 2);
        g.setColour (juce::Colours::black);
        g.drawText (node == kHpfNode ? "H" : "L", juce::Rectangle<float> (pos.x - s, pos.y - s, s * 2, s * 2), juce::Justification::centred);
        g.setColour (kCurve.withAlpha (0.8f)); g.setFont (uiFont (10.5f));
        const juce::String lab = (node == kHpfNode ? tr2 (isJa, "ローカット ", "Low cut ") : tr2 (isJa, "ハイカット ", "High cut ")) + fmtHz (node == kHpfNode ? p.hpfFreq : p.lpfFreq);
        const float lx = node == kHpfNode ? pos.x + 12.0f : pos.x - 132.0f;
        g.drawText (lab, (int) lx, (int) pos.y + 10, 120, 14, node == kHpfNode ? juce::Justification::left : juce::Justification::right);
        g.setFont (uiFont (11.0f, true));
    }

    if (editor.needsMethodChoice())
    {
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (r, 6.0f);
        return;
    }

    // legend + how-to line
    g.setFont (uiFont (10.5f));
    int lx = getWidth() - 340;
    for (auto [c, txt] : { std::pair<juce::Colour, juce::String> { kClean, "Clean" }, { kDirty, "Dirty" }, { kAccent, "Processed" }, { kCurve, "EQ" } })
    {
        g.setColour (c); g.fillRect (lx, 12, 10, 3);
        g.setColour (kMuted); g.drawText (txt, lx + 14, 6, 70, 14, juce::Justification::left);
        lx += 82;
    }
    if (t.nBands > 0 || t.hpf || t.lpf || t.nDyn > 0 || t.reso)
    {
        juce::String how;
        if (t.nBands > 0) how << tr2 (isJa, "○ドラッグ＝周波数と量　", "Drag ○ = freq & gain   ")
                              << (t.lockedQ > 0.0f ? juce::String() : tr2 (isJa, "ホイール＝Q　", "Wheel = Q   "))
                              << tr2 (isJa, "Shift＋ドラッグ＝周波数だけ　", "Shift-drag = freq only   ");
        if (t.nDyn > 0) how << tr2 (isJa, "◇ドラッグ＝ダイナミックの周波数　", "Drag ◇ = dynamic freq   ");
        if (t.hpf || t.lpf) how << tr2 (isJa, "□ドラッグ＝カット周波数　", "Drag □ = cutoff   ");
        if (t.reso) how << tr2 (isJa, "オレンジ＝サプレッサーが今削っている量（下のつまみで調整）", "Orange = what the suppressor cuts now (knobs below)");
        g.setColour (kMuted.withAlpha (0.9f));
        g.drawText (how, 8, getHeight() - 36, getWidth() - 48, 14, juce::Justification::right);
    }
}

juce::String SpectrumView::tr2 (bool isJa, const char* jaText, const char* enText) { return juce::String::fromUTF8 (isJa ? jaText : enText); }

void SpectrumView::beginGestures (int node)
{
    auto beg = [this] (const juce::String& id) { if (auto* pr = proc.apvts.getParameter (id)) pr->beginChangeGesture(); };
    if (node == kHpfNode) beg (pid::hpfFreq);
    else if (node == kLpfNode) beg (pid::lpfFreq);
    else if (node >= kDynNode0) beg (dynId (node - kDynNode0, "Freq"));
    else { beg (bandId (node, "Freq")); beg (bandId (node, "Gain")); }
}
void SpectrumView::endGestures (int node)
{
    auto end = [this] (const juce::String& id) { if (auto* pr = proc.apvts.getParameter (id)) pr->endChangeGesture(); };
    if (node == kHpfNode) end (pid::hpfFreq);
    else if (node == kLpfNode) end (pid::lpfFreq);
    else if (node >= kDynNode0) end (dynId (node - kDynNode0, "Freq"));
    else { end (bandId (node, "Freq")); end (bandId (node, "Gain")); }
}

void SpectrumView::mouseMove (const juce::MouseEvent& e)
{
    const int h = hitNode (e.position);
    if (h != hoverNode) { hoverNode = h; setMouseCursor (h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor); repaint(); }
}

void SpectrumView::mouseDown (const juce::MouseEvent& e)
{
    dragNode = hitNode (e.position);
    if (dragNode >= 0 && dragNode < cl::kNumBands) editor.selectBand (dragNode);
    if (dragNode >= kDynNode0) editor.selectDyn (dragNode - kDynNode0);
    if (dragNode >= 0) beginGestures (dragNode);
}

void SpectrumView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragNode < 0) return;
    auto set = [this] (const juce::String& id, float v) { if (auto* pr = proc.apvts.getParameter (id)) pr->setValueNotifyingHost (pr->convertTo0to1 (v)); };
    const double f = freqForX (e.position.x);
    if (dragNode == kHpfNode) { set (pid::hpfFreq, (float) f); set (pid::hpfOn, 1.0f); return; }
    if (dragNode == kLpfNode) { set (pid::lpfFreq, (float) f); set (pid::lpfOn, 1.0f); return; }
    if (dragNode >= kDynNode0) { set (dynId (dragNode - kDynNode0, "Freq"), (float) f); set (dynId (dragNode - kDynNode0, "On"), 1.0f); return; }
    set (bandId (dragNode, "Freq"), (float) f);
    if (! e.mods.isShiftDown()) set (bandId (dragNode, "Gain"), (float) juce::jlimit (-24.0, 12.0, eqDbForY (e.position.y)));
    set (bandId (dragNode, "On"), 1.0f);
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
    else if (n >= kDynNode0) toggle (dynId (n - kDynNode0, "On"));
    else if (n >= 0) toggle (bandId (n, "On"));
}

void SpectrumView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const auto t = proc.getTools();
    const int hit = hitNode (e.position);
    if (hit >= kDynNode0)
    {
        if (auto* pr = proc.apvts.getParameter (dynId (hit - kDynNode0, "Q")))
        {
            const float q = pr->convertFrom0to1 (pr->getValue()) * std::pow (1.15f, w.deltaY * 6.0f);
            pr->beginChangeGesture(); pr->setValueNotifyingHost (pr->convertTo0to1 (juce::jlimit (0.3f, 20.0f, q))); pr->endChangeGesture();
        }
        return;
    }
    if (t.nBands == 0 || t.lockedQ > 0.0f) return;
    int b = hit;
    if (b < 0 || b >= t.nBands) b = juce::jlimit (0, t.nBands - 1, editor.selectedBand());
    if (auto* pr = proc.apvts.getParameter (bandId (b, "Q")))
    {
        const float q = pr->convertFrom0to1 (pr->getValue()) * std::pow (1.15f, w.deltaY * 6.0f);
        pr->beginChangeGesture(); pr->setValueNotifyingHost (pr->convertTo0to1 (juce::jlimit (0.3f, 100.0f, q))); pr->endChangeGesture();
    }
}

//==============================================================================
// Editor
CleanupView::CleanupView (CleanupProcessor& p)
    : proc (p), spectrum (p, *this), meterPanel (p)
{
    auto& lf = getLookAndFeel();
    lf.setColour (juce::Slider::rotarySliderFillColourId, kAccent);
    lf.setColour (juce::Slider::thumbColourId, kAccent);
    lf.setColour (juce::TextButton::buttonColourId, kPanel);
    lf.setColour (juce::TextButton::buttonOnColourId, kAccent.darker (0.3f));
    lf.setColour (juce::ComboBox::backgroundColourId, kPanel);
    lf.setColour (juce::PopupMenu::backgroundColourId, kPanel);

    addAndMakeVisible (spectrum);
    addAndMakeVisible (meterPanel);
    meterPanel.hideHints = [this] { return needsMethodChoice(); };
    vuRefBox.addItemList ({ "0VU = -18 dBFS", "0VU = -14 dBFS", "0VU = -20 dBFS" }, 1);
    addAndMakeVisible (vuRefBox);
    vuRefAtt = std::make_unique<CA> (proc.apvts, pid::vuRef, vuRefBox);
    addAndMakeVisible (resetIBtn);
    resetIBtn.onClick = [this] { proc.getMeters().requestIntegratedReset(); };

    addAndMakeVisible (missionBox);
    missionBox.onChange = [this]
    {
        const int idx = missionBox.getSelectedId() - 1;
        if (idx >= 0 && idx != proc.getMissionIndex()) { proc.setMission (idx); selectBand (0); selectDyn (0); resized(); repaint(); }
    };
    sourceBox.addItemList ({ "Input", "Demo", "Sample" }, 1); addAndMakeVisible (sourceBox);
    addChildComponent (sampleBox);
    sampleBox.onChange = [this]
    {
        const int id = sampleBox.getSelectedId();
        if (id == 9999)
        {
            auto folder = jpk::SampleSource::defaultFolder();
            folder.createDirectory();
            folder.startAsProcess();
            refreshSampleList();
            return;
        }
        if (id > 0 && id <= sampleFiles.size()) proc.loadSample (sampleFiles[id - 1]);
    };
    addChildComponent (playBtn);
    playBtn.onClick = [this] { proc.setPlaying (! proc.isPlaying()); };
    addChildComponent (calibBtn);
    calibBtn.onClick = [this] { proc.startInputCalibration(); };
    addAndMakeVisible (matchBtn);
    matchBtn.setClickingTogglesState (true);
    matchBtn.onClick = [this] { if (auto* pr = proc.apvts.getParameter (pid::matchLvl)) pr->setValueNotifyingHost (matchBtn.getToggleState() ? 1.0f : 0.0f); };
    sourceAtt = std::make_unique<CA> (proc.apvts, pid::source, sourceBox);
    juce::StringArray pats; for (int i = 0; i < StemSynth::kNumVariations; ++i) pats.add (u8 (StemSynth::variationName (i, false)));
    demoBox.addItemList (pats, 1); addAndMakeVisible (demoBox);
    demoBox.setSelectedItemIndex ((int) proc.apvts.getRawParameterValue (pid::demoVar)->load(), juce::dontSendNotification);
    demoBox.onChange = [this] { if (auto* pr = proc.apvts.getParameter (pid::demoVar)) pr->setValueNotifyingHost (pr->convertTo0to1 ((float) demoBox.getSelectedItemIndex())); };

    for (auto* b : { &retryBtn, &nextBtn, &revealBtn, &langBtn, &saveSlotBtn, &hintBtn }) addAndMakeVisible (*b);
    addAndMakeVisible (zoom);
    addAndMakeVisible (levelBox);
    levelBox.onChange = [this] { proc.setLevel (levelBox.getSelectedItemIndex()); repaint(); };
    hintBtn.onClick = [this] { hintLevel = (hintLevel + 1) % 3; refreshTexts(); };
    retryBtn.onClick = [this] { proc.retryMission(); selectBand (0); resized(); repaint(); };
    nextBtn.onClick  = [this] { proc.setMission (proc.getMissionIndex() + 1); refreshMissionBox(); selectBand (0); selectDyn (0); resized(); repaint(); };
    revealBtn.setClickingTogglesState (true);
    revealBtn.onClick = [this] { proc.setRevealed (revealBtn.getToggleState()); };
    langBtn.onClick = [this] { proc.setJapanese (! proc.isJapanese()); refreshTexts(); };
    saveSlotBtn.onClick = [this] { proc.saveSlot(); repaint(); };

    addChildComponent (methodPanel);
    for (int i = 0; i < 3; ++i)
    {
        auto& b = methodBtns[(size_t) i];
        b.onClick = [this, i] { proc.chooseMethod (i); selectBand (0); selectDyn (0); resized(); repaint(); };
        addChildComponent (b);
    }

    const char* monNames[4] = { "Clean", "Dirty", "Processed", "Delta" };
    for (int i = 0; i < 4; ++i)
    {
        auto& b = monBtns[(size_t) i];
        b.setButtonText (monNames[i]);
        b.onClick = [this, i] { if (auto* pr = proc.apvts.getParameter (pid::monitor)) pr->setValueNotifyingHost (pr->convertTo0to1 ((float) i)); };
        addAndMakeVisible (b);
    }

    auto setupKnob = [this] (juce::Slider& s)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 18);
        addChildComponent (s);
    };
    for (auto* s : { &hpfFreq, &lpfFreq, &bFreq, &bGain, &bQ }) setupKnob (*s);
    setupKnob (outGain); outGain.setVisible (true);
    for (auto* t : { &hpfOn, &lpfOn, &bandOn }) addChildComponent (*t);
    for (auto* c : { &hpfSlope, &lpfSlope }) { c->addItemList ({ "6 dB/oct", "12 dB/oct", "24 dB/oct", "48 dB/oct" }, 1); addChildComponent (*c); }
    hpfOnAtt    = std::make_unique<BA> (proc.apvts, pid::hpfOn, hpfOn);
    lpfOnAtt    = std::make_unique<BA> (proc.apvts, pid::lpfOn, lpfOn);
    hpfFreqAtt  = std::make_unique<SA> (proc.apvts, pid::hpfFreq, hpfFreq);
    lpfFreqAtt  = std::make_unique<SA> (proc.apvts, pid::lpfFreq, lpfFreq);
    hpfSlopeAtt = std::make_unique<CA> (proc.apvts, pid::hpfSlope, hpfSlope);
    lpfSlopeAtt = std::make_unique<CA> (proc.apvts, pid::lpfSlope, lpfSlope);
    outAtt      = std::make_unique<SA> (proc.apvts, pid::outGain, outGain);

    addChildComponent (dynOn);
    dynType.addItemList ({ "Bell", "High Shelf" }, 1); addChildComponent (dynType);
    for (int k = 0; k < cl::kNumDyn; ++k)
    {
        auto& bt = dynBtns[(size_t) k];
        bt.setButtonText ("D" + juce::String (k + 1));
        bt.setRadioGroupId (78); bt.setClickingTogglesState (true);
        bt.onClick = [this, k] { selectDyn (k); };
        addChildComponent (bt);
    }
    for (auto& k : dynKnobs)
    {
        k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 58, 16);
        addChildComponent (k);
    }
    for (auto& l : dynLabels)
    {
        l.setColour (juce::Label::textColourId, kMuted); l.setFont (uiFont (10.5f, true));
        l.setJustificationType (juce::Justification::centred);
        addChildComponent (l);
    }
    for (int g = 0; g < 5; ++g)
    {
        tabBtns[(size_t) g].onClick = [this, g] { toolTab = g; resized(); repaint(); };
        addChildComponent (tabBtns[(size_t) g]);
    }
    addChildComponent (gateOn);
    if (cl::kDynamicEdition)
    {
    gateOnAtt = std::make_unique<BA> (proc.apvts, "gOn", gateOn);
        static const char* ids[6] { "gThr", "gRange", "gRatio", "gAtk", "gHold", "gRel" };
        for (int i = 0; i < 6; ++i)
        {
            auto& k = gateKnobs[(size_t) i];
            k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 58, 16);
            addChildComponent (k);
            gateAtts[(size_t) i] = std::make_unique<SA> (proc.apvts, ids[i], k);
            auto& l = gateLabels[(size_t) i];
            l.setColour (juce::Label::textColourId, kMuted); l.setFont (uiFont (10.5f, true));
            l.setJustificationType (juce::Justification::centred);
            addChildComponent (l);
        }
    }
    addChildComponent (resoOn);
    if (cl::kDynamicEdition)
    {
        resoOnAtt = std::make_unique<BA> (proc.apvts, "rOn", resoOn);
        static const char* ids[7] { "rDepth", "rThr", "rRange", "rLo", "rHi", "rAtk", "rRel" };
        for (int i = 0; i < 7; ++i)
        {
            auto& k = resoKnobs[(size_t) i];
            k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 58, 16);
            addChildComponent (k);
            resoAtts[(size_t) i] = std::make_unique<SA> (proc.apvts, ids[i], k);
            auto& l = resoLabels[(size_t) i];
            l.setColour (juce::Label::textColourId, kMuted); l.setFont (uiFont (10.5f, true));
            l.setJustificationType (juce::Justification::centred);
            addChildComponent (l);
        }
    }

    for (int b = 0; b < cl::kNumBands; ++b)
    {
        auto& bt = bandBtns[(size_t) b];
        bt.setButtonText (juce::String (b + 1));
        bt.setRadioGroupId (77);
        bt.setClickingTogglesState (true);
        bt.onClick = [this, b] { selectBand (b); };
        addChildComponent (bt);
    }
    for (auto* l : { &lFreq, &lGain, &lQ, &lOut, &lHpfF, &lLpfF })
    {
        l->setColour (juce::Label::textColourId, kMuted);
        l->setFont (uiFont (11.0f, true));
        l->setJustificationType (juce::Justification::centred);
        addChildComponent (*l);
    }
    lOut.setVisible (true);

    refreshMissionBox();
    selectBand (0);
    selectDyn (0);
    refreshTexts();
    startTimerHz (30);
}

CleanupView::~CleanupView() { stopTimer(); }

bool CleanupView::needsMethodChoice() const
{
    const auto& m = proc.mission();
    return m.method != cl::MethodQ::None && ! cl::isMulti (m.method) && proc.getMethodChoice() < 0;
}

juce::String CleanupView::toolSignature() const
{
    const auto t = proc.getTools();
    return juce::String (proc.getMissionIndex()) + "/" + juce::String (proc.getMethodChoice()) + "/" + juce::String ((int) t.hpf) + juce::String ((int) t.lpf)
           + "/" + juce::String (t.nBands) + "/" + juce::String (t.nDyn) + juce::String ((int) t.reso) + juce::String ((int) t.gate) + "/" + juce::String (t.lockedSlope) + "/" + juce::String (t.lockedQ) + (ja() ? "ja" : "en");
}

void CleanupView::refreshMissionBox()
{
    missionBox.clear (juce::dontSendNotification);
    const auto& ms = cl::missions();
    char lastGroup = 0;
    for (int i = 0; i < (int) ms.size(); ++i)
    {
        const char grp = ms[(size_t) i].code[0];
        if (grp != lastGroup)
        {
           #if CL_DYNAMIC
            static const char* hj[10] = { "", "1. 強い時だけ出る汚れ（ダイナミックEQ）", "2. 隙間のノイズ（ゲート）", "3. 動く共鳴（レゾナンスサプレッサー）", "", "", "", "", "", "9. 自由練習" };
            static const char* he[10] = { "", "1. Problems on loud moments (dynamic EQ)", "2. Noise in the gaps (gate)", "3. Moving resonances (suppressor)", "", "", "", "", "", "9. Free practice" };
           #else
            static const char* hj[10] = { "0. メーターで見つける", "1. 道具を1つに限定", "2. 量で方法を選ぶ", "", "", "", "", "", "", "9. 自由練習" };
            static const char* he[10] = { "0. Find it on the meters", "1. One tool only", "2. Choose the method", "", "", "", "", "", "", "9. Free practice" };
           #endif
            const int gi = juce::jlimit (0, 9, grp - '0');
            missionBox.addSectionHeading (tr (hj[gi], he[gi]));
            lastGroup = grp;
        }
        missionBox.addItem ((proc.isPassed (i) ? u8 ("✓ ") : juce::String ("    ")) + u8 (ms[(size_t) i].code) + "  " + tr (ms[(size_t) i].titleJa, ms[(size_t) i].titleEn), i + 1);
    }
    missionBox.setSelectedId (proc.getMissionIndex() + 1, juce::dontSendNotification);
}

void CleanupView::refreshSampleList()
{
    sampleFiles = jpk::SampleSource::listFiles();
    sampleBox.clear (juce::dontSendNotification);
    int sel = 0;
    for (int i = 0; i < sampleFiles.size(); ++i)
    {
        sampleBox.addItem (sampleFiles[i].getFileNameWithoutExtension(), i + 1);
        if (sampleFiles[i].getFileNameWithoutExtension() == proc.currentSampleName()) sel = i + 1;
    }
    if (sampleFiles.isEmpty()) sampleBox.addItem (tr ("（素材がありません）", "(no material)"), 9998), sampleBox.setItemEnabled (9998, false);
    sampleBox.addSeparator();
    sampleBox.addItem (tr ("素材フォルダを開く…", "Open material folder…"), 9999);
    if (sel > 0) sampleBox.setSelectedId (sel, juce::dontSendNotification);
    else sampleBox.setText (tr ("素材を選ぶ", "Choose material"), juce::dontSendNotification);
}

void CleanupView::selectBand (int b)
{
    const int nb = std::max (1, proc.getTools().nBands);
    selBand = juce::jlimit (0, nb - 1, b);
    bandBtns[(size_t) selBand].setToggleState (true, juce::dontSendNotification);
    rebindBandControls();
    spectrum.repaint();
}

void CleanupView::selectDyn (int k)
{
    const int nd = std::max (1, proc.getTools().nDyn);
    selDyn = juce::jlimit (0, nd - 1, k);
    dynBtns[(size_t) selDyn].setToggleState (true, juce::dontSendNotification);
    rebindDynControls();
    resized();
    spectrum.repaint();
}

void CleanupView::rebindDynControls()
{
    if (! cl::kDynamicEdition) return;   // the static edition has no dynamic bands
    dynOnAtt.reset(); dynTypeAtt.reset();
    for (auto& a : dynAtts) a.reset();
    dynOnAtt = std::make_unique<BA> (proc.apvts, dynId (selDyn, "On"), dynOn);
    dynTypeAtt = std::make_unique<CA> (proc.apvts, dynId (selDyn, "Type"), dynType);
    dynType.onChange = [this] { resized(); };
    static const char* ids[7] { "Freq", "Q", "Thr", "Range", "Ratio", "Atk", "Rel" };
    for (int i = 0; i < 7; ++i) dynAtts[(size_t) i] = std::make_unique<SA> (proc.apvts, dynId (selDyn, ids[i]), dynKnobs[(size_t) i]);
}

void CleanupView::rebindBandControls()
{
    bandOnAtt.reset(); bFreqAtt.reset(); bGainAtt.reset(); bQAtt.reset();
    bandOnAtt = std::make_unique<BA> (proc.apvts, bandId (selBand, "On"), bandOn);
    bFreqAtt  = std::make_unique<SA> (proc.apvts, bandId (selBand, "Freq"), bFreq);
    bGainAtt  = std::make_unique<SA> (proc.apvts, bandId (selBand, "Gain"), bGain);
    bQAtt     = std::make_unique<SA> (proc.apvts, bandId (selBand, "Q"), bQ);
    for (auto* k : { &bFreq, &bGain, &bQ }) k->updateText();
}

void CleanupView::refreshTexts()
{
    retryBtn.setButtonText (tr ("やり直し", "Retry"));
    levelBox.clear (juce::dontSendNotification);
    for (int l = 0; l < 3; ++l) levelBox.addItem (u8 (cl::levelName (l, ja())), l + 1);
    levelBox.setSelectedItemIndex (proc.getLevel(), juce::dontSendNotification);
    hintBtn.setButtonText (hintLevel == 0 ? tr ("ヒントを見る（1/2）", "Show hint (1/2)")
                                          : hintLevel == 1 ? tr ("もっとヒント（2/2）", "More hint (2/2)") : tr ("ヒントを閉じる", "Hide hints"));
    nextBtn.setButtonText (tr ("次へ ▶", "Next ▶"));
    revealBtn.setButtonText (tr ("答え合わせ", "Reveal"));
    langBtn.setButtonText (ja() ? "EN" : "JA");
    saveSlotBtn.setButtonText (tr ("この案を保存", "Save this answer"));
    resetIBtn.setButtonText (tr ("LUFS-I リセット", "Reset LUFS-I"));
    hpfOn.setButtonText (tr ("ローカット", "Low cut"));
    lpfOn.setButtonText (tr ("ハイカット", "High cut"));
    bandOn.setButtonText ("On");
    lFreq.setText (tr ("周波数", "Freq"), juce::dontSendNotification);
    lGain.setText (tr ("量", "Gain"), juce::dontSendNotification);
    lQ.setText ("Q", juce::dontSendNotification);
    lOut.setText (tr ("出力", "Output"), juce::dontSendNotification);
    lHpfF.setText (tr ("カット周波数", "Cutoff"), juce::dontSendNotification);
    {
        static const char* dj[7] { "周波数", "Q", "しきい値", "レンジ", "レシオ", "アタック", "リリース" };
        static const char* de[7] { "Freq", "Q", "Threshold", "Range", "Ratio", "Attack", "Release" };
        for (int i = 0; i < 7; ++i) dynLabels[(size_t) i].setText (tr (dj[i], de[i]), juce::dontSendNotification);
        static const char* gj[6] { "しきい値", "レンジ", "レシオ", "アタック", "ホールド", "リリース" };
        static const char* ge[6] { "Threshold", "Range", "Ratio", "Attack", "Hold", "Release" };
        for (int i = 0; i < 6; ++i) gateLabels[(size_t) i].setText (tr (gj[i], ge[i]), juce::dontSendNotification);
        gateOn.setButtonText ("On");
        static const char* rj[7] { "Depth（深さ）", "選択性", "最大GR", "Lo", "Hi", "アタック", "リリース" };
        static const char* re[7] { "Depth", "Selectivity", "Max GR", "Lo", "Hi", "Attack", "Release" };
        for (int i = 0; i < 7; ++i) resoLabels[(size_t) i].setText (tr (rj[i], re[i]), juce::dontSendNotification);
        resoOn.setButtonText ("On");
    }
    lLpfF.setText (tr ("カット周波数", "Cutoff"), juce::dontSendNotification);
    const auto opts = cl::methodOptions (proc.mission().method);
    for (int i = 0; i < 3; ++i) methodBtns[(size_t) i].setButtonText (tr (opts[(size_t) i].ja, opts[(size_t) i].en));
    refreshMissionBox();
    resized();
    repaint();
}

void CleanupView::timerCallback()
{
    const int mon = (int) proc.apvts.getRawParameterValue (pid::monitor)->load();
    for (int i = 0; i < 4; ++i) monBtns[(size_t) i].setToggleState (i == mon, juce::dontSendNotification);
    const int dv = (int) proc.apvts.getRawParameterValue (pid::demoVar)->load();
    if (demoBox.getSelectedItemIndex() != dv) demoBox.setSelectedItemIndex (dv, juce::dontSendNotification);
    const int src = (int) proc.apvts.getRawParameterValue (pid::source)->load();
    demoBox.setVisible (src == 1);
    sampleBox.setVisible (src == 2);
    playBtn.setVisible (src != 0);
    playBtn.setButtonText (proc.isPlaying() ? juce::String::fromUTF8 ("■") : juce::String::fromUTF8 ("▶"));
    playBtn.setTooltip (tr ("素材の再生／停止", "Play / stop the material"));
    calibBtn.setVisible (src == 0);
    {
        const float trim = proc.apvts.getRawParameterValue (pid::inTrim)->load();
        calibBtn.setButtonText (proc.isCalibrating() ? tr ("測定中…（再生して）", "Measuring… (play)")
                                                     : tr ("入力を −18dB に ", "Input to −18 dB ") + "(" + (trim >= 0 ? "+" : "") + juce::String (trim, 1) + "dB)");
    }
    if (src == 2 && (++sampleListTick % 60) == 1) refreshSampleList();
    const bool match = proc.apvts.getRawParameterValue (pid::matchLvl)->load() > 0.5f;
    matchBtn.setToggleState (match, juce::dontSendNotification);
    {
        const float gdb = proc.levelMatchGainDb();
        matchBtn.setButtonText (tr ("音量をそろえる", "Level match") + (match ? "  " + juce::String (gdb >= 0 ? "+" : "") + juce::String (gdb, 1) + "dB" : juce::String()));
    }
    if (revealBtn.getToggleState() != proc.isRevealed()) revealBtn.setToggleState (proc.isRevealed(), juce::dontSendNotification);
    if (missionBox.getSelectedId() != proc.getMissionIndex() + 1) missionBox.setSelectedId (proc.getMissionIndex() + 1, juce::dontSendNotification);
    if (proc.getMissionIndex() != lastMission || proc.getChallenge().seed != lastSeed) { lastMission = proc.getMissionIndex(); lastSeed = proc.getChallenge().seed; hintLevel = 0; refreshTexts(); }
    const auto sig = toolSignature();
    if (sig != lastToolSig) { lastToolSig = sig; refreshTexts(); }
    spectrum.repaint();
    meterPanel.update();
    repaint (resultArea);
    if (! grArea.isEmpty()) repaint (grArea);
    if (! gateGrArea.isEmpty()) repaint (gateGrArea);
    if (! resoGrArea.isEmpty()) repaint (resoGrArea);
    {
        int passed = 0;
        for (int i = 0; i < (int) cl::missions().size(); ++i) if (proc.isPassed (i)) ++passed;
        if (passed != lastPassedCount) { lastPassedCount = passed; refreshMissionBox(); }
    }
    repaint (cardArea);
}

//==============================================================================
void CleanupView::resized()
{
    auto r = getLocalBounds().reduced (12);
    headerArea = r.removeFromTop (38);
    {
        auto h = headerArea;
        h.removeFromLeft (cl::kDynamicEdition ? 388 : 262); // title
        langBtn.setBounds (h.removeFromRight (42).reduced (2, 5));
        zoom.setBounds (h.removeFromRight (64).reduced (2, 5));
        h.removeFromRight (12);
        revealBtn.setBounds (h.removeFromRight (96).reduced (2, 5));
        nextBtn.setBounds (h.removeFromRight (78).reduced (2, 5));
        retryBtn.setBounds (h.removeFromRight (86).reduced (2, 5));
        levelBox.setBounds (h.removeFromRight (96).reduced (2, 5));
        missionBox.setBounds (h.reduced (2, 5));
    }
    r.removeFromTop (4);
    cardArea = r.removeFromTop (164);
    {
        auto mon = cardArea.reduced (10, 8).removeFromRight (330);
        {   // material: source, play/stop, pattern / file / input calibration
            auto srcRow = mon.removeFromTop (30);
            sourceBox.setBounds (srcRow.removeFromLeft (88).reduced (2, 1));
            playBtn.setBounds (srcRow.removeFromLeft (40).reduced (2, 1));
            demoBox.setBounds (srcRow.reduced (2, 1));
            sampleBox.setBounds (demoBox.getBounds());
            calibBtn.setBounds (demoBox.getBounds());
        }
        mon.removeFromTop (20);
        auto row = mon.removeFromTop (32);
        const int bw = row.getWidth() / 4;
        for (auto& b : monBtns) b.setBounds (row.removeFromLeft (bw).reduced (2));
        mon.removeFromTop (10);
        auto row2 = mon.removeFromTop (32);
        matchBtn.setBounds (row2.removeFromLeft (row2.getWidth() / 2).reduced (2));
        hintBtn.setBounds (row2.reduced (2));
    }
    r.removeFromTop (6);

    auto bottom = r.removeFromBottom (250);
    meterPanel.setBounds (r.removeFromRight (318).reduced (0, 2));
    r.removeFromRight (8);
    spectrum.setBounds (r.reduced (0, 2));
    {
        auto f = meterPanel.footerArea() + meterPanel.getPosition();
        resetIBtn.setBounds (f.removeFromRight (96).reduced (1));
        f.removeFromRight (6);
        vuRefBox.setBounds (f.removeFromRight (150).reduced (1));
    }

    // method question overlay / answer slot tabs
    const auto& m = proc.mission();
    const bool ask = needsMethodChoice();
    const bool multi = cl::isMulti (m.method);
    for (auto& b : methodBtns) { b.setVisible (ask || multi); b.setClickingTogglesState (false); }
    saveSlotBtn.setVisible (multi);
    methodPanel.setVisible (ask);
    if (ask)
    {
        methodArea = spectrum.getBounds().withSizeKeepingCentre (std::min (600, spectrum.getWidth() - 40), 230);
        methodPanel.setBounds (methodArea);
        methodPanel.title = tr ("STEP 1　方法を選ぶ", "STEP 1   Choose the method");
        methodPanel.body = tr (m.hintJa, m.hintEn);
        methodPanel.repaint();
        auto a = methodArea.reduced (20, 14);
        a.removeFromTop (64);
        for (auto& b : methodBtns) { b.setBounds (a.removeFromTop (44).reduced (0, 4)); }
    }
    else if (multi)
    {
        methodArea = spectrum.getBounds().reduced (10).removeFromTop (34).removeFromLeft (460);
        auto a = methodArea;
        for (int i = 0; i < 3; ++i) { methodBtns[(size_t) i].setBounds (a.removeFromLeft (112).reduced (2)); methodBtns[(size_t) i].setToggleState (proc.getMethodChoice() == i, juce::dontSendNotification); }
        a.removeFromLeft (6);
        saveSlotBtn.setBounds (a.reduced (2));
    }
    else methodArea = {};

    bottom.removeFromTop (8);
    resultArea = bottom.removeFromRight (440);
    bottom.removeFromRight (8);
    toolsArea = bottom;
    layoutTools (toolsArea);
}

void CleanupView::layoutTools (juce::Rectangle<int> area)
{
    const auto t = proc.getTools();
    const std::initializer_list<juce::Component*> all { &hpfOn, &hpfFreq, &hpfSlope, &lHpfF, &lpfOn, &lpfFreq, &lpfSlope, &lLpfF,
                                                        &bandOn, &bFreq, &bGain, &bQ, &lFreq, &lGain, &lQ, &dynOn, &dynType };
    for (auto* c : all) c->setVisible (false);
    for (auto& b : bandBtns) b.setVisible (false);
    for (auto& b : dynBtns) b.setVisible (false);
    for (auto& k : dynKnobs) k.setVisible (false);
    for (auto& l : dynLabels) l.setVisible (false);
    for (auto& b : tabBtns) b.setVisible (false);
    for (auto& k : gateKnobs) k.setVisible (false);
    for (auto& l : gateLabels) l.setVisible (false);
    gateOn.setVisible (false);
    resoOn.setVisible (false);
    for (auto& k : resoKnobs) k.setVisible (false);
    for (auto& l : resoLabels) l.setVisible (false);
    hpfArea = lpfArea = bandArea = dynArea = grArea = gateArea = gateGrArea = resoArea = resoGrArea = {};

    auto a = area.reduced (8);
    auto outCol = a.removeFromRight (84);
    lOut.setBounds (outCol.removeFromTop (34).removeFromBottom (16));
    outGain.setBounds (outCol.removeFromTop (110));

    // groups: 0 filters, 1 bells, 2 dynamic — use tabs when they don't all fit
    const int wFilters = (t.hpf ? 210 : 0) + (t.lpf ? 210 : 0), wBells = t.nBands > 0 ? 340 : 0, wDyn = t.nDyn > 0 ? 470 : 0, wGate = t.gate ? 440 : 0, wReso = t.reso ? 560 : 0;
    std::array<bool, 5> show { wFilters > 0, wBells > 0, wDyn > 0, wGate > 0, wReso > 0 };
    if (wFilters + wBells + wDyn + wGate + wReso > a.getWidth())
    {
        auto tabs = a.removeFromTop (24);
        static const char* tj[5] { "フィルター", "ベル", "ダイナミック", "ゲート", "サプレッサー" };
        static const char* te[5] { "Filters", "Bells", "Dynamic", "Gate", "Suppressor" };
        int firstAvail = -1;
        for (int g = 0; g < 5; ++g) if (show[(size_t) g] && firstAvail < 0) firstAvail = g;
        if (! show[(size_t) juce::jlimit (0, 4, toolTab)]) toolTab = firstAvail;
        for (int g = 0; g < 5; ++g)
        {
            if (! show[(size_t) g]) continue;
            auto& b = tabBtns[(size_t) g];
            b.setButtonText (tr (tj[g], te[g]));
            b.setBounds (tabs.removeFromLeft (110).reduced (2, 1));
            b.setToggleState (toolTab == g, juce::dontSendNotification);
            b.setVisible (true);
        }
        for (int g = 0; g < 5; ++g) show[(size_t) g] = show[(size_t) g] && g == toolTab;
        a.removeFromTop (4);
    }

    auto filterPanel = [&] (juce::Rectangle<int>& dst, juce::ToggleButton& on, juce::Slider& f, juce::ComboBox& slope, juce::Label& lf, bool slopeLocked)
    {
        dst = a.removeFromLeft (200);
        a.removeFromLeft (10);
        auto c = dst.reduced (8);
        c.removeFromTop (18); // header painted
        auto row = c;
        auto left = row.removeFromLeft (92);
        on.setBounds (left.removeFromTop (26)); on.setVisible (true);
        left.removeFromTop (6);
        slope.setBounds (left.removeFromTop (26)); slope.setVisible (true); slope.setEnabled (! slopeLocked);
        lf.setBounds (row.removeFromTop (16)); lf.setVisible (true);
        f.setBounds (row.removeFromTop (std::min (112, row.getHeight()))); f.setVisible (true);
    };
    if (show[0] && t.hpf) filterPanel (hpfArea, hpfOn, hpfFreq, hpfSlope, lHpfF, t.lockedSlope >= 0);
    if (show[0] && t.lpf) filterPanel (lpfArea, lpfOn, lpfFreq, lpfSlope, lLpfF, false);

    if (show[1])
    {
        bandArea = a.removeFromLeft (std::min (a.getWidth(), 330));
        a.removeFromLeft (10);
        auto c = bandArea.reduced (8);
        c.removeFromTop (18);
        auto top = c.removeFromTop (26);
        if (t.nBands > 1)
            for (int b = 0; b < t.nBands; ++b) { bandBtns[(size_t) b].setBounds (top.removeFromLeft (30).reduced (1)); bandBtns[(size_t) b].setVisible (true); }
        bandOn.setBounds (top.removeFromRight (60)); bandOn.setVisible (true);
        c.removeFromTop (6);
        const bool showQ = t.lockedQ <= 0.0f;
        const int w = c.getWidth() / 3;
        auto labels = c.removeFromTop (16);
        lFreq.setBounds (labels.removeFromLeft (w)); lGain.setBounds (labels.removeFromLeft (w)); lQ.setBounds (labels);
        lFreq.setVisible (true); lGain.setVisible (true); lQ.setVisible (true);
        lQ.setText (showQ ? juce::String ("Q") : tr ("Q（固定）", "Q (fixed)"), juce::dontSendNotification);
        const int kh = std::min (112, c.getHeight());
        bFreq.setBounds (c.removeFromLeft (w).withHeight (kh)); bFreq.setVisible (true);
        bGain.setBounds (c.removeFromLeft (w).withHeight (kh)); bGain.setVisible (true);
        bQ.setBounds (c.withHeight (kh)); bQ.setVisible (true); bQ.setEnabled (showQ);
    }

    if (show[3])
    {
        gateArea = a.removeFromLeft (std::min (a.getWidth(), 440));
        a.removeFromLeft (10);
        auto c = gateArea.reduced (8);
        c.removeFromTop (18);
        gateGrArea = c.removeFromRight (34);
        c.removeFromRight (6);
        auto top = c.removeFromTop (26);
        gateOn.setBounds (top.removeFromRight (56)); gateOn.setVisible (true);
        c.removeFromTop (4);
        const int w = c.getWidth() / 6;
        auto labels = c.removeFromTop (16);
        const int kh = std::min (96, c.getHeight());
        for (int i = 0; i < 6; ++i)
        {
            gateLabels[(size_t) i].setBounds (labels.removeFromLeft (w)); gateLabels[(size_t) i].setVisible (true);
            gateKnobs[(size_t) i].setBounds (c.removeFromLeft (w).withHeight (kh)); gateKnobs[(size_t) i].setVisible (true);
        }
    }

    if (show[4])
    {
        resoArea = a.removeFromLeft (std::min (a.getWidth(), 560));
        a.removeFromLeft (10);
        auto c = resoArea.reduced (8);
        c.removeFromTop (18);
        resoGrArea = c.removeFromRight (34);
        c.removeFromRight (6);
        auto top = c.removeFromTop (26);
        resoOn.setBounds (top.removeFromRight (56)); resoOn.setVisible (true);
        c.removeFromTop (4);
        const int w = c.getWidth() / 7;
        auto labels = c.removeFromTop (16);
        const int kh = std::min (96, c.getHeight());
        for (int i = 0; i < 7; ++i)
        {
            resoLabels[(size_t) i].setBounds (labels.removeFromLeft (w)); resoLabels[(size_t) i].setVisible (true);
            resoKnobs[(size_t) i].setBounds (c.removeFromLeft (w).withHeight (kh)); resoKnobs[(size_t) i].setVisible (true);
        }
    }

    if (show[2])
    {
        dynArea = a.removeFromLeft (std::min (a.getWidth(), 470));
        auto c = dynArea.reduced (8);
        c.removeFromTop (18);
        grArea = c.removeFromRight (34);
        c.removeFromRight (6);
        auto top = c.removeFromTop (26);
        if (t.nDyn > 1)
            for (int k = 0; k < t.nDyn; ++k) { dynBtns[(size_t) k].setBounds (top.removeFromLeft (40).reduced (1)); dynBtns[(size_t) k].setVisible (true); }
        dynOn.setBounds (top.removeFromRight (56)); dynOn.setVisible (true);
        if (t.lockedDynType < 0) { dynType.setBounds (top.removeFromRight (120).reduced (2, 1)); dynType.setVisible (true); }
        c.removeFromTop (4);
        const bool shelf = (t.lockedDynType >= 0 ? t.lockedDynType : (int) proc.apvts.getRawParameterValue (dynId (selDyn, "Type"))->load()) == 1;
        const int n = 7;
        const int w = c.getWidth() / (shelf ? n - 1 : n);
        auto labels = c.removeFromTop (16);
        const int kh = std::min (96, c.getHeight());
        for (int i = 0; i < n; ++i)
        {
            if (shelf && i == 1) continue; // no Q for the shelf
            dynLabels[(size_t) i].setBounds (labels.removeFromLeft (w)); dynLabels[(size_t) i].setVisible (true);
            dynKnobs[(size_t) i].setBounds (c.removeFromLeft (w).withHeight (kh)); dynKnobs[(size_t) i].setVisible (true);
        }
    }
}

//==============================================================================
void CleanupView::paint (juce::Graphics& g)
{
    g.fillAll (kBg);
    auto h = headerArea;
    g.setColour (kText); g.setFont (uiFont (19.0f, true));
    g.drawText (cl::kDynamicEdition ? "DYNAMIC CLEANUP LAB" : "CLEANUP LAB", h.removeFromLeft (cl::kDynamicEdition ? 282 : 156), juce::Justification::centredLeft);
    g.setColour (kMuted); g.setFont (uiFont (10.5f));
    g.drawText ("by Johan Plus Kei", h.removeFromLeft (100), juce::Justification::centredLeft);

    paintMissionCard (g, cardArea);
    paintToolHeaders (g);
    paintResultPanel (g, resultArea);
}

void CleanupView::paintMissionCard (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (kPanel); g.fillRoundedRectangle (area.toFloat(), 6.0f);
    const auto& m = proc.mission();
    auto a = area.reduced (14, 8);
    a.removeFromRight (344);
    auto top = a.removeFromTop (24);
    g.setColour (kGold); g.setFont (uiFont (16.0f, true));
    g.drawText (u8 (m.code), top.removeFromLeft (44), juce::Justification::centredLeft);
    g.setColour (kText);
    g.drawText (tr (m.titleJa, m.titleEn), top, juce::Justification::centredLeft);
    g.setFont (uiFont (13.0f, true)); g.setColour (kText);
    g.drawText (tr ("目標：", "Goal: ") + tr (m.goalJa, m.goalEn), a.removeFromTop (20), juce::Justification::centredLeft);
    g.setFont (uiFont (12.0f, true)); g.setColour (kGold.withAlpha (0.9f));
    g.drawText (criteriaText(), a.removeFromTop (19), juce::Justification::centredLeft);
    a.removeFromTop (3);
    g.setFont (uiFont (12.0f)); g.setColour (kText.withAlpha (0.78f));
    if (! needsMethodChoice())
        g.drawFittedText (tr ("やり方：", "How: ") + tr (m.hintJa, m.hintEn), a.removeFromTop (36), juce::Justification::topLeft, 2);
    if (hintLevel > 0)
    {
        juce::String h = tr ("ヒント①　", "Hint 1   ") + cl::hintWhere (m, proc.getChallenge(), ja());
        if (hintLevel > 1) h << "\n" << tr ("ヒント②　", "Hint 2   ") << cl::hintValues (m, proc.getChallenge(), ja());
        g.setColour (juce::Colour (0xff9fd8ff)); g.setFont (uiFont (12.0f));
        g.drawFittedText (h, a, juce::Justification::topLeft, 3);
    }

    auto mon = area.reduced (10, 8).removeFromRight (330);
    mon.removeFromTop (32);
    g.setColour (kMuted); g.setFont (uiFont (11.0f, true));
    g.drawText (tr ("聴く（切り替えて比べる）", "Listen (switch to compare)"), mon.removeFromTop (18), juce::Justification::centredLeft);
}

juce::String CleanupView::criteriaText() const
{
    const auto& m = proc.mission();
    const auto l = proc.limits();
    juce::String s = tr ("合格の基準（", "Pass (") + u8 (cl::levelName (proc.getLevel(), ja())) + tr ("）：", "): ");
    if (cl::isMulti (m.method)) return s + tr ("3案すべてを保存", "save all three answers");
    switch (m.goal)
    {
        case cl::Goal::ReduceNoise: return s + tr ("ノイズを ", "reduce noise by ") + juce::String (l.target, 1) + tr ("dB 以上減らす・本体の変化 ", " dB or more, source change ≤ ") + juce::String (l.maxDamage, 1) + tr ("dB 以内", " dB");
        case cl::Goal::MatchClean:  return s + juce::String ((int) l.passScore) + tr (" 点以上", " points or more");
        case cl::Goal::GateMatch:   return s + tr ("隙間のノイズを ", "gap noise down ") + juce::String (l.target, 0) + tr ("dB 以上下げる・音の頭の変化 ", " dB+, hits ≤ ") + juce::String (l.maxDamage, 1)
                                           + tr ("dB・余韻の変化 ", " dB, tails ≤ ") + juce::String (l.passScore, 1) + tr ("dB 以内", " dB");
        case cl::Goal::ResoMatch:   return s + tr ("共鳴の残り ", "resonance left ≤ ") + juce::String ((int) l.target) + tr ("% 以内・削りすぎ ", " %, over-cut ≤ ") + juce::String (l.maxDamage, 1) + tr ("dB 以内", " dB");
        case cl::Goal::DynMatch:    return s + tr ("強い所の残り ", "loud residual ≤ ") + juce::String (l.target, 1) + tr ("dB 以内・静かな所の変化 ", " dB, quiet change ≤ ") + juce::String (l.maxDamage, 1) + tr ("dB 以内", " dB");
    }
    return s;
}

juce::String CleanupView::coachText() const
{
    const auto& m = proc.mission();
    const auto& res = proc.getResult();
    const auto l = proc.limits();
    const auto p = proc.readChainParams();
    const auto t = proc.getTools();
    const auto& it = proc.getChallenge().items[0];
    const bool adv = proc.getLevel() == 2;   // advanced: no direction hints
    if (! res.valid) return {};
    if (res.pass)
        return tr ("合格！ ", "Passed! ") + cl::explanationFor (proc.getChallenge(), m.dynType, ja());

    if (m.goal == cl::Goal::ReduceNoise)
    {
        const auto& n = res.noise;
        juce::String s;
        if (n.boostDb > 1.0f) return tr ("ブースト（上向き）になっているバンドがあります。汚れを取る時は下向き（カット）に。", "A band is boosting. To remove a problem, cut (drag it down).");
        if (n.damageDb > l.maxDamage)
        {
            s << tr ("本体を削りすぎています（", "You are cutting the source (") << fmtHz (n.damageFreq) << " -" << juce::String (n.damageDb, 1) << "dB). ";
            if (it.type == cl::DirtType::Hum) s << tr ("ノッチの Q を上げて（ホイール）細くすると、間の音を残せます。", "Raise the notch Q (wheel) to narrow it.");
            else if (t.hpf) s << tr ("カットオフを少し下げるか、スロープを急に（48dB/oct）してみて。", "Lower the cutoff a little, or use a steeper slope (48 dB/oct).");
            else if (t.lpf) s << tr ("カットオフを少し上げて（右へ）。", "Raise the cutoff a little (to the right).");
            return s;
        }
        if (n.reductionDb < l.target)
        {
            s << tr ("あと ", "") << juce::String (l.target - n.reductionDb, 1) << tr ("dB 減らしましょう。", " dB more to remove. ");
            if (it.type == cl::DirtType::Hum) s << tr ("各ノードを倍音に合わせ、量を -20dB、Q を 80 以上に。ノードの数＝倍音の数です。", "Put each node on a harmonic, -20 dB, Q 80+. One node per harmonic.");
            else if (t.hpf) s << (adv ? tr ("ローカットを調整して。", "Adjust the low cut.") : tr ("□（H）を右へ動かしてカットオフを上げて。", "Drag the H square to the right."));
            else if (t.lpf) s << (adv ? tr ("ハイカットを調整して。", "Adjust the high cut.") : tr ("□（L）を左へ動かしてカットオフを下げて。", "Drag the L square to the left."));
            return s;
        }
    }
    else if (m.goal == cl::Goal::MatchClean)
    {
        // find the user's band nearest to the problem
        if (it.type == cl::DirtType::Peak)
        {
            int best = -1; double bestOct = 99.0;
            for (int b = 0; b < cl::kNumBands; ++b)
                if (p.bOn[(size_t) b])
                {
                    const double o = std::abs (std::log2 (p.bFreq[(size_t) b] / it.freq));
                    if (o < bestOct) { bestOct = o; best = b; }
                }
            if (best < 0) return tr ("ノード1 を上にドラッグして +10dB のブーストを作り、左右に動かして汚れを探しましょう。", "Drag node 1 up to +10 dB and sweep left/right to find the problem.");
            const float gain = p.bGain[(size_t) best];
            const double dOct = std::log2 (p.bFreq[(size_t) best] / it.freq);
            if (gain > 0.5f) return tr ("ブーストで汚れが一番目立つ位置が見つかったら、そのまま下に引いてカットにします。", "When the boost makes the problem loudest, pull the node down into a cut.");
            if (std::abs (dOct) > 1.0 / 6.0)
                return adv ? tr ("周波数がずれています。", "The frequency is off.")
                           : (dOct > 0 ? tr ("周波数が少し高すぎます。左へ。", "The frequency is a bit high. Move left.") : tr ("周波数が少し低すぎます。右へ。", "The frequency is a bit low. Move right."));
            const double dDb = gain + it.gainDb;
            if (dDb > 1.5) return adv ? tr ("量が足りません。", "Not enough cut.") : tr ("もう少し深くカット（下へ）。", "Cut a little deeper (down).");
            if (dDb < -1.5) return adv ? tr ("削りすぎです。", "Too much cut.") : tr ("削りすぎ。少し浅く（上へ）。", "Too much cut. Go a little shallower (up).");
            if (t.lockedQ <= 0.0f && std::abs (std::log2 (p.bQ[(size_t) best] / it.q)) > 0.6)
                return adv ? tr ("幅（Q）が合っていません。", "The width (Q) is off.")
                           : (p.bQ[(size_t) best] > it.q ? tr ("幅が狭すぎます。ホイールで Q を下げて。", "Too narrow. Lower Q with the wheel.") : tr ("幅が広すぎます。ホイールで Q を上げて。", "Too wide. Raise Q with the wheel."));
        }
        if (res.match.overDb > res.match.residualDb) return tr ("削りすぎの帯域があります（下の青いバー）。カットを浅く、または狭く。", "Some bands are over-cut (blue bars). Make the cuts shallower or narrower.");
        return tr ("汚れが残っている帯域があります（下の赤いバー）。その周波数を探して。", "Some bands still have the problem (red bars). Look around those frequencies.");
    }
    else if (m.goal == cl::Goal::GateMatch)
    {
        const auto& gm = res.gate;
        if (proc.recentGateGrMax() < 3.0f)
            return tr ("ゲートが閉じていません（GR が 0 のまま）。しきい値を上げて、隙間で GR が深くなる位置を探しましょう。", "The gate isn't closing (GR stays at 0). Raise the threshold until GR goes deep in the gaps.");
        if (gm.hitRms > l.maxDamage)
            return adv ? tr ("音の頭が変わっています。", "The hits are changing.")
                       : tr ("音の頭が削れています。しきい値が高すぎるか、アタックが遅すぎます。しきい値を少し下げるか、アタックを速く（0.1〜1ms）。", "The hits are being cut. The threshold is too high or the attack too slow. Lower the threshold a little or use a faster attack (0.1–1 ms).");
        if (gm.tailRms > l.passScore)
            return adv ? tr ("余韻が変わっています。", "The tails are changing.")
                       : tr ("余韻が切れています。リリースやホールドを長くするか、Ratio を下げて（2〜4）ゆるく下げるエキスパンダーにしてみて。", "The decay is chopped. Lengthen release/hold, or lower the ratio (2–4) to make it a gentle expander.");
        if (gm.gapReductionDb < l.target)
            return adv ? tr ("隙間のノイズがまだ残っています。", "Noise is still left in the gaps.")
                       : tr ("隙間のノイズがまだ残っています。しきい値を少し上げるか、レンジ（下げる量）を深くしましょう。", "Noise is still left in the gaps. Raise the threshold a little or deepen the range.");
    }
    else if (m.goal == cl::Goal::ResoMatch)
    {
        const auto& q = res.reso;
        if (t.reso && proc.recentResoGrMax() < 0.5f)
            return tr ("サプレッサーが動いていません（オレンジが出ない）。On を確認して Depth を上げましょう。", "The suppressor isn't cutting (no orange). Check On and raise Depth.");
        if (q.overcutDb > l.maxDamage)
            return adv ? tr ("削りすぎです。", "Too much is cut.")
                       : tr ("本体まで削れています。Selectivity（選択性）を上げて目立つ山だけに反応させるか、Max GR や Depth を下げて。Lo/Hi で効かせる帯域を共鳴のある 1〜6kHz に絞るのも有効です。",
                            "The music is being cut too. Raise Selectivity so only prominent peaks react, or lower Max GR / Depth. Limiting Lo/Hi to the 1–6 kHz area also helps.");
        if (q.remainPct > l.target)
            return adv ? tr ("共鳴がまだ残っています。", "The resonances are still there.")
                       : (t.reso ? tr ("共鳴が残っています。Depth を上げる・Selectivity を下げる・Attack を速く（2〜5ms）・Max GR を増やす、のどれかを試して。",
                                       "Resonances remain. Try more Depth, lower Selectivity, a faster attack (2–5 ms) or more Max GR.")
                                 : tr ("共鳴が残っています。固定の道具では動く山を追いかけきれません。表で他の案と比べてみましょう。",
                                       "Resonances remain. Fixed tools can't follow moving peaks; compare with the other answers in the table."));
    }
    else if (m.goal == cl::Goal::DynMatch)
    {
        const auto& d = res.dyn;
        const int k = 0;
        if (t.nDyn > 0 && proc.recentGrMax (k) < 0.5f)
            return tr ("GR（オレンジ）が動いていません。しきい値を下げて、強く鳴った瞬間に GR が振れるようにしましょう。", "GR (orange) isn't moving. Lower the threshold so GR swings on the loud moments.");
        if (d.quietRms > l.maxDamage)
            return adv ? tr ("静かな所まで変わっています。", "The quiet moments are changing too.")
                       : tr ("静かな所でも削れています。しきい値を上げる（GR が強い所だけ動く位置へ）か、周波数と Q を汚れに合わせて。固定ベルを使っているなら量を減らして。",
                            "The quiet moments are cut too. Raise the threshold (GR should move only on the loud moments), or match freq and Q. If you use a static bell, reduce it.");
        if (d.loudRms > l.target)
            return adv ? tr ("強い所に汚れが残っています。", "The loud moments still have the problem.")
                       : tr ("強い所が残っています。しきい値を少し下げる・レンジを増やす・アタックを速くする（1〜5ms）・周波数を汚れに合わせる、のどれかを試して。",
                            "The loud moments still have it. Try a slightly lower threshold, more range, a faster attack (1–5 ms), or matching the frequency.");
    }
    return {};
}


void CleanupView::paintToolHeaders (juce::Graphics& g)
{
    g.setColour (kPanel); g.fillRoundedRectangle (toolsArea.toFloat(), 6.0f);
    g.setFont (uiFont (11.5f, true));
    auto header = [&] (juce::Rectangle<int> r, const juce::String& s)
    {
        if (r.isEmpty()) return;
        g.setColour (kLine); g.drawRoundedRectangle (r.toFloat().reduced (2), 5.0f, 1.0f);
        g.setColour (kAccent); g.drawText (s, r.reduced (10, 4).removeFromTop (16), juce::Justification::centredLeft);
    };
    const auto t = proc.getTools();
    header (hpfArea, tr ("ローカット（HPF）", "Low cut (HPF)") + (t.lockedSlope >= 0 ? tr ("　スロープ固定", "  slope fixed") : juce::String()));
    header (lpfArea, tr ("ハイカット（LPF）", "High cut (LPF)"));
    header (bandArea, t.nBands > 1 ? tr ("ベル／ノッチ　バンド ", "Bell / notch  band ") + juce::String (selBand + 1)
                                   : tr ("ベル（1つ）", "Bell (one)"));
    const bool deEss = t.lockedDynType == 1;
    header (dynArea, (deEss ? tr ("ディエッサー（シェルフ型）", "De-esser (shelf)") : tr ("ダイナミックEQ　D", "Dynamic EQ  D") + juce::String (selDyn + 1)));
    if (! grArea.isEmpty())
    {
        // gain reduction meter (0 … 24 dB, grows downwards) with the Range marker
        auto ga = grArea;
        g.setColour (kMuted); g.setFont (uiFont (9.5f, true));
        g.drawText ("GR", ga.removeFromTop (14), juce::Justification::centred);
        auto m = ga.withTrimmedBottom (2);
        g.setColour (kLine); g.fillRoundedRectangle (m.toFloat(), 3.0f);
        const float grDb = proc.getGainReduction (selDyn);
        const float range = proc.apvts.getRawParameterValue (dynId (selDyn, "Range"))->load();
        g.setColour (juce::Colours::orange);
        g.fillRect (m.toFloat().withHeight (m.getHeight() * juce::jlimit (0.0f, 1.0f, grDb / 24.0f)));
        g.setColour (kGold); g.fillRect ((float) m.getX(), m.getY() + m.getHeight() * juce::jlimit (0.0f, 1.0f, range / 24.0f) - 1.0f, (float) m.getWidth(), 2.0f);
        g.setColour (kText); g.setFont (uiFont (9.5f));
        g.drawText (juce::String (grDb, 1), m.withTrimmedTop (m.getHeight() - 14), juce::Justification::centred);
    }
    header (gateArea, tr ("ゲート／エキスパンダー", "Gate / expander"));
    if (! gateGrArea.isEmpty())
    {
        auto ga = gateGrArea;
        g.setColour (kMuted); g.setFont (uiFont (9.5f, true));
        g.drawText ("GR", ga.removeFromTop (14), juce::Justification::centred);
        auto m = ga.withTrimmedBottom (2);
        g.setColour (kLine); g.fillRoundedRectangle (m.toFloat(), 3.0f);
        const float grDb = proc.getGateReduction();
        g.setColour (juce::Colours::orange);
        g.fillRect (m.toFloat().withHeight (m.getHeight() * juce::jlimit (0.0f, 1.0f, grDb / 60.0f)));
        g.setColour (kText); g.setFont (uiFont (9.5f));
        g.drawText (juce::String (grDb, 0), m.withTrimmedTop (m.getHeight() - 14), juce::Justification::centred);
    }
    header (resoArea, tr ("レゾナンスサプレッサー", "Resonance suppressor"));
    if (! resoGrArea.isEmpty())
    {
        auto ga = resoGrArea;
        g.setColour (kMuted); g.setFont (uiFont (9.5f, true));
        g.drawText ("GR", ga.removeFromTop (14), juce::Justification::centred);
        auto m = ga.withTrimmedBottom (2);
        g.setColour (kLine); g.fillRoundedRectangle (m.toFloat(), 3.0f);
        const float grDb = proc.resoMaxGr();
        const float range = proc.apvts.getRawParameterValue ("rRange")->load();
        g.setColour (juce::Colours::orange);
        g.fillRect (m.toFloat().withHeight (m.getHeight() * juce::jlimit (0.0f, 1.0f, grDb / 24.0f)));
        g.setColour (kGold); g.fillRect ((float) m.getX(), m.getY() + m.getHeight() * juce::jlimit (0.0f, 1.0f, range / 24.0f) - 1.0f, (float) m.getWidth(), 2.0f);
        g.setColour (kText); g.setFont (uiFont (9.5f));
        g.drawText (juce::String (grDb, 1), m.withTrimmedTop (m.getHeight() - 14), juce::Justification::centred);
    }
    if (t.nBands == 0 && ! t.hpf && ! t.lpf && t.nDyn == 0 && ! t.gate && ! t.reso)
    {
        g.setColour (kMuted); g.setFont (uiFont (12.0f));
        g.drawFittedText (tr ("方法を選ぶと、使える道具がここに出ます。", "Choose a method and its tool appears here."), toolsArea.reduced (20), juce::Justification::centred, 2);
    }
}

//==============================================================================
juce::String CleanupView::revealText() const
{
    const auto p = proc.readChainParams();
    const bool isJa = ja();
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
            juce::String s = u8 (peakName (it.category, isJa)) + ": " + fmtHz (it.freq) + " +" + juce::String (it.gainDb, 1) + "dB Q" + juce::String (it.q, 1);
            if (best >= 0)
            {
                const double dOct = std::log2 (p.bFreq[(size_t) best] / it.freq);
                const double dDb = p.bGain[(size_t) best] + it.gainDb;
                const bool ok = std::abs (dOct) <= 1.0 / 6.0 && std::abs (dDb) <= 1.5;
                s << "  ->  #" << (best + 1) << " " << (dOct >= 0 ? "+" : "") << juce::String (dOct, 2) << "oct, "
                  << (dDb >= 0 ? "+" : "") << juce::String (dDb, 1) << "dB " << u8 (ok ? "✓" : "×");
            }
            else s << u8 (isJa ? "  ->  未処理" : "  ->  untreated");
            lines.add (s);
        }
        else if (it.type == cl::DirtType::Hum)
            lines.add (u8 (isJa ? "ハム " : "Hum ") + juce::String ((int) it.freq) + "Hz  x" + juce::String ((int) it.q) + u8 (isJa ? "（倍音を含む）" : " (with harmonics)"));
        else if (it.type == cl::DirtType::Rumble)
            lines.add (u8 (isJa ? "ランブル ≤ " : "Rumble ≤ ") + fmtHz (it.freq) + "  ->  " + (p.hpfOn ? tr ("ローカット ", "Low cut ") + fmtHz (p.hpfFreq) : juce::String ("-")));
        else if (it.type == cl::DirtType::MovingRes)
            lines.add (u8 (isJa ? "動く共鳴 " : "Moving resonances ") + juce::String (it.category) + "  " + fmtHz (it.freq) + "–" + fmtHz (it.freq * 3.5)
                       + " +" + juce::String (it.gainDb, 1) + "dB Q" + juce::String (it.q, 1) + "  ->  " + (p.reso.on ? tr ("サプレッサー Depth ", "Suppressor depth ") + juce::String ((int) p.reso.depth) + "%" : juce::String ("-")));
        else if (it.type == cl::DirtType::DynPeak)
            lines.add (u8 (isJa ? "強い時だけの山 " : "Dynamic peak ") + fmtHz (it.freq) + " +" + juce::String (it.gainDb, 1) + "dB Q" + juce::String (it.q, 1));
        else if (it.type == cl::DirtType::Hiss)
            lines.add (u8 (isJa ? "高域ノイズ ≥ " : "HF noise ≥ ") + fmtHz (it.freq) + "  ->  " + (p.lpfOn ? tr ("ハイカット ", "High cut ") + fmtHz (p.lpfFreq) : juce::String ("-")));
    }
    return lines.joinIntoString ("\n");
}

void CleanupView::paintResultPanel (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (kPanel); g.fillRoundedRectangle (area.toFloat(), 6.0f);
    auto r = area.reduced (14, 10);
    const auto& m = proc.mission();
    const auto& res = proc.getResult();
    const bool isJa = ja();

    // header: STEP / status
    auto head = r.removeFromTop (22);
    g.setFont (uiFont (12.5f, true)); g.setColour (kGold);
    g.drawText (tr ("判定", "Result"), head, juce::Justification::centredLeft);

    if (needsMethodChoice())
    {
        g.setColour (kMuted); g.setFont (uiFont (12.0f));
        g.drawFittedText (tr ("まず上の画面で方法を選んでください。", "First choose the method above."), r, juce::Justification::topLeft, 3);
        return;
    }

    // badge
    if (res.valid)
    {
        const juce::String badge = res.pass ? tr ("合格 ✓", "PASS ✓") : tr ("まだ", "Not yet");
        g.setColour (res.pass ? kPass : juce::Colours::orange);
        g.setFont (uiFont (14.0f, true));
        g.drawText (badge + "   " + juce::String ((int) std::round (res.score)) + tr (" 点", " pts"), head, juce::Justification::centredRight);
    }

    if (! res.valid)
    {
        g.setColour (kMuted); g.setFont (uiFont (12.5f));
        g.drawFittedText (tr ("解析中… 再生してください（", "Analysing… play audio (") + juce::String (res.analysedSeconds, 1) + " / 2.0 s)\n"
                          + tr ("DAW の素材がない時は、右上の Input を Demo に切り替えると内蔵素材で練習できます。",
                               "No material? Switch Input to Demo (top right) to practise with the built-in loop."),
                          r, juce::Justification::topLeft, 4);
        return;
    }

    auto meter = [&] (juce::Rectangle<int> row, const juce::String& label, float value, float maxV, float mark, bool higherIsBetter, const juce::String& txt)
    {
        g.setColour (kText); g.setFont (uiFont (11.5f, true));
        g.drawText (label, row.removeFromTop (16), juce::Justification::centredLeft);
        auto bar = row.removeFromTop (14).toFloat();
        g.setColour (kLine); g.fillRoundedRectangle (bar, 3.0f);
        const bool ok = higherIsBetter ? value >= mark : value <= mark;
        g.setColour (ok ? kPass : (higherIsBetter ? juce::Colours::orange : kWarn));
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, value / maxV)), 3.0f);
        const float mx = bar.getX() + bar.getWidth() * juce::jlimit (0.0f, 1.0f, mark / maxV);
        g.setColour (kGold); g.fillRect (mx - 1.0f, bar.getY() - 3.0f, 2.0f, bar.getHeight() + 6.0f);
        g.setColour (kMuted); g.setFont (uiFont (11.0f));
        g.drawText (txt, row.removeFromTop (15), juce::Justification::centredLeft);
    };

    if (m.method == cl::MethodQ::MultiAnswerReso)
    {
        const auto& slots = proc.getSlots();
        const auto opts = cl::methodOptions (m.method);
        const auto lim = proc.limits();
        g.setFont (uiFont (11.5f, true)); g.setColour (kMuted);
        auto hdr = r.removeFromTop (18);
        g.drawText (tr ("案", "Answer"), hdr.removeFromLeft (170), juce::Justification::centredLeft);
        g.drawText (tr ("共鳴の残り", "Resonance left"), hdr.removeFromLeft (110), juce::Justification::centredLeft);
        g.drawText (tr ("削りすぎ", "Over-cut"), hdr, juce::Justification::centredLeft);
        for (int i = 0; i < 3; ++i)
        {
            auto row = r.removeFromTop (20);
            const auto& sl = slots[(size_t) i];
            const bool cur = proc.getMethodChoice() == i;
            const auto& q = sl.saved ? sl.reso : res.reso;
            g.setColour (cur ? kAccent : kText); g.setFont (uiFont (12.0f, cur));
            g.drawText (tr (opts[(size_t) i].ja, opts[(size_t) i].en), row.removeFromLeft (170), juce::Justification::centredLeft);
            const bool show = sl.saved || cur;
            g.setColour (! show ? kMuted : (q.remainPct <= lim.target ? kPass : juce::Colours::orange));
            g.drawText (show ? juce::String ((int) std::round (q.remainPct)) + " %" + (sl.saved ? "" : " *") : juce::String::fromUTF8 ("—"), row.removeFromLeft (110), juce::Justification::centredLeft);
            g.setColour (! show ? kMuted : (q.overcutDb <= lim.maxDamage ? kPass : juce::Colours::orange));
            g.drawText (show ? juce::String (q.overcutDb, 2) + " dB" : juce::String::fromUTF8 ("—"), row, juce::Justification::centredLeft);
        }
        g.setColour (kMuted); g.setFont (uiFont (10.5f));
        g.drawText (tr ("* は保存前の現在値。緑＝基準内", "* = current, not saved yet. Green = within limit"), r.removeFromTop (16), juce::Justification::centredLeft);
        if (slots[0].saved && slots[1].saved && slots[2].saved)
        {
            int best = 0; float bestCost = 1.0e9f;
            for (int i = 0; i < 3; ++i)
            {
                const auto& q = slots[(size_t) i].reso;
                const float cost = q.remainPct / lim.target + q.overcutDb / lim.maxDamage;
                if (cost < bestCost) { bestCost = cost; best = i; }
            }
            g.setColour (kGold); g.setFont (uiFont (12.0f, true));
            g.drawText (tr ("両方の基準にいちばん近い案：", "Closest to both limits: ") + tr (opts[(size_t) best].ja, opts[(size_t) best].en), r.removeFromTop (18), juce::Justification::centredLeft);
            g.setColour (kMuted); g.setFont (uiFont (10.5f));
            g.drawFittedText (tr ("固定のベルは山が動くと外れ、深くすると本体を削ります。ダイナミックEQは音量には反応しても周波数は動きません。サプレッサーは、その瞬間に飛び出している所を探して削るので、動く共鳴を追いかけられます。",
                                  "Static bells miss a moving peak, and deep ones cut the music. A dynamic EQ reacts to level but its frequency is fixed. The suppressor looks for whatever sticks out at that moment, so it follows moving resonances."), r, juce::Justification::topLeft, 4);
        }
        return;
    }

    if (m.method == cl::MethodQ::MultiAnswerDyn)
    {
        const auto& slots = proc.getSlots();
        const auto opts = cl::methodOptions (m.method);
        g.setFont (uiFont (11.5f, true)); g.setColour (kMuted);
        auto hdr = r.removeFromTop (18);
        g.drawText (tr ("案", "Answer"), hdr.removeFromLeft (150), juce::Justification::centredLeft);
        g.drawText (tr ("強い所の残り", "Loud residual"), hdr.removeFromLeft (110), juce::Justification::centredLeft);
        g.drawText (tr ("静かな所の変化", "Quiet change"), hdr, juce::Justification::centredLeft);
        for (int i = 0; i < 3; ++i)
        {
            auto row = r.removeFromTop (20);
            const auto& s = slots[(size_t) i];
            const bool cur = proc.getMethodChoice() == i;
            const auto& d = s.saved ? s.dyn : res.dyn;
            g.setColour (cur ? kAccent : kText); g.setFont (uiFont (12.0f, cur));
            g.drawText (tr (opts[(size_t) i].ja, opts[(size_t) i].en), row.removeFromLeft (150), juce::Justification::centredLeft);
            const bool show = s.saved || cur;
            auto cell = [&] (float v, float lim, juce::Rectangle<int> rc)
            {
                g.setColour (! show ? kMuted : (v <= lim ? kPass : juce::Colours::orange));
                g.drawText (show ? juce::String (v, 1) + " dB" + (s.saved ? "" : " *") : juce::String::fromUTF8 ("—"), rc, juce::Justification::centredLeft);
            };
            cell (d.loudRms, proc.limits().target, row.removeFromLeft (110));
            cell (d.quietRms, proc.limits().maxDamage, row);
        }
        g.setColour (kMuted); g.setFont (uiFont (10.5f));
        g.drawText (tr ("* は保存前の現在値。緑＝基準内", "* = current, not saved yet. Green = within limit"), r.removeFromTop (16), juce::Justification::centredLeft);
        if (slots[0].saved && slots[1].saved && slots[2].saved)
        {
            int best = -1; float bestCost = 1.0e9f;
            for (int i = 0; i < 3; ++i)
            {
                const auto& d = slots[(size_t) i].dyn;
                const float cost = d.loudRms / proc.limits().target + d.quietRms / proc.limits().maxDamage;
                if (cost < bestCost) { bestCost = cost; best = i; }
            }
            g.setColour (kGold); g.setFont (uiFont (12.0f, true));
            g.drawText (tr ("両方の基準にいちばん近い案：", "Closest to both limits: ") + tr (opts[(size_t) best].ja, opts[(size_t) best].en), r.removeFromTop (18), juce::Justification::centredLeft);
            g.setColour (kMuted); g.setFont (uiFont (10.5f));
            g.drawFittedText (tr ("固定EQは「強い所」と「静かな所」を同時に満たせません。ダイナミックEQは、汚れが出た瞬間だけ下げるので両方を満たせます。",
                                  "A static EQ can't satisfy both columns at once. A dynamic EQ cuts only while the problem is there, so it can."), r, juce::Justification::topLeft, 3);
        }
        return;
    }

    if (m.method == cl::MethodQ::MultiAnswer)
    {
        const auto& slots = proc.getSlots();
        const auto opts = cl::methodOptions (m.method);
        g.setFont (uiFont (11.5f, true)); g.setColour (kMuted);
        auto hdr = r.removeFromTop (18);
        g.drawText (tr ("案", "Answer"), hdr.removeFromLeft (130), juce::Justification::centredLeft);
        g.drawText (tr ("ノイズ低減", "Reduction"), hdr.removeFromLeft (100), juce::Justification::centredLeft);
        g.drawText (tr ("本体の変化", "Change"), hdr, juce::Justification::centredLeft);
        for (int i = 0; i < 3; ++i)
        {
            auto row = r.removeFromTop (20);
            const auto& s = slots[(size_t) i];
            const bool cur = proc.getMethodChoice() == i;
            g.setColour (cur ? kAccent : kText); g.setFont (uiFont (12.0f, cur));
            g.drawText (tr (opts[(size_t) i].ja, opts[(size_t) i].en), row.removeFromLeft (130), juce::Justification::centredLeft);
            const auto& n = s.saved ? s.noise : res.noise;
            g.setColour (s.saved ? kText : kMuted);
            g.drawText ((s.saved || cur) ? "-" + juce::String (n.reductionDb, 1) + " dB" + (s.saved ? "" : " *") : juce::String ("—"), row.removeFromLeft (100), juce::Justification::centredLeft);
            g.drawText ((s.saved || cur) ? juce::String (n.damageDb, 2) + " dB" : juce::String ("—"), row, juce::Justification::centredLeft);
        }
        g.setColour (kMuted); g.setFont (uiFont (10.5f));
        g.drawText (tr ("* は保存前の現在値", "* = current, not saved yet"), r.removeFromTop (16), juce::Justification::centredLeft);
        if (slots[0].saved && slots[1].saved && slots[2].saved)
        {
            auto bestFor = [&] (float target, float maxDmg) -> int
            {
                int best = -1; float bestDmg = 1.0e9f;
                for (int i = 0; i < 3; ++i)
                {
                    const auto& n = slots[(size_t) i].noise;
                    if (n.reductionDb >= target && n.damageDb <= maxDmg && n.damageDb < bestDmg) { bestDmg = n.damageDb; best = i; }
                }
                return best;
            };
            const int light = bestFor (6.0f, 1.0f), deep = bestFor (20.0f, 1.5f);
            auto name = [&] (int i) { return i < 0 ? tr ("条件内で届いた案なし（本体を削りすぎ）", "none within the limit") : tr (opts[(size_t) i].ja, opts[(size_t) i].en); };
            g.setColour (kGold); g.setFont (uiFont (12.0f, true));
            g.drawText (tr ("軽く（-6dB・変化1.0dB以内）なら：", "Gentle (-6 dB, change ≤1.0): ") + name (light), r.removeFromTop (18), juce::Justification::centredLeft);
            g.drawText (tr ("深く（-20dB・変化1.5dB以内）なら：", "Deep (-20 dB, change ≤1.5): ") + name (deep), r.removeFromTop (18), juce::Justification::centredLeft);
            g.setColour (kMuted); g.setFont (uiFont (10.5f));
            g.drawFittedText (tr ("同じ低減量なら、本体の変化が小さい案が良い案です。", "For the same reduction, the answer that changes the source least wins."), r, juce::Justification::topLeft, 2);
        }
        return;
    }

    if (m.goal == cl::Goal::ResoMatch)
    {
        const auto& q = res.reso;
        const auto lim = proc.limits();
        meter (r.removeFromTop (48), tr ("共鳴の残り（処理前＝100%）", "Resonance left (before = 100 %)"), q.remainPct, 100.0f, lim.target, false,
               juce::String ((int) std::round (q.remainPct)) + " %   (" + tr ("処理前 +", "before +") + juce::String (q.excessDirtyDb, 2) + " dB)   " + tr ("基準 ", "limit ") + juce::String ((int) lim.target) + " %");
        r.removeFromTop (4);
        meter (r.removeFromTop (48), tr ("削りすぎ（Clean より下がった量の平均）", "Over-cut (mean drop below Clean)"), q.overcutDb, 3.0f, lim.maxDamage, false,
               juce::String (q.overcutDb, 2) + " dB   " + tr ("基準 ", "limit ") + juce::String (lim.maxDamage, 1) + " dB");
    }
    else if (m.goal == cl::Goal::GateMatch)
    {
        const auto& gm = res.gate;
        const auto lim = proc.limits();
        meter (r.removeFromTop (42), tr ("隙間のノイズ低減", "Noise drop in the gaps"), std::max (0.0f, gm.gapReductionDb), 40.0f, lim.target, true,
               "-" + juce::String (std::max (0.0f, gm.gapReductionDb), 1) + " dB   " + tr ("目標 -", "target -") + juce::String (lim.target, 0) + " dB");
        meter (r.removeFromTop (42), tr ("音の頭・本体の変化", "Change on the hits"), gm.hitRms, 6.0f, lim.maxDamage, false,
               juce::String (gm.hitRms, 2) + " dB   " + tr ("基準 ", "limit ") + juce::String (lim.maxDamage, 1) + " dB");
        meter (r.removeFromTop (42), tr ("余韻の変化", "Change on the tails"), gm.tailRms, 12.0f, lim.passScore, false,
               juce::String (gm.tailRms, 1) + " dB   " + tr ("基準 ", "limit ") + juce::String (lim.passScore, 1) + " dB");
    }
    else if (m.goal == cl::Goal::DynMatch)
    {
        const auto& d = res.dyn;
        const auto lim = proc.limits();
        meter (r.removeFromTop (48), tr ("強い瞬間の残り（汚れが出た所）", "Loud moments: problem left"), d.loudRms, 8.0f, lim.target, false,
               juce::String (d.loudRms, 1) + " dB  (" + tr ("平均 ", "mean ") + (d.loudMean >= 0 ? "+" : "") + juce::String (d.loudMean, 1) + ")   " + tr ("基準 ", "limit ") + juce::String (lim.target, 1) + " dB");
        r.removeFromTop (4);
        meter (r.removeFromTop (48), tr ("静かな所の変化（汚れがない所）", "Quiet moments: change"), d.quietRms, 4.0f, lim.maxDamage, false,
               juce::String (d.quietRms, 1) + " dB  (" + tr ("平均 ", "mean ") + (d.quietMean >= 0 ? "+" : "") + juce::String (d.quietMean, 1) + ")   " + tr ("基準 ", "limit ") + juce::String (lim.maxDamage, 1) + " dB");
    }
    else if (m.goal == cl::Goal::ReduceNoise)
    {
        const auto& n = res.noise;
        const auto lim = proc.limits();
        meter (r.removeFromTop (48), tr ("ノイズ低減", "Noise reduction"), std::max (0.0f, n.reductionDb), 30.0f, lim.target, true,
               "-" + juce::String (std::max (0.0f, n.reductionDb), 1) + " dB   " + tr ("目標 -", "target -") + juce::String (lim.target, 1) + " dB");
        r.removeFromTop (4);
        meter (r.removeFromTop (48), tr ("本体の変化（40Hz〜12.5kHz の最大）", "Change to the source (max, 40 Hz–12.5 kHz)"), n.damageDb, 6.0f, lim.maxDamage, false,
               juce::String (n.damageDb, 2) + " dB @ " + fmtHz (n.damageFreq) + "   " + tr ("許容 ", "allowed ") + juce::String (lim.maxDamage, 1) + " dB"
               + (n.boostDb > 1.0f ? tr ("   ブースト過多 +", "   boosted +") + juce::String (n.boostDb, 1) + " dB" : juce::String()));
    }
    else
    {
        const auto& s = res.match;
        auto top = r.removeFromTop (40);
        const float passScore = proc.limits().passScore;
        const juce::Colour sc = s.score >= passScore ? kPass : (s.score >= 60 ? juce::Colours::orange : kDirty);
        g.setColour (sc); g.setFont (uiFont (34.0f, true));
        g.drawText (juce::String ((int) std::round (s.score)), top.removeFromLeft (76), juce::Justification::centredLeft);
        g.setFont (uiFont (11.0f));
        g.setColour (kText); g.drawText (tr ("処理前 ", "Before ") + juce::String ((int) std::round (s.beforeScore)) + tr ("　合格 ", "   pass ") + juce::String ((int) passScore), top.removeFromTop (14), juce::Justification::left);
        g.setColour (kDirty); g.drawText (tr ("残り汚れ ", "Residual ") + juce::String (s.residualDb, 1) + " dB", top.removeFromTop (13), juce::Justification::left);
        g.setColour (kWarn);  g.drawText (tr ("削りすぎ ", "Over-cut ") + juce::String (s.overDb, 1) + " dB", top.removeFromTop (13), juce::Justification::left);

        auto bars = r.removeFromTop (40);
        const float mid = (float) bars.getCentreY();
        const float bw = (float) bars.getWidth() / cl::kNumScoreBands;
        g.setColour (kLine); g.drawHorizontalLine ((int) mid, (float) bars.getX(), (float) bars.getRight());
        for (int k = 0; k < cl::kNumScoreBands; ++k)
        {
            const float e = juce::jlimit (-12.0f, 12.0f, s.bandErr[(size_t) k]);
            const float hgt = std::abs (e) / 12.0f * (bars.getHeight() * 0.5f);
            const float x = bars.getX() + k * bw;
            if (s.dirtBand[(size_t) k] && proc.isRevealed()) { g.setColour (kGold.withAlpha (0.15f)); g.fillRect (x, (float) bars.getY(), bw, (float) bars.getHeight()); }
            g.setColour (e > 0.5f ? kDirty : (e < -1.0f ? kWarn : kMuted));
            if (e >= 0) g.fillRect (x + 1, mid - hgt, bw - 2, hgt); else g.fillRect (x + 1, mid, bw - 2, hgt);
        }
        g.setColour (kMuted); g.setFont (uiFont (9.5f));
        g.drawText (tr ("帯域ごと：上＝汚れが残る　下＝削りすぎ", "per band: up = problem left, down = over-cut"), r.removeFromTop (13), juce::Justification::centredLeft);
    }

    r.removeFromTop (4);
    // method feedback (chapter 2) or reveal
    if (m.method != cl::MethodQ::None && proc.getMethodChoice() >= 0)
    {
        const bool right = proc.getMethodChoice() == proc.correctMethod();
        const auto opts = cl::methodOptions (m.method);
        const auto ex = cl::methodExplanation (m, proc.getChallenge());
        g.setColour (right ? kPass : juce::Colours::orange); g.setFont (uiFont (11.5f, true));
        g.drawText (tr ("方法の選択：", "Method: ") + tr (opts[(size_t) proc.getMethodChoice()].ja, opts[(size_t) proc.getMethodChoice()].en)
                    + (right ? tr ("　正解 ✓", "  correct ✓")
                             : tr ("　→ 正解は ", "  -> answer: ") + tr (opts[(size_t) proc.correctMethod()].ja, opts[(size_t) proc.correctMethod()].en)),
                    r.removeFromTop (16), juce::Justification::centredLeft);
        g.setColour (kMuted); g.setFont (uiFont (10.5f));
        g.drawFittedText (tr (ex.ja, ex.en), r, juce::Justification::topLeft, 7);
    }
    else if (proc.isRevealed())
    {
        g.setColour (kGold); g.setFont (uiFont (11.0f));
        g.drawFittedText (revealText(), r, juce::Justification::topLeft, 4);
    }
    else
    {
        const auto c = coachText();
        g.setColour (res.pass ? kPass : juce::Colour (0xff9fd8ff)); g.setFont (uiFont (12.0f, ! res.pass));
        g.drawFittedText (c.isNotEmpty() ? (res.pass ? c : tr ("アドバイス：", "Tip: ") + c)
                                         : tr ("「答え合わせ」で仕込まれた汚れを表示します。「やり直し」で同じミッションの別の問題。",
                                              "Reveal shows the hidden problem. Retry gives a new problem for the same mission."),
                          r, juce::Justification::topLeft, 6);
    }
}

//==============================================================================
// MeterPanel
void MeterPanel::update()
{
    auto& mb = proc.getMeters();
    for (int s = 0; s < 3; ++s)
    {
        for (int k = 0; k < jpk::kNumMeterKinds; ++k) val[(size_t) s][(size_t) k] = mb.get (s, k);
        // peak: 1.5 s hold, then 20 dB/s fall
        const float pk = val[(size_t) s][jpk::kMPeak];
        if (pk >= peakHold[(size_t) s]) { peakHold[(size_t) s] = pk; holdTicks[(size_t) s] = 45; }
        else if (holdTicks[(size_t) s] > 0) --holdTicks[(size_t) s];
        else peakHold[(size_t) s] = std::max (pk, peakHold[(size_t) s] - 20.0f / 30.0f);
    }
    const int mon = (int) proc.apvts.getRawParameterValue (pid::monitor)->load();
    const float target = val[(size_t) juce::jlimit (0, 2, mon)][jpk::kMVu];
    needle = juce::jlimit (-22.0f, 4.0f, target); // ballistics are already in the VU model
    repaint();
}

void MeterPanel::paintVu (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (juce::Colour (0xfff1e6c8)); g.fillRoundedRectangle (area.toFloat(), 6.0f);   // warm VU face
    const auto c = juce::Point<float> ((float) area.getCentreX(), (float) area.getBottom() + 18.0f);
    const float rad = (float) area.getHeight() + 2.0f;
    auto angleFor = [] (float vu) { // −20 … +3 VU mapped on the classic non-linear (voltage) scale
        const float v = std::pow (10.0f, vu / 20.0f), v0 = std::pow (10.0f, -20.0f / 20.0f), v1 = std::pow (10.0f, 3.0f / 20.0f);
        return juce::jmap ((v - v0) / (v1 - v0), -0.85f, 0.85f); };
    g.setFont (ui::uiFont (9.5f, true));
    for (float vu : { -20.0f, -10.0f, -7.0f, -5.0f, -3.0f, -2.0f, -1.0f, 0.0f, 1.0f, 2.0f, 3.0f })
    {
        const float a = angleFor (vu);
        const auto p1 = c + juce::Point<float> (std::sin (a), -std::cos (a)) * (rad - 14.0f);
        const auto p2 = c + juce::Point<float> (std::sin (a), -std::cos (a)) * (rad - 6.0f);
        g.setColour (vu > 0.0f ? juce::Colour (0xffc0392b) : juce::Colour (0xff2b2b2b));
        g.drawLine ({ p1, p2 }, vu == 0.0f ? 2.0f : 1.2f);
        const auto pt = c + juce::Point<float> (std::sin (a), -std::cos (a)) * (rad - 24.0f);
        if (vu == -20.0f || vu == -10.0f || vu == -5.0f || vu == 0.0f || vu == 3.0f)
            g.drawText (juce::String ((int) vu), juce::Rectangle<float> (pt.x - 12, pt.y - 6, 24, 12), juce::Justification::centred);
    }
    g.setColour (juce::Colour (0xff2b2b2b)); g.setFont (ui::uiFont (13.0f, true));
    g.drawText ("VU", area.withTrimmedTop (area.getHeight() / 2).withHeight (18), juce::Justification::centred);
    const float a = angleFor (needle);
    g.setColour (juce::Colour (0xff1a1a1a));
    g.drawLine ({ c + juce::Point<float> (std::sin (a), -std::cos (a)) * 20.0f, c + juce::Point<float> (std::sin (a), -std::cos (a)) * (rad - 4.0f) }, 1.6f);
    const int mon = (int) proc.apvts.getRawParameterValue (pid::monitor)->load();
    static const char* names[4] { "Clean", "Dirty", "Processed", "Processed" };
    g.setFont (ui::uiFont (9.5f)); g.setColour (juce::Colour (0xff555555));
    g.drawText (names[juce::jlimit (0, 3, mon)], area.reduced (6, 4), juce::Justification::bottomRight);
}

void MeterPanel::paint (juce::Graphics& g)
{
    using namespace ui;
    g.setColour (kPanel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    auto r = getLocalBounds().reduced (10, 8);
    r.removeFromBottom (30); // footer controls
    const bool isJa = proc.isJapanese();
    g.setColour (kGold); g.setFont (uiFont (12.0f, true));
    g.drawText (juce::String::fromUTF8 (isJa ? "メーター" : "Meters"), r.removeFromTop (18), juce::Justification::centredLeft);

    paintVu (g, r.removeFromTop (92).reduced (20, 0));
    r.removeFromTop (6);

    const int labelW = 64, colW = (r.getWidth() - labelW) / 3;
    auto hdr = r.removeFromTop (16);
    g.setFont (uiFont (10.5f, true));
    hdr.removeFromLeft (labelW);
    const juce::Colour cols[3] { kClean, kDirty, kAccent };
    const char* colNames[3] { "Clean", "Dirty", isJa ? "処理後" : "Processed" };
    for (int s = 0; s < 3; ++s) { g.setColour (cols[s]); g.drawText (juce::String::fromUTF8 (colNames[s]), hdr.removeFromLeft (colW), juce::Justification::centred); }

    struct Row { int kind; const char* label; float lo, hi; };
    const Row rows[] { { jpk::kMPeak, "Peak", -60, 0 }, { jpk::kMRms, "RMS", -60, 0 }, { jpk::kMVu, "VU", -20, 3 },
                       { jpk::kMLufsM, "LUFS-M", -60, 0 }, { jpk::kMLufsS, "LUFS-S", -60, 0 }, { jpk::kMLufsI, "LUFS-I", -60, 0 },
                       { jpk::kMLow, "<40Hz", -80, -10 }, { jpk::kMHigh, "14kHz<", -80, -10 } };
    const int rowH = std::max (16, std::min (22, r.getHeight() / 9));
    for (const auto& row : rows)
    {
        auto line = r.removeFromTop (rowH);
        g.setColour (kText); g.setFont (uiFont (10.5f, true));
        g.drawText (row.label, line.removeFromLeft (labelW), juce::Justification::centredLeft);
        for (int s = 0; s < 3; ++s)
        {
            auto cell = line.removeFromLeft (colW).reduced (2, 2);
            const float v = row.kind == jpk::kMPeak ? peakHold[(size_t) s] : val[(size_t) s][(size_t) row.kind];
            const float frac = juce::jlimit (0.0f, 1.0f, (v - row.lo) / (row.hi - row.lo));
            g.setColour (kLine); g.fillRoundedRectangle (cell.toFloat(), 2.0f);
            g.setColour (cols[s].withAlpha (0.45f)); g.fillRoundedRectangle (cell.toFloat().withWidth (cell.getWidth() * frac), 2.0f);
            // highlight a meter that reacts to the dirt (Dirty clearly above Clean)
            if (s == 1 && ! (hideHints && hideHints()))
            {
                const float d = v - (row.kind == jpk::kMPeak ? peakHold[0] : val[0][(size_t) row.kind]);
                if (v > -150.0f && d >= 0.5f) { g.setColour (juce::Colours::orange); g.drawRoundedRectangle (cell.toFloat(), 2.0f, 1.2f); }
            }
            g.setColour (kText); g.setFont (uiFont (10.5f));
            g.drawText (v <= -150.0f ? juce::String::fromUTF8 ("—") : juce::String (v, 1), cell, juce::Justification::centred);
        }
    }
    r.removeFromTop (4);
    g.setColour (kMuted); g.setFont (uiFont (9.5f));
    g.drawFittedText (juce::String::fromUTF8 (isJa ? "オレンジ枠＝Dirty が Clean より 0.5dB 以上大きいメーター。Peak/RMS/帯域は dBFS、LUFS は K 特性。"
                                                   : "Orange frame = Dirty reads 0.5 dB+ above Clean. Peak/RMS/bands in dBFS, LUFS K-weighted."),
                      r, juce::Justification::topLeft, 3);
}
