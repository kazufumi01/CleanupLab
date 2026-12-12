#pragma once
// Cleanup Lab — mission curriculum.
//  Group 1: one problem × one tool (tools are limited so there is only one way to do it)
//  Group 2: choose the method from how much must be removed (method question first, then execute)
//  Group 3: free practice (all tools)
#include "CleanDSP.h"

namespace cl
{
enum class Goal { MatchClean, ReduceNoise, DynMatch };
enum class MethodQ { None, RumbleSlope, HumMethod, PeakWidth, MultiAnswer, MeterQuizLow, MeterQuizHigh, MultiAnswerDyn };
enum class DirtKind { DynHarsh, DynSib, DynBoom, SubRumble, Rumble, HfNoise, Mud, Harsh, Hum, ShapedPeak, Free0, Free1 };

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
};

inline const std::vector<Mission>& missions()
{
    static const std::vector<Mission> m {
        { "0-1", "メーターで低域ノイズを見つける", "Find low noise with the meters",
          "耳ではほぼ聞こえない低域ノイズを、メーターの差で見つける → ローカットで 10dB 以上減らす（変化 1.0dB 以内）",
          "Spot a nearly inaudible low noise from the meter readings, then cut it 10 dB or more (change within 1.0 dB)",
          "右のメーターで Clean と Dirty の差（Δ）を見比べます。Peak・RMS・VU・LUFS・<40Hz のどれが大きく動いた？",
          "Compare Clean and Dirty (Δ) on the meters. Which of Peak, RMS, VU, LUFS and <40 Hz moved the most?",
          kToolHpf, 0, Goal::ReduceNoise, 10.0f, 1.0f, 0.0f, DirtKind::SubRumble, MethodQ::MeterQuizLow },
        { "0-2", "メーターで高域ノイズを見つける", "Find HF noise with the meters",
          "高域ノイズでメーターの反応の違いを確かめる → ハイカットで 6dB 以上減らす（変化 1.0dB 以内）",
          "See how the meters react to HF noise, then cut it 6 dB or more (change within 1.0 dB)",
          "今度は高域。RMS と LUFS、上がり方が大きいのはどっち？ 14kHz< のメーターも見て。",
          "Now the highs. Which rises more, RMS or LUFS? Check the >14 kHz meter too.",
          kToolLpf, 0, Goal::ReduceNoise, 6.0f, 1.0f, 0.0f, DirtKind::HfNoise, MethodQ::MeterQuizHigh },
        { "1-1", "ランブル × ローカット", "Rumble × Low Cut",
          "低域のゴロゴロを 10dB 以上減らす（本体の変化 1.0dB 以内）", "Reduce the rumble by 10 dB or more (programme change within 1.0 dB)",
          "Dirty と Clean を聴き比べ、ゴロゴロの上端を探します。H の四角を左右にドラッグ。上げすぎると本体の低音が減ります。",
          "Compare Dirty and Clean to find where the rumble ends. Drag the H square left/right. Too high and the bass of the source suffers.",
          kToolHpf, 0, Goal::ReduceNoise, 10.0f, 1.0f, 0.0f, DirtKind::Rumble, MethodQ::None },
        { "1-2", "高域ノイズ × ハイカット", "HF noise × High Cut",
          "高域のサーッを 6dB 以上減らす（本体の変化 1.0dB 以内）", "Reduce the HF noise by 6 dB or more (programme change within 1.0 dB)",
          "L の四角を右端から少しずつ左へ。ノイズの下端より下げると本体の空気感が削れます。",
          "Move the L square in from the right. Going below the noise's lower edge removes the air of the source.",
          kToolLpf, 0, Goal::ReduceNoise, 6.0f, 1.0f, 0.0f, DirtKind::HfNoise, MethodQ::None },
        { "1-3", "こもり × ベル1つ", "Mud × one bell",
          "200〜400Hz のこもりを、ベル1つで元の音に戻す（80点で合格）", "Undo the 200–400 Hz mud with one bell (pass at 80)",
          "① ノード1 を上にドラッグして +10dB 前後に ② 左右に動かして一番こもる位置を探す ③ 下に引いてカットに反転 ④ 量と Q（ホイール）を合わせる。",
          "1) Drag node 1 up to about +10 dB  2) sweep left/right to the muddiest spot  3) pull it down into a cut  4) match the amount and Q (wheel).",
          0, 1, Goal::MatchClean, 0.0f, 0.0f, 80.0f, DirtKind::Mud, MethodQ::None },
        { "1-4", "刺さり × ベル1つ", "Harshness × one bell",
          "2〜5kHz の刺さりを、ベル1つで元の音に戻す（80点で合格）", "Undo the 2–5 kHz harshness with one bell (pass at 80)",
          "やり方は 1-3 と同じ。高域は耳が疲れやすいので、ブーストで探す時間は短めに。",
          "Same method as 1-3. Keep the boost-and-sweep short: high frequencies tire the ear quickly.",
          0, 1, Goal::MatchClean, 0.0f, 0.0f, 80.0f, DirtKind::Harsh, MethodQ::None },
        { "1-5", "ハム × ノッチ", "Hum × notches",
          "ハムを 15dB 以上減らす（本体の変化 2.0dB 以内）。ノッチは倍音の数だけ", "Reduce the hum by 15 dB or more (programme change within 2.0 dB). One notch per harmonic",
          "50Hz か 60Hz かを聴き分け、基音と倍音（×2、×3…）にノードを置きます。量は −20dB 前後、Q はホイールで 80 以上に。",
          "Tell 50 Hz from 60 Hz, then place a node on the fundamental and each harmonic (×2, ×3…). About −20 dB, Q 80 or more with the wheel.",
          0, -1, Goal::ReduceNoise, 15.0f, 2.0f, 0.0f, DirtKind::Hum, MethodQ::None },

        { "2-1", "ランブルを軽く減らす", "Reduce rumble gently",
          "ランブルを 6dB 以上減らす。ただし本体の変化は 1.0dB 以内", "Reduce the rumble by 6 dB or more, keeping programme change within 1.0 dB",
          "まず方法を選びます。目標を満たせる、いちばん緩いスロープは？",
          "Choose the method first. Which is the gentlest slope that still meets the target?",
          kToolHpf, 0, Goal::ReduceNoise, 6.0f, 1.0f, 0.0f, DirtKind::Rumble, MethodQ::RumbleSlope },
        { "2-2", "ランブルを徹底的に取る", "Remove rumble completely",
          "ランブルを 20dB 以上減らす（本体の変化 1.5dB 以内）", "Reduce the rumble by 20 dB or more (programme change within 1.5 dB)",
          "まず方法を選びます。ノイズのすぐ上に大事な低音がある時、深く取るには？",
          "Choose the method first. Important bass sits right above the noise: how do you cut deep?",
          kToolHpf, 0, Goal::ReduceNoise, 20.0f, 1.5f, 0.0f, DirtKind::Rumble, MethodQ::RumbleSlope },
        { "2-3", "ハムの取り方を選ぶ", "Choose how to remove hum",
          "ハムを 15dB 以上減らす（本体の変化 2.0dB 以内）", "Reduce the hum by 15 dB or more (programme change within 2.0 dB)",
          "まず方法を選びます。Dirty を聴いて、ブーンの中に高い成分（倍音）があるか確かめて。",
          "Choose the method first. Listen to Dirty: is there something higher (harmonics) inside the buzz?",
          0, 0, Goal::ReduceNoise, 15.0f, 2.0f, 0.0f, DirtKind::Hum, MethodQ::HumMethod },
        { "2-4", "山の形を見て Q を選ぶ", "Read the peak shape, choose the Q",
          "山を元に戻す（80点で合格）。Q は最初に選んだ値で固定", "Undo the peak (pass at 80). Q is fixed to the value you choose first",
          "Dirty と Clean のスペクトルの差を見て、山が広いか狭いかを判断します。",
          "Compare the Dirty and Clean spectra and judge whether the bump is wide or narrow.",
          0, 1, Goal::MatchClean, 0.0f, 0.0f, 80.0f, DirtKind::ShapedPeak, MethodQ::PeakWidth },
        { "2-5", "ランブルを3通りで解く", "Solve rumble three ways",
          "同じランブルを 案A ローカット／案B ベル1つ／案C ベル3つ で処理し、それぞれ保存して比べる", "Treat the same rumble with A: low cut / B: one bell / C: three bells, save each and compare",
          "案ごとに「この案を保存」。3案そろうと、軽く取るなら・深く取るならどれが良いかを表示します。",
          "Press \"Save this answer\" for each. With all three saved, the table shows which suits a gentle or a deep reduction.",
          kToolHpf, 0, Goal::ReduceNoise, 6.0f, 1.0f, 0.0f, DirtKind::Rumble, MethodQ::MultiAnswer },

        { "3-1", "強い時だけ出る刺さり × ダイナミックEQ", "Harshness only when loud × dynamic EQ",
          "強く鳴った瞬間だけ出る 2.5〜4.5kHz の刺さりを取る。強い所の残り 2.5dB 以内・静かな所の変化 0.6dB 以内",
          "Remove 2.5–4.5 kHz harshness that appears only on loud moments. Loud residual ≤ 2.5 dB, quiet change ≤ 0.6 dB",
          "① D の◇を刺さる周波数へ（Dirty の山が出たり消えたりする所）② Threshold を下げ、刺さる瞬間だけ GR が振れる位置に ③ Range は 6〜9dB、Attack 1〜5ms。",
          "1) Move the D diamond to the harsh spot (where the Dirty bump comes and goes)  2) lower Threshold until GR moves only on the harsh moments  3) Range 6–9 dB, Attack 1–5 ms.",
          0, 0, Goal::DynMatch, 2.5f, 0.6f, 0.0f, DirtKind::DynHarsh, MethodQ::None, 1, 0 },
        { "3-2", "サ行・シンバルの刺さり × ディエッサー", "Sibilance × de-esser",
          "6〜9kHz の刺さりをディエッサー（シェルフ型）で取る。強い所の残り 2.5dB 以内・静かな所の変化 0.6dB 以内",
          "Remove the 6–9 kHz spikes with a (shelf) de-esser. Loud residual ≤ 2.5 dB, quiet change ≤ 0.6 dB",
          "ディエッサーは「Freq より上を、Threshold を超えた時だけ下げる」道具。Freq は刺さりの少し下に。Attack は速く（1ms 前後）、Release 50〜100ms。",
          "A de-esser lowers everything above Freq, only while over Threshold. Put Freq a little below the spike. Fast attack (~1 ms), release 50–100 ms.",
          0, 0, Goal::DynMatch, 2.5f, 0.6f, 0.0f, DirtKind::DynSib, MethodQ::None, 1, 1 },
        { "3-3", "特定の音で膨らむ低音 × ダイナミックEQ", "Boomy notes × dynamic EQ",
          "特定の音でだけ膨らむ 90〜160Hz を抑える。強い所の残り 2.5dB 以内・静かな所の変化 0.8dB 以内",
          "Tame 90–160 Hz that swells only on certain notes. Loud residual ≤ 2.5 dB, quiet change ≤ 0.8 dB",
          "低域は波形の周期が長いので、Attack 10〜30ms・Release 100〜200ms にすると歪みにくい。Q は 2〜3。",
          "Low frequencies have long cycles: Attack 10–30 ms and Release 100–200 ms avoid distortion. Q around 2–3.",
          0, 0, Goal::DynMatch, 2.5f, 0.8f, 0.0f, DirtKind::DynBoom, MethodQ::None, 1, 0 },
        { "3-4", "固定EQとダイナミックEQを比べる", "Static vs dynamic EQ",
          "同じ刺さりを 案A ベル（固定）／案B ダイナミックEQ／案C ベル＋ダイナミック で処理し、保存して比べる",
          "Treat the same harshness with A: static bell / B: dynamic EQ / C: bell + dynamic, save each and compare",
          "固定EQは強い所に合わせると静かな所まで削れ、静かな所に合わせると強い所が残ります。表の2列を見比べて。",
          "A static cut sized for the loud moments also cuts the quiet ones; sized for the quiet ones, the loud moments stay harsh. Compare the two columns.",
          0, 0, Goal::DynMatch, 2.5f, 0.6f, 0.0f, DirtKind::DynHarsh, MethodQ::MultiAnswerDyn, 0, 0 },

        { "4-1", "自由練習：低域・高域", "Free: lows & highs",
          "どの道具を使ってもよい（75点で合格）", "Any tool allowed (pass at 75)",
          "道具の選び方は 2章 を参考に。", "Use what you learned in chapter 2.",
          kToolHpf | kToolLpf, 6, Goal::MatchClean, 0.0f, 0.0f, 75.0f, DirtKind::Free0, MethodQ::None, 2 },
        { "4-2", "自由練習：EQ", "Free: EQ",
          "どの道具を使ってもよい（75点で合格）", "Any tool allowed (pass at 75)",
          "山は1〜2個、ハムが混じることもあります。", "One or two peaks, sometimes hum as well.",
          kToolHpf | kToolLpf, 6, Goal::MatchClean, 0.0f, 0.0f, 75.0f, DirtKind::Free1, MethodQ::None, 2 },
    };
    return m;
}

inline bool isMulti (MethodQ q) { return q == MethodQ::MultiAnswer || q == MethodQ::MultiAnswerDyn; }

inline const Mission& missionAt (int i) { const auto& m = missions(); return m[(size_t) juce::jlimit (0, (int) m.size() - 1, i)]; }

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
        case MethodQ::MeterQuizLow:
            return { "LUFS は K 特性で約 38Hz 以下を強く減衰させるので、超低域ノイズにはほとんど反応しません。Peak・RMS・VU は重み付けがなく、物理的なエネルギーをそのまま数えます。Peak も数 dB 上がる＝聞こえない低域がヘッドルームを食っています。アナログ卓で VU だけを見ていると、聞こえない低域で針が振れて「音が大きい」と勘違いしやすいので注意。",
                     "LUFS (K-weighting) strongly attenuates below about 38 Hz, so it hardly reacts to sub-bass noise. Peak, RMS and VU are unweighted and count the physical energy. On an analog console watching only the VU, inaudible lows swing the needle and fool you into thinking the track is loud." };
        case MethodQ::MeterQuizHigh:
            return { "K 特性は約 2kHz から上を +4dB 持ち上げるので、高域ノイズは RMS より LUFS の方が大きく動きます。耳の感度に近い LUFS は高域に敏感、RMS は全帯域を平等に数える、という違いです。",
                     "K-weighting lifts everything above about 2 kHz by 4 dB, so HF noise moves LUFS more than RMS. LUFS follows the ear's sensitivity to the highs; RMS counts every band equally." };
        case MethodQ::MultiAnswer: case MethodQ::MultiAnswerDyn: case MethodQ::None: default: return { "", "" };
    }
}

/** Tools actually usable for a mission once the method has been chosen (choice = −1: not chosen yet). */
struct ToolSet { bool hpf = false, lpf = false; int nBands = 0; int nDyn = 0; int lockedDynType = -1; int lockedSlope = -1; float lockedQ = 0.0f; };

inline ToolSet toolsFor (const Mission& m, const DirtSpec& s, int choice)
{
    ToolSet t;
    if (m.method != MethodQ::None && choice < 0) return t; // nothing until the method is chosen
    t.hpf = (m.tools & kToolHpf) != 0;
    t.lpf = (m.tools & kToolLpf) != 0;
    t.nBands = m.nBands >= 0 ? m.nBands : (int) s.items[0].q;
    t.nDyn = m.nDyn; t.lockedDynType = m.dynType;
    switch (m.method)
    {
        case MethodQ::RumbleSlope: { static const int sl[3] { 1, 2, 3 }; t.lockedSlope = sl[juce::jlimit (0, 2, choice)]; break; }
        case MethodQ::HumMethod:   if (choice == 0) t.nBands = (int) s.items[0].q; else if (choice == 1) t.nBands = 1; else { t.nBands = 0; t.hpf = true; } break;
        case MethodQ::PeakWidth:   { static const float q[3] { 1.0f, 3.0f, 8.0f }; t.lockedQ = q[juce::jlimit (0, 2, choice)]; break; }
        case MethodQ::MultiAnswerDyn: t.nBands = (choice == 0 || choice == 2) ? 1 : 0; t.nDyn = (choice >= 1) ? 1 : 0; t.lockedDynType = 0; break;
        case MethodQ::MultiAnswer: if (choice == 0) { t.hpf = true; t.nBands = 0; } else { t.hpf = false; t.nBands = choice == 1 ? 1 : 3; } break;
        case MethodQ::None: default: break;
    }
    return t;
}
} // namespace cl
