p = 'SPEC.md'; s = open(p).read()
s += '''
## 2本に分割（v0.2.0〜）
同じソースから CMake で2つのプラグインを作る（`CL_DYNAMIC` で切り替え、CleanDSP.h 冒頭）。

| | Cleanup Lab | Dynamic Cleanup Lab |
|---|---|---|
| PLUGIN_CODE / BUNDLE_ID | Cln1 / com.jpk.cleanuplab | Dcl1 / com.jpk.dynamiccleanuplab |
| 章 | 0 メーター、1 道具1つ、2 方法を選ぶ、9 自由練習（14ミッション） | 1 ダイナミックEQ（旧3章）、2 ゲート（旧4章）、3 レゾナンスサプレッサー、9 自由練習（11ミッション） |
| 道具 | HPF・LPF・ベル6（ノッチ） | ベル・ダイナミック2・ゲート・サプレッサー（ミッションごとに制限） |
| パラメーター | ダイナミック・ゲート・サプレッサーは持たない | 全部 |
| レイテンシー | 0 | 2048 サンプル（常時。オフでも同じ） |
| 合格の記録キー | CleanupLab.passed | DynamicCleanupLab.passed |

- 2-6（触らないのが正解）の3択は「処理しない／ハイカット／ベル」（ゲートは静的版にないため）。
- Dynamic 版：ユーザーチェーン → サプレッサー。Clean・Dirty・ノイズ・計測用チェーン出力・活動量は N サンプル遅らせて揃える（モニター切替・Delta・判定がずれない）。

## レゾナンスサプレッサー（Dynamic v0.2.0〜）
- DSP：jpk-lab-core 0.1.2 `ResonanceSuppressor.h`（Web reso-lab の RSCore/RSStream を移植。STFT 2048、hop 512、ステレオリンク）。
- パラメーター（末尾に追加）：rOn, rDepth(0〜100%), rThr＝選択性(0〜12dB), rRange＝最大GR(1〜24dB), rLo, rHi, rAtk, rRel。width 1oct・hold 80Hz・GR 平滑 0.25oct は固定。
- ミッション開始時は On・Depth 0（何も削らない）から。
- 汚れ MovingRes：Q 6〜10、+9〜12dB の山 3〜4 個が、それぞれ自分の受け持ち帯域（1.5kHz×3.5 を等分）の中で 0.3〜0.9 秒ごとに跳んで 30ms で移動。
- 計測 ResoMeasure：STFT 2048・hop 1024・1/6oct（0.8〜8kHz）で、フレームごとに 処理後−Clean を集計（直近約3秒）。
  - 共鳴の残り％＝Σmax(0, 処理後−Clean) ÷ Σmax(0, Dirty−Clean)
  - 削りすぎ dB＝max(0, Clean−処理後) の平均
- 基準（上級）：3-1 残り 55%・削りすぎ 0.8dB、3-2 60%・0.8dB、9-2 60%・0.9dB。初級×1.4／中級×1.2（残り）、×2／×1.5（削りすぎ）。
- 得点：ReduceNoise と同じ形（未処理 0 点、残りが基準に届けば 100、削りすぎが基準を超えた分だけ減点）。
- 3-3 比較：案A ベル3つ／案B ダイナミック2つ／案C サプレッサー。
'''
open(p, 'w').write(s)

p = 'DECISIONS.md'; s = open(p).read()
s += '''| 2026-12-12 | Cleanup Lab を2本に分割：静的（フィルター・EQ・ノッチ）と Dynamic（ダイナミックEQ・ゲート・サプレッサー） | ユーザー指摘：分量が多い。「どこを」と「いつ」で学ぶ内容も判定方式も違う。サプレッサーのレイテンシーを静的版に持ち込まない | 1本のまま章を増やす |
| 2026-12-12 | 分割は「1つのソース＋コンパイル時フラグ（CL_DYNAMIC）」で、CMake から2ターゲット | 共通部分の二重管理をなくし、作業量を最小にする。リリース前なので互換性は考えない（ユーザー了承） | リポジトリを複製：同じ修正を2回することになる |
| 2026-12-12 | 動く共鳴の判定はフレームごとの「残り％」と「削りすぎ dB」 | 平均スペクトルでは、動く山が広い盛り上がりに見えて固定EQでも点が取れてしまう | 平均スペクトルの点数（MatchClean） |
| 2026-12-12 | 3-1 上級の基準を 残り 55%・削りすぎ 0.8dB に | DspTest：サプレッサーの最良は 残り 36〜50%・削りすぎ 0.4〜0.7dB（Lo/Hi を 1.3〜6kHz に絞った時）。固定ベル3つは 残り 10〜16% でも削りすぎ 2.3〜2.6dB、ダイナミックEQ 2つは 残り 93〜96% | 35%・0.6dB：サプレッサーでも届かない組み合わせが出た |
'''
open(p, 'w').write(s)

p = 'HANDOFF.md'; s = open(p).read()
a = s.index('## 現在地（手動/AI更新欄）'); b = s.index('## 作業ログ')
s = s[:a] + '''## 現在地（手動/AI更新欄）
- 最終更新：2026-12-12 Claude（Opus 5.5）2本に分割＋レゾナンスサプレッサー
- バージョン（CMakeLists.txt）：0.2.0（Cleanup Lab ／ Dynamic Cleanup Lab の2ターゲット）
- ビルド・auval：build.sh で両方（Cln1 / Dcl1）。DAW 実機での試聴は未確認。Windows 未確認。
- 済んだこと（直近）：
  - 分割：CL_DYNAMIC（CleanDSP.h）で章・道具・パラメーターを切り替え。仕様は SPEC.md「2本に分割」
  - Dynamic 3章：jpk-lab-core 0.1.2 ResonanceSuppressor（Web reso-lab 移植）、MovingRes 汚れ、ResoMeasure、3-1/3-2/3-3、9-2、GR 曲線（オレンジ）とサプレッサーのつまみ
  - test：DspTest / DspTestDyn / ShotTest / ShotTestDyn（スクショは m*.png と d*.png）。CL_RESO=1 で共鳴の表、CL_RESO2=1 で設定探索
- 次にやること：
  1. DAW 実機で両プラグインの読み込み・遅延補正（Dynamic は 2048 サンプル）・各ミッションの基準を確認
  2. 実素材（ボーカル・ギター）で 3-1〜3-3 の基準確認（Demo は倍音の山が多いので削りすぎが出やすい）
  3. 2-4（Q 選択）のキャリブレーション
  4. ベータ準備（push・リリースは最終確認後）
- ハマっている点・注意：
  - 静的版にはダイナミック・ゲート・サプレッサーのパラメーターがない。readChainParams は無い ID を 0 として読む。エディターの添付も版で分けている
  - サプレッサーは常に N=2048 遅延。参照信号（Clean/Dirty ほか）も同じだけ遅らせている
  - ビルドを2本同時に走らせると CMake が壊れる。build.sh は1本ずつ（1回で2プラグイン、約15分）

''' + s[b:]
open(p, 'w').write(s)
print('ok')
