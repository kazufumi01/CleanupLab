p = 'Source/PluginEditor.h'; s = open(p).read()
def rep(a, b):
    global s
    assert s.count(a) == 1, a[:70]
    s = s.replace(a, b, 1)
rep('''    std::array<juce::TextButton, 4> tabBtns;         // when not everything fits: Filters / Bells / Dynamic / Gate''',
    '''    std::array<juce::TextButton, 5> tabBtns;         // when not everything fits: Filters / Bells / Dynamic / Gate / Suppressor''')
rep('''    int lastPassedCount = -1;''', '''    // resonance suppressor (Dynamic Cleanup Lab)
    juce::ToggleButton resoOn;
    std::array<juce::Slider, 7> resoKnobs;          // Depth, Selectivity, Max GR, Lo, Hi, Attack, Release
    std::array<juce::Label, 7> resoLabels;
    std::unique_ptr<BA> resoOnAtt;
    std::array<std::unique_ptr<SA>, 7> resoAtts;
    juce::Rectangle<int> resoArea, resoGrArea;
    int lastPassedCount = -1;''')
rep('''    explicit CleanupEditor (CleanupProcessor& p) : ScalingEditor (p, 1180, 800, "CleanupLab") {}''',
    '''    explicit CleanupEditor (CleanupProcessor& p) : ScalingEditor (p, 1180, 800, cl::kDynamicEdition ? "DynamicCleanupLab" : "CleanupLab") {}''')
open(p, 'w').write(s)

p = 'Source/PluginEditor.cpp'; s = open(p).read()
# --- spectrum: suppressor curve, reveal label, how-to
rep('''            if (it.type == cl::DirtType::Hiss)   { fs.add (it.freq); label = u8 (isJa ? "高域ノイズ ≥" : "HF noise ≥") + fmtHz (it.freq); }''',
'''            if (it.type == cl::DirtType::Hiss)   { fs.add (it.freq); label = u8 (isJa ? "高域ノイズ ≥" : "HF noise ≥") + fmtHz (it.freq); }
            if (it.type == cl::DirtType::MovingRes) { fs.add (it.freq); fs.add (it.freq * 3.5); label = u8 (isJa ? "動く共鳴 " : "Moving resonances ") + juce::String (it.category) + u8 (isJa ? "つ  " : "  ") + fmtHz (it.freq) + "–" + fmtHz (it.freq * 3.5) + " +" + juce::String (it.gainDb, 1) + "dB"; }
            if (it.type == cl::DirtType::DynPeak) { fs.add (it.freq); label = u8 (isJa ? "強い時だけの山 " : "Dynamic peak ") + fmtHz (it.freq) + " +" + juce::String (it.gainDb, 1) + "dB"; }''')
rep('''    g.setColour (kCurve); g.strokePath (curve, juce::PathStrokeType (2.0f));
''', '''    g.setColour (kCurve); g.strokePath (curve, juce::PathStrokeType (2.0f));

    // resonance suppressor: what it is cutting right now (orange, hanging from 0 dB) and its band (dashed)
    if (t.reso)
    {
        juce::Path rp;
        const float y0 = yForEqDb (0.0);
        rp.startNewSubPath (0.0f, y0);
        for (int i = 0; i < jpk::ResonanceSuppressor::kDisp; ++i)
        {
            const float x = xForFreq (jpk::ResonanceSuppressor::displayFreq (i));
            rp.lineTo (x, juce::jlimit (y0, (float) getHeight(), yForEqDb (proc.resoDisplayGr (i))));
        }
        rp.lineTo ((float) W, y0); rp.closeSubPath();
        g.setColour (juce::Colours::orange.withAlpha (0.35f)); g.fillPath (rp);
        g.setColour (juce::Colours::orange); g.strokePath (rp, juce::PathStrokeType (1.2f));
        if (p.reso.on)
            for (float f : { p.reso.loHz, p.reso.hiHz })
            {
                const float x = xForFreq (f);
                const float dl[2] { 4.0f, 4.0f };
                g.setColour (juce::Colours::orange.withAlpha (0.6f));
                g.drawDashedLine (juce::Line<float> (x, 18.0f, x, (float) getHeight() - 20.0f), dl, 2, 1.0f);
            }
    }
''')
rep('''    if (t.nBands > 0 || t.hpf || t.lpf || t.nDyn > 0)
    {''', '''    if (t.nBands > 0 || t.hpf || t.lpf || t.nDyn > 0 || t.reso)
    {''')
rep('''        if (t.hpf || t.lpf) how << tr2 (isJa, "□ドラッグ＝カット周波数", "Drag □ = cutoff");''',
    '''        if (t.hpf || t.lpf) how << tr2 (isJa, "□ドラッグ＝カット周波数　", "Drag □ = cutoff   ");
        if (t.reso) how << tr2 (isJa, "オレンジ＝サプレッサーが今削っている量（下のつまみで調整）", "Orange = what the suppressor cuts now (knobs below)");''')

# --- constructor: gate only in the dynamic edition, suppressor controls
rep('''    addChildComponent (gateOn);
    gateOnAtt = std::make_unique<BA> (proc.apvts, "gOn", gateOn);
    {''', '''    addChildComponent (gateOn);
    if (cl::kDynamicEdition)
    {
    gateOnAtt = std::make_unique<BA> (proc.apvts, "gOn", gateOn);''')
rep('''            addChildComponent (l);
        }
    }

    for (int b = 0; b < cl::kNumBands; ++b)''', '''            addChildComponent (l);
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

    for (int b = 0; b < cl::kNumBands; ++b)''')
rep('''    for (int g = 0; g < 4; ++g)
    {
        tabBtns[(size_t) g].onClick''', '''    for (int g = 0; g < 5; ++g)
    {
        tabBtns[(size_t) g].onClick''')
rep('''void CleanupView::rebindDynControls()
{''', '''void CleanupView::rebindDynControls()
{
    if (! cl::kDynamicEdition) return;   // the static edition has no dynamic bands''')
rep('''+ "/" + juce::String (t.nBands) + "/" + juce::String (t.lockedSlope)''', '''+ "/" + juce::String (t.nBands) + "/" + juce::String (t.nDyn) + juce::String ((int) t.reso) + juce::String ((int) t.gate) + "/" + juce::String (t.lockedSlope)''')
rep('''            static const char* hj[10] = { "0. メーターで見つける", "1. 道具を1つに限定", "2. 量で方法を選ぶ", "3. 動く汚れ（ダイナミック）", "4. 隙間のノイズ（ゲート）", "", "", "", "", "9. 自由練習" };
            static const char* he[10] = { "0. Find it on the meters", "1. One tool only", "2. Choose the method", "3. Moving problems (dynamic)", "4. Noise in the gaps (gate)", "", "", "", "", "9. Free practice" };''',
'''           #if CL_DYNAMIC
            static const char* hj[10] = { "", "1. 強い時だけ出る汚れ（ダイナミックEQ）", "2. 隙間のノイズ（ゲート）", "3. 動く共鳴（レゾナンスサプレッサー）", "", "", "", "", "", "9. 自由練習" };
            static const char* he[10] = { "", "1. Problems on loud moments (dynamic EQ)", "2. Noise in the gaps (gate)", "3. Moving resonances (suppressor)", "", "", "", "", "", "9. Free practice" };
           #else
            static const char* hj[10] = { "0. メーターで見つける", "1. 道具を1つに限定", "2. 量で方法を選ぶ", "", "", "", "", "", "", "9. 自由練習" };
            static const char* he[10] = { "0. Find it on the meters", "1. One tool only", "2. Choose the method", "", "", "", "", "", "", "9. Free practice" };
           #endif''')
rep('''        gateOn.setButtonText ("On");
    }''', '''        gateOn.setButtonText ("On");
        static const char* rj[7] { "Depth（深さ）", "選択性", "最大GR", "Lo", "Hi", "アタック", "リリース" };
        static const char* re[7] { "Depth", "Selectivity", "Max GR", "Lo", "Hi", "Attack", "Release" };
        for (int i = 0; i < 7; ++i) resoLabels[(size_t) i].setText (tr (rj[i], re[i]), juce::dontSendNotification);
        resoOn.setButtonText ("On");
    }''')
rep('''    if (! gateGrArea.isEmpty()) repaint (gateGrArea);''', '''    if (! gateGrArea.isEmpty()) repaint (gateGrArea);
    if (! resoGrArea.isEmpty()) repaint (resoGrArea);''')
rep('''        h.removeFromLeft (262); // title''', '''        h.removeFromLeft (cl::kDynamicEdition ? 330 : 262); // title''')
rep('''    g.drawText ("CLEANUP LAB", h.removeFromLeft (156), juce::Justification::centredLeft);''',
    '''    g.drawText (cl::kDynamicEdition ? "DYNAMIC CLEANUP LAB" : "CLEANUP LAB", h.removeFromLeft (cl::kDynamicEdition ? 226 : 156), juce::Justification::centredLeft);''')

# --- tools layout
rep('''    gateOn.setVisible (false);
    hpfArea = lpfArea = bandArea = dynArea = grArea = gateArea = gateGrArea = {};''', '''    gateOn.setVisible (false);
    resoOn.setVisible (false);
    for (auto& k : resoKnobs) k.setVisible (false);
    for (auto& l : resoLabels) l.setVisible (false);
    hpfArea = lpfArea = bandArea = dynArea = grArea = gateArea = gateGrArea = resoArea = resoGrArea = {};''')
rep('''    const int wFilters = (t.hpf ? 210 : 0) + (t.lpf ? 210 : 0), wBells = t.nBands > 0 ? 340 : 0, wDyn = t.nDyn > 0 ? 470 : 0, wGate = t.gate ? 440 : 0;
    std::array<bool, 4> show { wFilters > 0, wBells > 0, wDyn > 0, wGate > 0 };
    if (wFilters + wBells + wDyn + wGate > a.getWidth())
    {
        auto tabs = a.removeFromTop (24);
        static const char* tj[4] { "フィルター", "ベル", "ダイナミック", "ゲート" };
        static const char* te[4] { "Filters", "Bells", "Dynamic", "Gate" };
        int firstAvail = -1;
        for (int g = 0; g < 4; ++g) if (show[(size_t) g] && firstAvail < 0) firstAvail = g;
        if (! show[(size_t) juce::jlimit (0, 3, toolTab)]) toolTab = firstAvail;
        for (int g = 0; g < 4; ++g)''', '''    const int wFilters = (t.hpf ? 210 : 0) + (t.lpf ? 210 : 0), wBells = t.nBands > 0 ? 340 : 0, wDyn = t.nDyn > 0 ? 470 : 0, wGate = t.gate ? 440 : 0, wReso = t.reso ? 560 : 0;
    std::array<bool, 5> show { wFilters > 0, wBells > 0, wDyn > 0, wGate > 0, wReso > 0 };
    if (wFilters + wBells + wDyn + wGate + wReso > a.getWidth())
    {
        auto tabs = a.removeFromTop (24);
        static const char* tj[5] { "フィルター", "ベル", "ダイナミック", "ゲート", "サプレッサー" };
        static const char* te[5] { "Filters", "Bells", "Dynamic", "Gate", "Suppressor" };
        int firstAvail = -1;
        for (int g = 0; g < 5; ++g) if (show[(size_t) g] && firstAvail < 0) firstAvail = g;
        if (! show[(size_t) juce::jlimit (0, 4, toolTab)]) toolTab = firstAvail;
        for (int g = 0; g < 5; ++g)''')
rep('''        for (int g = 0; g < 4; ++g) show[(size_t) g] = show[(size_t) g] && g == toolTab;''',
    '''        for (int g = 0; g < 5; ++g) show[(size_t) g] = show[(size_t) g] && g == toolTab;''')
rep('''    if (show[2])
    {
        dynArea = a.removeFromLeft (std::min (a.getWidth(), 470));''', '''    if (show[4])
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
        dynArea = a.removeFromLeft (std::min (a.getWidth(), 470));''')

# --- tool headers
rep('''    if (t.nBands == 0 && ! t.hpf && ! t.lpf && t.nDyn == 0 && ! t.gate)''', '''    header (resoArea, tr ("レゾナンスサプレッサー", "Resonance suppressor"));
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
    if (t.nBands == 0 && ! t.hpf && ! t.lpf && t.nDyn == 0 && ! t.gate && ! t.reso)''')

# --- criteria / coach
rep('''        case cl::Goal::DynMatch:    return s + tr ("強い所の残り ",''', '''        case cl::Goal::ResoMatch:   return s + tr ("共鳴の残り ", "resonance left ≤ ") + juce::String ((int) l.target) + tr ("% 以内・削りすぎ ", " %, over-cut ≤ ") + juce::String (l.maxDamage, 1) + tr ("dB 以内", " dB");
        case cl::Goal::DynMatch:    return s + tr ("強い所の残り ",''')
rep('''    else if (m.goal == cl::Goal::DynMatch)
    {
        const auto& d = res.dyn;
        const int k = 0;''', '''    else if (m.goal == cl::Goal::ResoMatch)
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
        const int k = 0;''')

# --- reveal
rep('''        else if (it.type == cl::DirtType::Hiss)
            lines.add (''', '''        else if (it.type == cl::DirtType::MovingRes)
            lines.add (u8 (isJa ? "動く共鳴 " : "Moving resonances ") + juce::String (it.category) + "  " + fmtHz (it.freq) + "–" + fmtHz (it.freq * 3.5)
                       + " +" + juce::String (it.gainDb, 1) + "dB Q" + juce::String (it.q, 1) + "  ->  " + (p.reso.on ? tr ("サプレッサー Depth ", "Suppressor depth ") + juce::String ((int) p.reso.depth) + "%" : juce::String ("-")));
        else if (it.type == cl::DirtType::DynPeak)
            lines.add (u8 (isJa ? "強い時だけの山 " : "Dynamic peak ") + fmtHz (it.freq) + " +" + juce::String (it.gainDb, 1) + "dB Q" + juce::String (it.q, 1));
        else if (it.type == cl::DirtType::Hiss)
            lines.add (''')

# --- result panel
rep('''    if (m.method == cl::MethodQ::MultiAnswerDyn)
    {''', '''    if (m.method == cl::MethodQ::MultiAnswerReso)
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
    {''')
rep('''    if (m.goal == cl::Goal::GateMatch)
    {
        const auto& gm = res.gate;''', '''    if (m.goal == cl::Goal::ResoMatch)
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
        const auto& gm = res.gate;''')
open(p, 'w').write(s)
print('ok')
