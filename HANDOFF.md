# HANDOFF — 作業の現在地（CleanupLab）

<!-- 受け取るAIはまずこのファイルと SPEC.md / DECISIONS.md を読むこと。
     作業を終えるAIは、下の「現在地」を更新してから離れること。 -->

## 現在地（手動/AI更新欄）
- 最終更新：2026-12-12 Claude（Opus 5.5）2本に分割＋レゾナンスサプレッサー
- バージョン（CMakeLists.txt）：0.2.1（0.2.0 から文章を CoachText.cpp に分けただけ。動作は同じ。インストール済みは 0.2.0）
- UI デザイン：GPT が `ui-design` ブランチで段階2を実施（PluginEditor.h/.cpp）。文字スケールを1.20へ、全体進捗表示を追加。段階3の `UI_NOTES.md` 作成済み。main には未反映。ローカルビルド・auval・DAW実機・スクリーンショット確認は未実施。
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

## 作業ログ（自動スナップショット・直近3件保持）
<!-- handoff.sh とライフサイクルフックがここを自動更新する。手で消さない。 -->
<!-- AUTO-SNAPSHOT-START -->
### スナップショット 2026-12-10 09:26
- CMake VERSION: `（CMakeLists.txt なし）`
- Git管理: なし（直近更新ファイル上位5件）:
  - `Source/StemSynth.h`
<!-- AUTO-SNAPSHOT-END -->
