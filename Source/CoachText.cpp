// Cleanup Lab — the words: pass criteria, coaching advice and the "reveal" text.
// Content, not design: edited together with Missions.h. The UI only calls these (see UI_HANDOFF.md).
#include "CoachText.h"

namespace cltext
{
juce::String criteriaText (const CleanupProcessor& proc)
{
    const bool isJa = proc.isJapanese();
    auto ja = [isJa] { return isJa; };
    auto tr = [isJa] (const char* a, const char* b) { return juce::String::fromUTF8 (isJa ? a : b); };
    juce::ignoreUnused (ja, tr);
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

juce::String coachText (const CleanupProcessor& proc)
{
    const bool isJa = proc.isJapanese();
    auto ja = [isJa] { return isJa; };
    auto tr = [isJa] (const char* a, const char* b) { return juce::String::fromUTF8 (isJa ? a : b); };
    juce::ignoreUnused (ja, tr);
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

juce::String revealText (const CleanupProcessor& proc)
{
    const bool isJa = proc.isJapanese();
    auto ja = [isJa] { return isJa; };
    auto tr = [isJa] (const char* a, const char* b) { return juce::String::fromUTF8 (isJa ? a : b); };
    juce::ignoreUnused (ja, tr);
    const auto p = proc.readChainParams();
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

} // namespace cltext
