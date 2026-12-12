#pragma once
// Cleanup Lab — mission curriculum (two editions, see CL_DYNAMIC in CleanDSP.h).
//  Cleanup Lab:          0 meters / 1 one tool / 2 choose the method / 9 free practice  (static tools)
//  Dynamic Cleanup Lab:  1 dynamic EQ / 2 gate / 3 resonance suppressor / 9 free practice
#include "CleanDSP.h"

namespace cl
{
enum class Goal { MatchClean, ReduceNoise, DynMatch, GateMatch, ResoMatch };
enum class MethodQ { None, RumbleSlope, HumMethod, PeakWidth, MultiAnswer, MeterQuizLow, MeterQuizHigh, MultiAnswerDyn, Restraint, MultiAnswerReso };
enum class DirtKind { GateKick, GateSnare, Faint, DynHarsh, DynSib, DynBoom, SubRumble, Rumble, HfNoise, Mud, Harsh, Hum, ShapedPeak, Free0, Free1, MovingRes, MovingResWide, FreeDyn };

enum ToolBits { kToolHpf = 1, kToolLpf = 2 };

struct Mission
{
    const char* code;
    const char* titleJa; const char* titleEn;
    const char* goalJa;  const char* goalEn;
    const char* hintJa;  const char* hintEn;
    int tools;          // ToolBits
    int nBands;         // bell bands available (−1 = number of hum harmonics)
    Goal goal;
    float targetDb;     // ReduceNoise: reduction to reach
    float maxDamageDb;  // ReduceNoise: allowed programme change
    float passScore;    // MatchClean: score to pass
    DirtKind dirt;
    MethodQ method;
    int nDyn = 0;       // dynamic bands available
    int dynType = -1;   // −1 free, 0 bell, 1 high shelf (de-esser)
    bool gate = false;  // gate / expander available
    bool reso = false;  // resonance suppressor available
    // ResoMatch: targetDb = allowed residual (% of the resonance left), maxDamageDb = allowed over-cut (dB)
    // GateMatch: targetDb = noise drop in the gaps, maxDamageDb = change on the hits, passScore = allowed change on the tails (dB)
};

inline const std::vector<Mission>& missions()
{
    static const std::vector<Mission> m {
#if CL_DYNAMIC
        { "1-1", "強い時だけ出る刺さり × ダイナミックEQ", "Harshness only when loud × dynamic EQ",
          "強く鳴った瞬間だけ出る 2.5〜4.5kHz の刺さりを、静かな所は変えずに取る",
          "Remove 2.5–4.5 kHz harshness that appears only on loud moments, leaving the quiet moments untouched",
          "① D の◇を刺さる周波数へ（Dirty の山が出たり消えたりする所）② Threshold を下げ、刺さる瞬間だけ GR が振れる位置に ③ Range は 6〜9dB、Attack 1〜5ms。",
          "1) Move the D diamond to the harsh spot (where the Dirty bump comes and goes)  2) lower Threshold until GR moves only on the harsh moments  3) Range 6–9 dB, Attack 1–5 ms.",
          0, 0, Goal::DynMatch, 2.5f, 0.6f, 0.0f, DirtKind::DynHarsh, MethodQ::None, 1, 0 },
        { "1-2", "サ行・シンバルの刺さり × ディエッサー", "Sibilance × de-esser",
          "6〜9kHz の刺さりを、ディエッサー（シェルフ型）で取る",
          "Remove the 6–9 kHz spikes with a (shelf) de-esser",
          "ディエッサーは「Freq より上を、Threshold を超えた時だけ下げる」道具。Freq は刺さりの少し下に。Attack は速く（1ms 前後）、Release 50〜100ms。",
          "A de-esser lowers everything above Freq, only while over Threshold. Put Freq a little below the spike. Fast attack (~1 ms), release 50–100 ms.",
          0, 0, Goal::DynMatch, 2.5f, 0.6f, 0.0f, DirtKind::DynSib, MethodQ::None, 1, 1 },
        { "1-3", "特定の音で膨らむ低音 × ダイナミックEQ", "Boomy notes × dynamic EQ",
          "特定の音でだけ膨らむ 90〜160Hz を、ほかの音は変えずに抑える",
          "Tame 90–160 Hz that swells only on certain notes, leaving the others untouched",
          "低域は波形の周期が長いので、Attack 10〜30ms・Release 100〜200ms にすると歪みにくい。Q は 2〜3。",
          "Low frequencies have long cycles: Attack 10–30 ms and Release 100–200 ms avoid distortion. Q around 2–3.",
          0, 0, Goal::DynMatch, 2.5f, 0.8f, 0.0f, DirtKind::DynBoom, MethodQ::None, 1, 0 },
        { "1-4", "固定EQとダイナミックEQを比べる", "Static vs dynamic EQ",
          "同じ刺さりを 案A ベル（固定）／案B ダイナミックEQ／案C ベル＋ダイナミック で処理し、保存して比べる",
          "Treat the same harshness with A: static bell / B: dynamic EQ / C: bell + dynamic, save each and compare",
          "固定EQは強い所に合わせると静かな所まで削れ、静かな所に合わせると強い所が残ります。表の2列を見比べて。",
          "A static cut sized for the loud moments also cuts the quiet ones; sized for the quiet ones, the loud moments stay harsh. Compare the two columns.",
          0, 0, Goal::DynMatch, 2.5f, 0.6f, 0.0f, DirtKind::DynHarsh, MethodQ::MultiAnswerDyn, 0, 0 },

        { "2-1", "キックのかぶり × ゲート", "Kick bleed × gate",
          "キックの隙間に聞こえるかぶりノイズを、ゲートで消す。アタックは削らない", "Silence the bleed heard between kick hits with a gate, without dulling the attack",
          "① しきい値を上げていき、隙間で GR が深くなり、キックの瞬間だけ 0 に戻る位置へ ② Attack は速く（0.1〜1ms）③ Hold 20〜60ms・Release 100ms 前後で余韻を残す。素材は Demo のキック単体。",
          "1) Raise the threshold until GR goes deep in the gaps and returns to 0 only on the hits  2) fast attack (0.1–1 ms)  3) hold 20–60 ms, release ~100 ms to keep the decay. Demo plays the kick alone.",
          0, 0, Goal::GateMatch, 13.0f, 1.0f, 3.0f, DirtKind::GateKick, MethodQ::None, 0, -1, true },
        { "2-2", "スネアの余韻 × エキスパンダー", "Snare tail × expander",
          "スネアの余韻を切らずに、隙間のノイズを少しだけ下げる（深く切るより自然さ優先）", "Lower the noise in the gaps a little without chopping the snare's tail (natural over deep)",
          "Ratio を 2〜4（エキスパンダー）、Range 6〜10dB でゆるく下げると、余韻は自然に残ります。Release は 100〜200ms。",
          "Use ratio 2–4 (expander) and a 6–10 dB range to lower gently; the tail stays natural. Release 100–200 ms.",
          0, 0, Goal::GateMatch, 3.0f, 1.0f, 0.7f, DirtKind::GateSnare, MethodQ::None, 0, -1, true },


        { "3-1", "動く共鳴 × レゾナンスサプレッサー", "Moving resonances × resonance suppressor",
          "音程と一緒に動く 1.5〜5kHz の共鳴を、サプレッサーで追いかけて抑える。ほかの音は削らない",
          "Tame 1.5–5 kHz resonances that move with the notes, following them with the suppressor, without cutting the rest",
          "① On にして Depth を 0 から上げる ② Selectivity（選択性）を下げるほど多くの山に反応、上げると目立つ山だけ ③ Lo/Hi で効かせる帯域を共鳴のある所（1.3〜6kHz）に絞る。オレンジの線が今削っている量です。",
          "1) Switch On and raise Depth from 0  2) lower Selectivity to react to more peaks, raise it for only the prominent ones  3) limit Lo/Hi to where the resonances are (1.3–6 kHz). The orange line shows what is being cut right now.",
          0, 0, Goal::ResoMatch, 55.0f, 0.8f, 0.0f, DirtKind::MovingRes, MethodQ::None, 0, -1, false, true },
        { "3-2", "広い帯域に散らばる共鳴", "Resonances all over the top",
          "1〜5kHz のあちこちで鳴る4つの共鳴を、サプレッサーで抑える。削りすぎに注意", "Tame four resonances scattered over 1–5 kHz without over-cutting",
          "数が多いので Depth を上げすぎると全体が暗くなります。Max GR（最大の削り量）を 6〜9dB に制限し、Release を短め（40〜80ms）に。",
          "There are many: too much Depth darkens everything. Limit Max GR to 6–9 dB and keep Release short (40–80 ms).",
          0, 0, Goal::ResoMatch, 60.0f, 0.8f, 0.0f, DirtKind::MovingResWide, MethodQ::None, 0, -1, false, true },
        { "3-3", "固定EQ・ダイナミックEQ・サプレッサーを比べる", "Static EQ vs dynamic EQ vs suppressor",
          "同じ動く共鳴を 案A ベル3つ／案B ダイナミックEQ 2つ／案C サプレッサー で処理し、保存して比べる",
          "Treat the same moving resonances with A: three static bells / B: two dynamic EQs / C: the suppressor, save each and compare",
          "動く山は、固定のベルでは追いかけられません。ダイナミックEQは動くけれど周波数は固定。どこまで差が出るか表で確かめて。",
          "Static bells can't follow a moving peak. A dynamic EQ moves in level but not in frequency. See how far apart they end up in the table.",
          0, 0, Goal::ResoMatch, 55.0f, 0.8f, 0.0f, DirtKind::MovingRes, MethodQ::MultiAnswerReso, 0, -1, false, false },

        { "9-1", "自由練習：強い時だけ出る汚れ", "Free: problems on loud moments",
          "どの道具を使ってもよい（刺さり・サ行・低音の膨らみのどれかが出ます）", "Any tool allowed (harshness, sibilance or boom)",
          "まず Dirty を聴いて、どの帯域が、どんな時に出るかを探して。", "Listen to Dirty first: which band, and when?",
          0, 2, Goal::DynMatch, 2.5f, 0.8f, 0.0f, DirtKind::FreeDyn, MethodQ::None, 2, -1, false, true },
        { "9-2", "自由練習：動く共鳴", "Free: moving resonances",
          "どの道具を使ってもよい", "Any tool allowed",
          "3章の比べっこを思い出して。", "Remember the comparison in chapter 3.",
          0, 3, Goal::ResoMatch, 60.0f, 0.9f, 0.0f, DirtKind::MovingRes, MethodQ::None, 2, -1, false, true },
#else
        { "0-1", "メーターで低域ノイズを見つける", "Find low noise with the meters",
          "耳ではほぼ聞こえない低域ノイズを、メーターの差で見つけて、ローカットで減らす",
          "Spot a nearly inaudible low noise from the meter readings, then reduce it with the low cut",
          "右のメーターで Clean と Dirty の差（Δ）を見比べます。Peak・RMS・VU・LUFS・<40Hz のどれが大きく動いた？",
          "Compare Clean and Dirty (Δ) on the meters. Which of Peak, RMS, VU, LUFS and <40 Hz moved the most?",
          kToolHpf, 0, Goal::ReduceNoise, 10.0f, 1.0f, 0.0f, DirtKind::SubRumble, MethodQ::MeterQuizLow },
        { "0-2", "メーターで高域ノイズを見つける", "Find HF noise with the meters",
          "高域ノイズでメーターの反応の違いを確かめて、ハイカットで減らす",
          "See how the meters react to HF noise, then reduce it with the high cut",
          "今度は高域。RMS と LUFS、上がり方が大きいのはどっち？ 14kHz< のメーターも見て。",
          "Now the highs. Which rises more, RMS or LUFS? Check the >14 kHz meter too.",
          kToolLpf, 0, Goal::ReduceNoise, 6.0f, 1.0f, 0.0f, DirtKind::HfNoise, MethodQ::MeterQuizHigh },
        { "1-1", "ランブル × ローカット", "Rumble × Low Cut",
          "低域のゴロゴロを、本体の低音を残したまま減らす", "Reduce the rumble while keeping the source's bass",
          "Dirty と Clean を聴き比べ、ゴロゴロの上端を探します。H の四角を左右にドラッグ。上げすぎると本体の低音が減ります。",
          "Compare Dirty and Clean to find where the rumble ends. Drag the H square left/right. Too high and the bass of the source suffers.",
          kToolHpf, 0, Goal::ReduceNoise, 10.0f, 1.0f, 0.0f, DirtKind::Rumble, MethodQ::None },
        { "1-2", "高域ノイズ × ハイカット", "HF noise × High Cut",
          "高域のサーッを、本体の空気感を残したまま減らす", "Reduce the HF noise while keeping the source's air",
          "L の四角を右端から少しずつ左へ。ノイズの下端より下げると本体の空気感が削れます。",
          "Move the L square in from the right. Going below the noise's lower edge removes the air of the source.",
          kToolLpf, 0, Goal::ReduceNoise, 6.0f, 1.0f, 0.0f, DirtKind::HfNoise, MethodQ::None },
        { "1-3", "こもり × ベル1つ", "Mud × one bell",
          "200〜400Hz のこもりを、ベル1つで元の音に戻す", "Undo the 200–400 Hz mud with one bell",
          "① ノード1 を上にドラッグして +10dB 前後に ② 左右に動かして一番こもる位置を探す ③ 下に引いてカットに反転 ④ 量と Q（ホイール）を合わせる。",
          "1) Drag node 1 up to about +10 dB  2) sweep left/right to the muddiest spot  3) pull it down into a cut  4) match the amount and Q (wheel).",
          0, 1, Goal::MatchClean, 0.0f, 0.0f, 80.0f, DirtKind::Mud, MethodQ::None },
        { "1-4", "刺さり × ベル1つ", "Harshness × one bell",
          "2〜5kHz の刺さりを、ベル1つで元の音に戻す", "Undo the 2–5 kHz harshness with one bell",
          "やり方は 1-3 と同じ。高域は耳が疲れやすいので、ブーストで探す時間は短めに。",
          "Same method as 1-3. Keep the boost-and-sweep short: high frequencies tire the ear quickly.",
          0, 1, Goal::MatchClean, 0.0f, 0.0f, 80.0f, DirtKind::Harsh, MethodQ::None },
        { "1-5", "ハム × ノッチ", "Hum × notches",
          "ハム（ブーン）を減らす。ノッチは倍音の数だけ使える", "Reduce the hum. One notch per harmonic",
          "50Hz か 60Hz かを聴き分け、基音と倍音（×2、×3…）にノードを置きます。量は −20dB 前後、Q はホイールで 80 以上に。",
          "Tell 50 Hz from 60 Hz, then place a node on the fundamental and each harmonic (×2, ×3…). About −20 dB, Q 80 or more with the wheel.",
          0, -1, Goal::ReduceNoise, 15.0f, 2.0f, 0.0f, DirtKind::Hum, MethodQ::None },

        { "2-1", "ランブルを軽く減らす", "Reduce rumble gently",
          "ランブルを 6dB 以上減らす。ただし本体の変化は 1.0dB 以内（この章は基準固定）", "Reduce the rumble by 6 dB or more, programme change within 1.0 dB (fixed limits in this chapter)",
          "まず方法を選びます。目標を満たせる、いちばん緩いスロープは？",
          "Choose the method first. Which is the gentlest slope that still meets the target?",
          kToolHpf, 0, Goal::ReduceNoise, 6.0f, 1.0f, 0.0f, DirtKind::Rumble, MethodQ::RumbleSlope },
        { "2-2", "ランブルを徹底的に取る", "Remove rumble completely",
          "ランブルを 20dB 以上減らす。本体の変化は 1.5dB 以内（この章は基準固定）", "Reduce the rumble by 20 dB or more, programme change within 1.5 dB (fixed limits in this chapter)",
          "まず方法を選びます。ノイズのすぐ上に大事な低音がある時、深く取るには？",
          "Choose the method first. Important bass sits right above the noise: how do you cut deep?",
          kToolHpf, 0, Goal::ReduceNoise, 20.0f, 1.5f, 0.0f, DirtKind::Rumble, MethodQ::RumbleSlope },
        { "2-3", "ハムの取り方を選ぶ", "Choose how to remove hum",
          "ハムを減らす（方法を先に選ぶ）", "Reduce the hum (choose the method first)",
          "まず方法を選びます。Dirty を聴いて、ブーンの中に高い成分（倍音）があるか確かめて。",
          "Choose the method first. Listen to Dirty: is there something higher (harmonics) inside the buzz?",
          0, 0, Goal::ReduceNoise, 15.0f, 2.0f, 0.0f, DirtKind::Hum, MethodQ::HumMethod },
        { "2-4", "山の形を見て Q を選ぶ", "Read the peak shape, choose the Q",
          "山を元に戻す。Q は最初に選んだ値で固定", "Undo the peak. Q is fixed to the value you choose first",
          "Dirty と Clean のスペクトルの差を見て、山が広いか狭いかを判断します。",
          "Compare the Dirty and Clean spectra and judge whether the bump is wide or narrow.",
          0, 1, Goal::MatchClean, 0.0f, 0.0f, 80.0f, DirtKind::ShapedPeak, MethodQ::PeakWidth },
        { "2-5", "ランブルを3通りで解く", "Solve rumble three ways",
          "同じランブルを 案A ローカット／案B ベル1つ／案C ベル3つ で処理し、それぞれ保存して比べる", "Treat the same rumble with A: low cut / B: one bell / C: three bells, save each and compare",
          "案ごとに「この案を保存」。3案そろうと、軽く取るなら・深く取るならどれが良いかを表示します。",
          "Press \"Save this answer\" for each. With all three saved, the table shows which suits a gentle or a deep reduction.",
          kToolHpf, 0, Goal::ReduceNoise, 6.0f, 1.0f, 0.0f, DirtKind::Rumble, MethodQ::MultiAnswer },
        { "2-6", "取るべきノイズか判断する", "Should this noise be removed?",
          "かすかな高域ノイズがある。処理するかどうかを先に決め、本体を変えない（この章は基準固定）", "There is faint HF noise. Decide first whether to treat it, and keep the source unchanged (fixed limits)",
          "まず方法を選びます。Dirty と Clean を何度か切り替えて、曲の中で本当に聞こえるか確かめて。メーターの 14kHz< も見てみましょう。",
          "Choose first. Switch Dirty/Clean a few times: can you actually hear it in the music? Check the 14 kHz< meter too.",
          kToolLpf, 0, Goal::ReduceNoise, 0.0f, 0.3f, 0.0f, DirtKind::Faint, MethodQ::Restraint },


        { "9-1", "自由練習：低域・高域", "Free: lows & highs",
          "どの道具を使ってもよい", "Any tool allowed",
          "道具の選び方は 2章 を参考に。", "Use what you learned in chapter 2.",
          kToolHpf | kToolLpf, 6, Goal::MatchClean, 0.0f, 0.0f, 75.0f, DirtKind::Free0, MethodQ::None },
        { "9-2", "自由練習：EQ", "Free: EQ",
          "どの道具を使ってもよい", "Any tool allowed",
          "山は1〜2個、ハムが混じることもあります。", "One or two peaks, sometimes hum as well.",
          kToolHpf | kToolLpf, 6, Goal::MatchClean, 0.0f, 0.0f, 75.0f, DirtKind::Free1, MethodQ::None },
#endif
    };
    return m;
}

inline bool isMulti (MethodQ q) { return q == MethodQ::MultiAnswer || q == MethodQ::MultiAnswerDyn || q == MethodQ::MultiAnswerReso; }

inline const Mission& missionAt (int i) { const auto& m = missions(); return m[(size_t) juce::jlimit (0, (int) m.size() - 1, i)]; }

//==============================================================================
// Levels: 0 beginner, 1 intermediate, 2 advanced (the numbers in the mission table are "advanced")
struct Limits { float target = 0, maxDamage = 0, passScore = 0; };

inline Limits limitsFor (const Mission& m, int level)
{
    level = juce::jlimit (0, 2, level);
    Limits l { m.targetDb, m.maxDamageDb, m.passScore };
    if (m.method == MethodQ::RumbleSlope || m.method == MethodQ::MultiAnswer || m.method == MethodQ::Restraint) return l; // the answer depends on the exact numbers
    switch (m.goal)
    {
        case Goal::ReduceNoise: { static const float t[3] { 0.6f, 0.8f, 1.0f }, d[3] { 2.0f, 1.5f, 1.0f }; l.target *= t[level]; l.maxDamage *= d[level]; break; }
        case Goal::MatchClean:  { static const float sub[3] { 15.0f, 8.0f, 0.0f }; l.passScore -= sub[level]; break; }
        case Goal::DynMatch:    { static const float t[3] { 1.6f, 1.3f, 1.0f }, d[3] { 2.5f, 1.6f, 1.0f }; l.target *= t[level]; l.maxDamage *= d[level]; break; }
        case Goal::GateMatch:   { static const float t[3] { 0.6f, 0.8f, 1.0f }, d[3] { 2.0f, 1.5f, 1.0f }; l.target *= t[level]; l.maxDamage *= d[level]; l.passScore *= d[level]; break; }
        case Goal::ResoMatch:   { static const float t[3] { 1.4f, 1.2f, 1.0f }, d[3] { 2.0f, 1.5f, 1.0f }; l.target = std::min (85.0f, l.target * t[level]); l.maxDamage *= d[level]; break; }
    }
    return l;
}

inline const char* levelName (int level, bool ja)
{
    static const char* j[3] { "初級", "中級", "上級" };
    static const char* e[3] { "Beginner", "Intermediate", "Advanced" };
    return (ja ? j : e)[juce::jlimit (0, 2, level)];
}

//==============================================================================
inline DirtSpec makeMissionDirt (int missionIdx, uint32_t seed)
{
    const auto& m = missionAt (missionIdx);
    juce::Random r ((juce::int64) seed * 2654435761LL + 12345);
    r.nextInt(); r.nextInt();
    auto logUni = [&] (float lo, float hi) { return lo * std::pow (hi / lo, r.nextFloat()); };
    DirtSpec s; s.seed = seed; s.stage = missionIdx;
    auto& it = s.items[0];
    switch (m.dirt)
    {
        case DirtKind::GateKick:  it.type = DirtType::Bleed; it.category = 0; it.freq = logUni (1500.0f, 3000.0f); it.gainDb = -30.0f + r.nextFloat() * 4.0f; break;
        case DirtKind::GateSnare: it.type = DirtType::Bleed; it.category = 2; it.freq = logUni (1500.0f, 3000.0f); it.gainDb = -32.0f + r.nextFloat() * 4.0f; break;
        case DirtKind::Faint:     it.type = DirtType::Hiss;  it.freq = logUni (15000.0f, 17000.0f); it.gainDb = -48.0f + r.nextFloat() * 4.0f; break;
        case DirtKind::DynHarsh: it.type = DirtType::DynPeak; it.category = 3; it.freq = logUni (2500.0f, 4500.0f); it.gainDb = 8.0f + r.nextFloat() * 3.0f; it.q = logUni (2.0f, 4.0f); break;
        case DirtKind::DynSib:   it.type = DirtType::DynPeak; it.category = 4; it.freq = logUni (6000.0f, 9000.0f); it.gainDb = 8.0f + r.nextFloat() * 3.0f; it.q = logUni (1.5f, 2.5f); break;
        case DirtKind::DynBoom:  it.type = DirtType::DynPeak; it.category = 5; it.freq = logUni (90.0f, 160.0f);   it.gainDb = 10.0f + r.nextFloat() * 3.0f; it.q = logUni (2.0f, 3.0f); break;
        case DirtKind::SubRumble: it.type = DirtType::Rumble; it.freq = logUni (18.0f, 24.0f); it.gainDb = -6.0f + r.nextFloat() * 3.0f; break;
        case DirtKind::Rumble:  it.type = DirtType::Rumble; it.freq = logUni (24.0f, 34.0f); it.gainDb = -12.0f + r.nextFloat() * 4.0f; break;
        case DirtKind::HfNoise: it.type = DirtType::Hiss;   it.freq = logUni (14000.0f, 17000.0f); it.gainDb = -16.0f + r.nextFloat() * 4.0f; break;
        case DirtKind::Mud:     it.type = DirtType::Peak; it.category = 0; it.freq = logUni (200.0f, 400.0f);   it.gainDb = 5.0f + r.nextFloat() * 3.0f; it.q = logUni (1.5f, 4.0f); break;
        case DirtKind::Harsh:   it.type = DirtType::Peak; it.category = 3; it.freq = logUni (2000.0f, 5000.0f); it.gainDb = 5.0f + r.nextFloat() * 3.0f; it.q = logUni (1.5f, 4.0f); break;
        case DirtKind::Hum:     it.type = DirtType::Hum; it.freq = r.nextBool() ? 50.0f : 60.0f; it.q = (float) (3 + r.nextInt (2)); it.gainDb = -14.0f + r.nextFloat() * 4.0f; break;
        case DirtKind::ShapedPeak:
        {
            const int shape = r.nextInt (3); // 0 wide, 1 medium, 2 narrow
            static const float qLo[3] { 0.8f, 2.5f, 6.0f }, qHi[3] { 1.3f, 4.0f, 10.0f };
            it.type = DirtType::Peak; it.category = r.nextInt (4);
            static const float fLo[4] { 200.0f, 500.0f, 900.0f, 2000.0f }, fHi[4] { 400.0f, 800.0f, 1500.0f, 5000.0f };
            it.freq = logUni (fLo[it.category], fHi[it.category]);
            it.q = logUni (qLo[shape], qHi[shape]);
            it.gainDb = shape == 0 ? 4.0f + r.nextFloat() * 1.5f : 6.0f + r.nextFloat() * 3.0f;
            break;
        }
        case DirtKind::MovingRes:     it.type = DirtType::MovingRes; it.freq = 1500.0f; it.category = 3; it.q = logUni (6.0f, 10.0f); it.gainDb = 9.0f + r.nextFloat() * 3.0f; break;
        case DirtKind::MovingResWide: it.type = DirtType::MovingRes; it.freq = 1100.0f * std::pow (1.3f, r.nextFloat()); it.category = 4; it.q = logUni (5.0f, 9.0f); it.gainDb = 8.0f + r.nextFloat() * 3.0f; break;
        case DirtKind::FreeDyn:
        {
            const int pick = r.nextInt (3);
            it.type = DirtType::DynPeak; it.category = 3 + pick;
            static const float lo[3] { 2500.0f, 6000.0f, 90.0f }, hi[3] { 4500.0f, 9000.0f, 160.0f };
            it.freq = logUni (lo[pick], hi[pick]); it.gainDb = 8.0f + r.nextFloat() * 3.0f; it.q = logUni (2.0f, 3.5f);
            break;
        }
        case DirtKind::Free0: s = makeChallenge (0, seed); s.stage = missionIdx; break;
        case DirtKind::Free1: s = makeChallenge (1, seed); s.stage = missionIdx; break;
    }
    return s;
}

//==============================================================================
// Method question
struct MethodOption { const char* ja; const char* en; };

inline std::array<MethodOption, 3> methodOptions (MethodQ q)
{
    switch (q)
    {
        case MethodQ::RumbleSlope: return {{ { "ローカット 12dB/oct", "Low cut 12 dB/oct" },
                                             { "ローカット 24dB/oct", "Low cut 24 dB/oct" },
                                             { "ローカット 48dB/oct", "Low cut 48 dB/oct" } }};
        case MethodQ::HumMethod:   return {{ { "ノッチを倍音の数だけ", "One notch per harmonic" },
                                             { "ノッチ1つ（基音だけ）", "One notch (fundamental only)" },
                                             { "ローカット", "Low cut" } }};
        case MethodQ::PeakWidth:   return {{ { "広い Q（1.0）", "Wide Q (1.0)" },
                                             { "中くらいの Q（3.0）", "Medium Q (3.0)" },
                                             { "狭い Q（8.0）", "Narrow Q (8.0)" } }};
        case MethodQ::MeterQuizLow:  return {{ { "LUFS が大きく上がり、<40Hz は変わらない", "LUFS rises a lot, <40 Hz unchanged" },
                                               { "Peak・RMS・VU・<40Hz が上がり、LUFS はほとんど動かない", "Peak, RMS, VU and <40 Hz rise; LUFS barely moves" },
                                               { "14kHz< だけが上がる", "Only 14 kHz< rises" } }};
        case MethodQ::MeterQuizHigh: return {{ { "RMS の方が LUFS より大きく上がる", "RMS rises more than LUFS" },
                                               { "LUFS の方が RMS より大きく上がり、14kHz< がはっきり上がる", "LUFS rises more than RMS, and 14 kHz< clearly rises" },
                                               { "<40Hz だけが上がる", "Only <40 Hz rises" } }};
        case MethodQ::Restraint: return {{ { "処理しない（このままでよい）", "Leave it (no treatment)" },
                                           { "ハイカットで取る", "Remove it with a high cut" },
                                           { "ベルで削る", "Cut it with a bell" } }};
        case MethodQ::MultiAnswerReso: return {{ { "案A ベル3つ", "A: 3 bells" },
                                                 { "案B ダイナミック", "B: Dynamic EQ" },
                                                 { "案C サプレッサー", "C: Suppressor" } }};
        case MethodQ::MultiAnswerDyn: return {{ { "案A ベル（固定）", "A: Static bell" },
                                                { "案B ダイナミックEQ", "B: Dynamic EQ" },
                                                { "案C ベル＋ダイナミック", "C: Bell + dynamic" } }};
        case MethodQ::MultiAnswer: return {{ { "案A ローカット", "A: Low cut" },
                                             { "案B ベル1つ", "B: One bell" },
                                             { "案C ベル3つ", "C: Three bells" } }};
        case MethodQ::None: default: return {{ { "", "" }, { "", "" }, { "", "" } }};
    }
}

inline int correctMethod (const Mission& m, const DirtSpec& s)
{
    switch (m.method)
    {
        case MethodQ::RumbleSlope: return m.targetDb >= 15.0f ? 2 : 1;
        case MethodQ::HumMethod:   return 0;
        case MethodQ::PeakWidth:   { const float q = s.items[0].q; return q < 2.0f ? 0 : (q < 5.0f ? 1 : 2); }
        case MethodQ::MeterQuizLow: case MethodQ::MeterQuizHigh: return 1;
        case MethodQ::Restraint: return 0;
        case MethodQ::MultiAnswer: case MethodQ::MultiAnswerDyn: case MethodQ::None: default: return -1;
    }
}

inline MethodOption methodExplanation (const Mission& m, const DirtSpec& s)
{
    switch (m.method)
    {
        case MethodQ::RumbleSlope:
            if (correctMethod (m, s) == 1)
                return { "12dB/oct では目標まで届かせるとカットオフが上がり、本体の低音まで削れます。48dB/oct でも達成できますが、急なスロープほどカットオフ付近の位相の回転とリンギングが増えます。目標を満たす、いちばん緩いスロープを選ぶのが基本です。",
                         "With 12 dB/oct the cutoff has to go so high that the bass of the source is cut. 48 dB/oct also works, but steeper slopes add phase rotation and ringing near the cutoff. Pick the gentlest slope that meets the target." };
            return { "大事な低音がノイズのすぐ上にある時、深く取れるのは急峻なスロープだけです。24dB/oct で目標まで届かせると、本体の低音を 3dB 以上削ってしまいます。",
                     "With important bass right above the noise, only a steep slope cuts deep. Reaching the target with 24 dB/oct cuts more than 3 dB of the source's bass." };
        case MethodQ::HumMethod:
            return { "ハムは基音と倍音の列です。基音だけ取っても倍音のブーンが残り、ローカットでは倍音に届かないうえ本体の低音を失います。",
                     "Hum is a fundamental plus a harmonic series. Notching only the fundamental leaves the harmonic buzz; a low cut can't reach the harmonics and removes the bass." };
        case MethodQ::PeakWidth:
            return { "Q は山の幅に合わせます。広い山を狭い Q で取ると裾が残り、狭い共鳴を広い Q で取ると周りの音まで削れます。",
                     "Match Q to the width of the bump. A narrow Q leaves the skirts of a wide bump; a wide Q on a narrow resonance cuts its neighbours too." };
        case MethodQ::Restraint:
            return { "本体より 45dB 以上小さく、15kHz より上にあるノイズは、曲の中ではほぼ聞こえません。取ろうとすると、ハイカットでもベルでも本体の空気感まで削ってしまいます。「聞こえない汚れは触らない」のも大事な判断です。",
                     "Noise 45 dB below the source and above 15 kHz is practically inaudible in the music. A high cut or a bell would dull the air as well. Leaving inaudible problems alone is a valid decision." };
        case MethodQ::MeterQuizLow:
            return { "LUFS は K 特性で約 38Hz 以下を強く減衰させるので、超低域ノイズにはほとんど反応しません。Peak・RMS・VU は重み付けがなく、物理的なエネルギーをそのまま数えます。Peak も数 dB 上がる＝聞こえない低域がヘッドルームを食っています。アナログ卓で VU だけを見ていると、聞こえない低域で針が振れて「音が大きい」と勘違いしやすいので注意。",
                     "LUFS (K-weighting) strongly attenuates below about 38 Hz, so it hardly reacts to sub-bass noise. Peak, RMS and VU are unweighted and count the physical energy. On an analog console watching only the VU, inaudible lows swing the needle and fool you into thinking the track is loud." };
        case MethodQ::MeterQuizHigh:
            return { "K 特性は約 2kHz から上を +4dB 持ち上げるので、高域ノイズは RMS より LUFS の方が大きく動きます。耳の感度に近い LUFS は高域に敏感、RMS は全帯域を平等に数える、という違いです。",
                     "K-weighting lifts everything above about 2 kHz by 4 dB, so HF noise moves LUFS more than RMS. LUFS follows the ear's sensitivity to the highs; RMS counts every band equally." };
        case MethodQ::MultiAnswer: case MethodQ::MultiAnswerDyn: case MethodQ::MultiAnswerReso: case MethodQ::None: default: return { "", "" };
    }
}

/** Tools actually usable for a mission once the method has been chosen (choice = −1: not chosen yet). */
struct ToolSet { bool hpf = false, lpf = false, gate = false, reso = false; int nBands = 0; int nDyn = 0; int lockedDynType = -1; int lockedSlope = -1; float lockedQ = 0.0f; };

inline ToolSet toolsFor (const Mission& m, const DirtSpec& s, int choice)
{
    ToolSet t;
    if (m.method != MethodQ::None && choice < 0) return t; // nothing until the method is chosen
    t.hpf = (m.tools & kToolHpf) != 0;
    t.lpf = (m.tools & kToolLpf) != 0;
    t.nBands = m.nBands >= 0 ? m.nBands : (int) s.items[0].q;
    t.nDyn = m.nDyn; t.lockedDynType = m.dynType; t.gate = m.gate; t.reso = m.reso;
    switch (m.method)
    {
        case MethodQ::RumbleSlope: { static const int sl[3] { 1, 2, 3 }; t.lockedSlope = sl[juce::jlimit (0, 2, choice)]; break; }
        case MethodQ::HumMethod:   if (choice == 0) t.nBands = (int) s.items[0].q; else if (choice == 1) t.nBands = 1; else { t.nBands = 0; t.hpf = true; } break;
        case MethodQ::PeakWidth:   { static const float q[3] { 1.0f, 3.0f, 8.0f }; t.lockedQ = q[juce::jlimit (0, 2, choice)]; break; }
        case MethodQ::Restraint: t.lpf = choice == 1; t.nBands = choice == 2 ? 1 : 0; break;
        case MethodQ::MultiAnswerReso: t.nBands = choice == 0 ? 3 : 0; t.nDyn = choice == 1 ? 2 : 0; t.lockedDynType = 0; t.reso = choice == 2; break;
        case MethodQ::MultiAnswerDyn: t.nBands = (choice == 0 || choice == 2) ? 1 : 0; t.nDyn = (choice >= 1) ? 1 : 0; t.lockedDynType = 0; break;
        case MethodQ::MultiAnswer: if (choice == 0) { t.hpf = true; t.nBands = 0; } else { t.hpf = false; t.nBands = choice == 1 ? 1 : 3; } break;
        case MethodQ::None: default: break;
    }
    return t;
}
} // namespace cl

namespace cl
{
inline juce::String fmtFreq (double f) { return f >= 1000.0 ? juce::String (f / 1000.0, 1) + "kHz" : juce::String ((int) std::round (f)) + "Hz"; }

/** Hint 2: where to look (range, not the exact answer). */
inline juce::String hintWhere (const Mission& m, const DirtSpec& s, bool ja)
{
    const auto& it = s.items[0];
    auto J = [ja] (const char* a, const char* b) { return juce::String::fromUTF8 (ja ? a : b); };
    switch (it.type)
    {
        case DirtType::Rumble:
            return J ("ゴロゴロは 40Hz より下にあります。スペクトルの左端で、Dirty（赤）が Clean（灰）より上にある範囲の右端がカットオフの目安です。",
                      "The rumble lives below 40 Hz. Where Dirty (red) sits above Clean (grey) at the far left, its right edge is roughly your cutoff.");
        case DirtType::Hiss:
            return J ("サーッは 14kHz より上。右端で Dirty が Clean より上にある範囲の左端がカットオフの目安です。",
                      "The hiss lives above 14 kHz. The left edge of the area where Dirty sits above Clean is roughly your cutoff.");
        case DirtType::Bleed:
            return J ("ノイズは音と音の「隙間」で目立ちます。Dirty で、キック（スネア）が鳴っていない所の「サー」を聴いて。GR（ゲートの下げ幅）が隙間で深く、音の瞬間に 0 になるのが理想です。",
                      "The noise shows in the gaps between hits. Listen to the hiss on Dirty when nothing is playing. Ideally GR is deep in the gaps and 0 on the hits.");
        case DirtType::Hum:
            return J ("ハムは 50Hz か 60Hz とその倍音。Dirty だけに出ている細いトゲを左から順に数えましょう。",
                      "Hum is 50 or 60 Hz plus its harmonics. Count the thin spikes that appear only on Dirty, from the left.");
        case DirtType::MovingRes:
            return J ("共鳴は 1〜8kHz のどこかで、音程が変わるたびに場所を変えます。Dirty（赤）のスペクトルで、細いトゲが出たり動いたりする所を見て。固定の位置はありません。",
                      "The resonances sit somewhere in 1–8 kHz and move whenever the note changes. Watch the thin spikes on Dirty (red) appear and move. There is no fixed spot.");
        case DirtType::Peak: case DirtType::DynPeak:
        {
            const double lo = it.freq / 1.6, hi = it.freq * 1.6;
            return (ja ? juce::String::fromUTF8 ("汚れは ") : juce::String ("The problem is between "))
                   + fmtFreq (lo) + (ja ? juce::String::fromUTF8 ("〜") : juce::String (" and ")) + fmtFreq (hi)
                   + juce::String::fromUTF8 (ja ? " の間にあります。Dirty（赤）が Clean（灰）より盛り上がっている所を探して。" : ". Look for where Dirty (red) bulges above Clean (grey).");
        }
        default: break;
    }
    juce::ignoreUnused (m);
    return {};
}

/** Hint 3: concrete values close to the answer. */
inline juce::String hintValues (const Mission& m, const DirtSpec& s, bool ja)
{
    const auto& it = s.items[0];
    juce::String r;
    switch (it.type)
    {
        case DirtType::Rumble:
            r = juce::String::fromUTF8 (ja ? "答えの目安：カットオフ " : "Answer guide: cutoff ") + fmtFreq (it.freq * 1.25)
                + juce::String::fromUTF8 (ja ? " 前後・スロープ 24〜48dB/oct" : ", slope 24–48 dB/oct");
            break;
        case DirtType::Hiss:
            r = juce::String::fromUTF8 (ja ? "答えの目安：カットオフ " : "Answer guide: cutoff ") + fmtFreq (it.freq)
                + juce::String::fromUTF8 (ja ? " 前後・スロープ 12dB/oct" : ", slope 12 dB/oct");
            break;
        case DirtType::Hum:
        {
            juce::StringArray hs;
            for (int h = 1; h <= (int) it.q; ++h) hs.add (juce::String ((int) (it.freq * h)));
            r = juce::String::fromUTF8 (ja ? "答えの目安：" : "Answer guide: ") + hs.joinIntoString (" / ") + " Hz"
                + juce::String::fromUTF8 (ja ? "、量 −20dB、Q 80〜100" : ", gain −20 dB, Q 80–100");
            break;
        }
        case DirtType::Bleed:
            r = it.category == 2 ? juce::String::fromUTF8 (ja ? "答えの目安：しきい値 −32dB 前後、Ratio 3、Range 10dB、Attack 1ms、Hold 20ms、Release 100ms（Demo は −18dB にそろえてあります）"
                                                              : "Answer guide: threshold around −32 dB, ratio 3, range 10 dB, attack 1 ms, hold 20 ms, release 100 ms (Demo is set to −18 dB)")
                                 : juce::String::fromUTF8 (ja ? "答えの目安：しきい値 −36〜−28dB、Ratio 20（ゲート）、Range 40dB、Attack 0.5ms、Hold 60ms、Release 100〜250ms（Demo は −18dB にそろえてあります）"
                                                              : "Answer guide: threshold −36 to −28 dB, ratio 20 (gate), range 40 dB, attack 0.5 ms, hold 60 ms, release 100–250 ms (Demo is set to −18 dB)");
            break;
        case DirtType::Peak:
            r = juce::String::fromUTF8 (ja ? "答えの目安：周波数 " : "Answer guide: freq ") + fmtFreq (it.freq)
                + juce::String::fromUTF8 (ja ? "、量 −" : ", gain −") + juce::String (it.gainDb, 1) + "dB, Q " + juce::String (it.q, 1);
            break;
        case DirtType::MovingRes:
            r = juce::String::fromUTF8 (ja ? "答えの目安：Depth 80〜100%、選択性 2dB、最大GR 9dB、Lo 1.3kHz・Hi 6kHz、アタック 1〜3ms、リリース 80ms"
                                           : "Answer guide: Depth 80–100 %, Selectivity 2 dB, Max GR 9 dB, Lo 1.3 kHz / Hi 6 kHz, attack 1–3 ms, release 80 ms");
            break;
        case DirtType::DynPeak:
            r = juce::String::fromUTF8 (ja ? "答えの目安：周波数 " : "Answer guide: freq ") + fmtFreq (m.dynType == 1 ? it.freq * 0.7 : it.freq)
                + (m.dynType == 1 ? juce::String() : ", Q " + juce::String (it.q, 1))
                + juce::String::fromUTF8 (ja ? "、レンジ " : ", range ") + juce::String (it.gainDb, 0) + "dB"
                + juce::String::fromUTF8 (ja ? "、しきい値は −30dB 前後から調整（強い所だけ GR が 6dB 以上振れる位置）"
                                            : ", threshold around −30 dB (GR swings 6 dB+ only on the loud moments)");
            break;
        default: break;
    }
    return r;
}

/** Explanation shown after passing (why this works). */
inline juce::String explanationFor (const DirtSpec& s, int dynType, bool ja)
{
    const auto& it = s.items[0];
    auto J = [ja] (const char* a, const char* b) { return juce::String::fromUTF8 (ja ? a : b); };
    switch (it.type)
    {
        case DirtType::Rumble: return J ("解説：ランブル（空調・振動・ハンドリングノイズ）は音程のない超低域。ローカットは「帯域ごと捨てる」道具なので、本体のいちばん低い音より下にカットオフを置きます。急なスロープほど、本体を残したまま深く取れます。",
                                         "Why: rumble (HVAC, vibration, handling) is pitchless sub-bass. A low cut throws a whole band away, so keep the cutoff below the source's lowest note. Steeper slopes cut deeper while keeping the source.");
        case DirtType::Hiss:   return J ("解説：高域ノイズ（ヒス）は全帯域に広がるので完全には取れません。ハイカットは本体の空気感とのトレードオフ。耳で「サーッ」が気にならなくなる所で止めるのが実戦的です。",
                                         "Why: hiss spreads over the whole band, so it never fully goes away. A high cut trades against the source's air; stop where the hiss stops bothering you.");
        case DirtType::Bleed:  return J ("解説：ゲートは「しきい値より小さい音を下げる」道具。音と音の隙間のかぶりやノイズを消せます。ただし急に閉じると余韻まで切れるので、Hold と Release で閉じ方を決めます。余韻を自然に残したい時は、Ratio を下げたエキスパンダー（ゆるく下げる）が向いています。",
                                         "Why: a gate turns down whatever falls below the threshold, removing bleed and noise between hits. Closing too fast chops the decay, so Hold and Release shape the close. For natural tails, an expander (lower ratio) lowers gently.");
        case DirtType::Hum:    return J ("解説：ハムは電源の周波数（50/60Hz）とその倍音の列。細く深いノッチ（Q 80 以上）を倍音ごとに置くと、間にある本体の音はほとんど残せます。",
                                         "Why: hum is the mains frequency (50/60 Hz) and its harmonic series. Narrow, deep notches (Q 80+) on each harmonic leave the music in between almost untouched.");
        case DirtType::Peak:   return J ("解説：共鳴（山）は狭い帯域の盛り上がり。ブーストして探し、同じ周波数・同じ幅（Q）・同じ量だけ削ると元に戻ります。削りすぎると音が痩せるので、量は「汚れと同じくらい」が目安です。",
                                         "Why: a resonance is a narrow bump. Find it with a boost, then cut at the same frequency, width (Q) and amount. Cutting more than the bump thins the sound.");
        case DirtType::MovingRes:
            return J ("解説：レゾナンスサプレッサーは、スペクトルを細かく分けて「周りより飛び出している所」だけを、その瞬間だけ削ります。共鳴が音程と一緒に動いても追いかけられるのが、固定EQ・ダイナミックEQとの違いです。かけすぎると楽器本来の倍音まで削って平板になるので、Depth と Max GR は控えめから。",
                      "Why: a resonance suppressor splits the spectrum finely and cuts only what sticks out above its surroundings, only at that moment. Unlike static or dynamic EQ it follows resonances that move with the notes. Too much removes the instrument's own harmonics and flattens it, so start with modest Depth and Max GR.");
        case DirtType::DynPeak:
            if (dynType == 1) return J ("解説：ディエッサーは「Freq より上を、しきい値を超えた瞬間だけ下げる」道具。サ行やシンバルの一瞬の刺さりだけを取り、普段の明るさは残します。",
                                        "Why: a de-esser lowers everything above Freq only while over the threshold, catching the moment of sibilance and leaving the normal brightness.");
            return J ("解説：ダイナミックEQは「その帯域が大きくなった瞬間だけ」削ります。固定EQだと静かな所まで削れてしまう問題も、必要な時だけ動くので音色を保てます。",
                      "Why: a dynamic EQ cuts only while its band gets loud. Where a static EQ would also dull the quiet moments, it acts only when needed.");
        default: break;
    }
    return {};
}
} // namespace cl
