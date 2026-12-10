# HANDOFF — 作業の現在地（CleanupLab）

<!-- 受け取るAIはまずこのファイルと SPEC.md / DECISIONS.md を読むこと。
     作業を終えるAIは、下の「現在地」を更新してから離れること。 -->

## 現在地（手動/AI更新欄）
- 最終更新：2026-12-10 Claude（Opus 5.5）
- バージョン（CMakeLists.txt）：0.1.1（初回ビルド 0.1.0 → UI修正で +0.0.1 済）
- ビルド・auval・実機確認：Mac ビルド成功・auval PASS（0.1.0 時点）。0.1.1 の auval は build.log 参照。DAW 実機での試聴は未確認。Windows 未確認。
- いま取り組んでいること：P1（Stage 0: HPF/LPF、Stage 1: EQ）完成度上げ
- 済んだこと（直近）：
  - Source/CleanDSP.h（バイクアッド、Butterworth 6/12/24/48、DirtEngine、出題生成 makeChallenge、ユーザーチェーン）
  - Source/Analyzer.h（FFT 16384・1/3oct 採点、ハム倍音の狭帯域採点、削りすぎペナルティ）
  - Processor（Input/Demo ソース、Clean/Dirty/Processed/Delta モニター、出題は stage+seed で state 保存）
  - Editor（スペクトル3本＋EQカーブ＋ドラッグ可能ノード、ホイールでQ、ダブルクリックでOn/Off、採点パネル、答え合わせ、日英切替）
  - test/run.sh：DspTest（採点の妥当性 ALL PASS）＋ ShotTest（test/shots/ui_*.png）
- 次にやること：
  1. DAW（Ableton）で実素材（ボーカル・ギター）に挿して採点感を確認、汚れレベルの調整
  2. HPF/LPF をスペクトル上でもドラッグ操作できるよう改善（現在はダブルクリックでOn・横ドラッグ可）、A/B のラウドネス補正
  3. P2：ダイナミックEQ・ディエッサー（Stage 2）
- ハマっている点・注意：
  - ハムは RBJ ピークで Q30 だと裾が広く「削りすぎ」になる → Q 上限を 100 にした（Q80〜100 推奨）
  - ヒスは素材の高域と重なるため 14〜17kHz 以上の高域ノイズとして出題（低い帯域だと LPF で必ず削りすぎになる）
  - 汚れのノイズ・ハムは素材の RMS（約2秒）に追従させている
  - ビルドを2本同時に走らせると CMake が壊れる。build.sh は1本ずつ

## 作業ログ（自動スナップショット・直近3件保持）
<!-- handoff.sh とライフサイクルフックがここを自動更新する。手で消さない。 -->
<!-- AUTO-SNAPSHOT-START -->
### スナップショット 2026-12-10 09:26
- CMake VERSION: `（CMakeLists.txt なし）`
- Git管理: なし（直近更新ファイル上位5件）:
  - `Source/StemSynth.h`
<!-- AUTO-SNAPSHOT-END -->
