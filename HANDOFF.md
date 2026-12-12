# HANDOFF — 作業の現在地（CleanupLab）

<!-- 受け取るAIはまずこのファイルと SPEC.md / DECISIONS.md を読むこと。
     作業を終えるAIは、下の「現在地」を更新してから離れること。 -->

## 現在地（手動/AI更新欄）
- 最終更新：2026-12-12 Claude（Opus 5.5）3章ダイナミック追加
- バージョン（CMakeLists.txt）：0.1.8（判定を直近3秒に・素材レベル −18dB・再生停止で +0.0.1 済）
- ビルド・auval・実機確認：build.log 参照（Mac）。DAW 実機での試聴は未確認。Windows 未確認。
- いま取り組んでいること：ミッション制（Missions.h）の完成度上げ
- 済んだこと（直近）：
  - 判定を直近約3秒で集計、素材レベルを −18dBFS RMS にそろえる（Demo 補正・Sample 正規化・Input 合わせボタン）、Demo/Sample の再生停止、素材選択はカード右上へ移動
  - 4章ゲート（4-1 キック×ゲート、4-2 スネア×エキスパンダー）、2-6 触らないのが正解、合格✓の保存、自由練習は 9章へ
  - jpk-lab-core 0.1.0 へ移行（ThirdParty/jpk-lab-core。更新は ../jpk-lab-core/tools/vendor.sh .）、音量をそろえる A/B、Source＝Sample
  - 判定レベル（初級/中級/上級）、ヒント2段階、アドバイス文（coachText）、合格時の解説、文字1.15倍＋表示倍率メニュー
  - ダイナミック：CleanDSP.h（DynPeak 汚れ、ユーザー側ダイナミック2バンド、DynMeasure）、3章 3-1〜3-4、GR メーター、自由練習のタブ化、「14kHz<」表記
  - Source/Meters.h：Peak/RMS/VU/LUFS-M,S,I/帯域RMS（Clean/Dirty/処理後）、右側にメーターパネル＋VU針、0章（0-1, 0-2）
  - Source/Missions.h：1章（道具1つ）／2章（方法を選ぶ・3通りで解く）／3章（自由）の 12 ミッション
  - ノイズ単体・本体単体を別経路で計測（Analyzer::computeNoise）、目標メーター表示
  - UI 作り直し：ミッションカード、方法選択の3択パネル、使える道具だけ表示、操作ヒント、判定パネル
  - test/run.sh：DspTest にキャリブレーション表（calib.txt）、ShotTest に各ミッションのスクショ（test/shots/m*.png）
- 次にやること：
  1. DAW 実機（ボーカル・ギター素材）で各ミッションの目標値が妥当か確認（Demo 以外の素材ではランブルの許容が変わる可能性）
  2. 2-4（Q 選択）のキャリブレーションを DspTest に追加。3-3（低域）は素材によって固定ベルが基準近くまで来るので実素材で確認
  3. 進捗の保存（合格したミッションに ✓）
  4. P4：レゾナンスサプレッサー（STFT、Web の reso-lab と共通化）→ v0.2 ベータ
- ハマっている点・注意：
  - ハムは RBJ ピークの深いカットの裾が広いので Q80〜100 が前提
  - 本体の変化は 40Hz〜12.5kHz で計測（理由は DECISIONS.md）
  - ビルドを2本同時に走らせると CMake が壊れる。build.sh は1本ずつ

## 作業ログ（自動スナップショット・直近3件保持）
<!-- handoff.sh とライフサイクルフックがここを自動更新する。手で消さない。 -->
<!-- AUTO-SNAPSHOT-START -->
### スナップショット 2026-12-10 09:26
- CMake VERSION: `（CMakeLists.txt なし）`
- Git管理: なし（直近更新ファイル上位5件）:
  - `Source/StemSynth.h`
<!-- AUTO-SNAPSHOT-END -->
