- 2026-12-19 追記：仕様ズレ二巡目。v0.2.13（+0.0.1 済）。020/025 のダイヤルを ArcKnob に置換（パラメーターID・Attachment 不変）。大中小: 020=Bell GAIN 大/FREQ・HPF・LPF 中/Q・TRIM 小、025 Dyn=Threshold 大/Freq・Range 中/他 小、Gate=Threshold 大/Range 中/他 小、Suppressor=Depth 大/Selectivity・Max GR 中/Lo・Hi・Attack・Release 小。HOW TO を番号手順（最大4）に、OBJECTIVE は短い題。ヒント欄はヒント表示中のみ領域確保。11px 未満解消。状態：テスト（DspTest ALL PASS）、ShotTest 確認。Mac ネイティブでビルド・auval 合格（Cln1・Dcl1）・導入済み（DspTestDyn は長時間のため未実行）。共通部品は jpk-lab-core 0.1.19（JpkFlat.h: StepList / splitSteps / boldTerms、ArcKnob::setDialSize）。Windows 未確認。
# HANDOFF — 作業の現在地（CleanupLab）

<!-- 受け取るAIはまずこのファイルと SPEC.md / DECISIONS.md を読むこと。
     作業を終えるAIは、下の「現在地」を更新してから離れること。 -->

## 現在地（手動/AI更新欄）
- 2026-12-27 追記：0.2.17（+0.0.1 済）。画面を閉じる時に解放済みメモリーを触るおそれを修正：JpkFlat.h の HelpBubble が部品を生ポインタで持ち、デストラクターで触っていた（HelpBubble より後ろに宣言した部品が先に壊れる）。SafePointer 化（jpk-lab-core 本体にも同じ修正を反映、未コミット）。ビルド・auval（Cln1／Dcl1）合格・導入済み、DspTest ALL PASS、ShotTest／ShotTestDyn fails=0。実際に落ちるかは再現できず未確認（読んで見つけた予防修正）。2026-12-28 に commit・push（mymix）・Release v0.2.17（Mac pkg/zip、Windows exe/zip）完了。Windows は実機未検証。DAW 実機は未確認。
- 2026-12-21 追記：版は CMakeLists.txt（+0.0.1 済）。判定・音の処理は不変。MSN025 は My Mix の新規インスタンスでサプレッサーがオン（Depth 35/Thr 3/Range 6、2048 サンプル遅延）。上部の使用ボタン廃止。 ユーザー承認で commit・push・Release。DAW 実機と Windows 実機は未確認。
- 2026-12-20 追記：0.2.15（+0.0.1 済）。JpkFlat.h の boldTerms のヒープ破壊（範囲外書き込み）を修正（jpk-lab-core 0.1.22 と同じ最小パッチ。JpkFlat.h の他の差分は未同期）。ビルド・auval（Cln1／Dcl1）合格・導入済み、DspTest／DspTestDyn ALL PASS、ShotTest／ShotTestDyn fails=0（前回の Segmentation fault は解消）。DAW 実機は未確認。
- 2026-12-19 追記：0.2.14（+0.0.1 済）。jpk-lab-core 0.1.21 の MeterDSP.h を同期（VU 絶対値が −3 dB。ミッションは差分＝dB の変化で判定のため影響なし）。ビルド・auval（Cln1／Dcl1）合格・導入済み・DspTest／DspTestDyn ALL PASS。test/shot の ShotTest は Segmentation fault（JUCE のテキスト整形／malloc 内。当日 09:04 にも同種のクラッシュ報告あり＝今回の変更前から。VU 無関係と推定、未調査）。
- 最終更新：2026-12-18
- バージョン：0.2.12（Flat Instrument デザインへ全面刷新。DSP・パラメータID は変更なし。+0.0.1 済）
- ビルド・確認：build.sh（両エディション）成功、auval 合格（Cln1・Dcl1）、ShotTest/ShotTestDyn の My Mix 検査 fails=0。 実機（DAW の AUTO 動作）・Windows は未確認。コミット・push は未実施（ユーザー確認待ち）。
- 済んだこと：3カラム化（左ミッション/SOURCE、中央モニター+スペクトラム+ツール、右 OUTPUT/JUDGE）、SOURCE（DEMO/TRACK/SAMPLE・AUTO）追加、英語表記化、LookAndFeel をフラット化。
- 次にやること：
  1. DAW 実機で v0.2.7 の新UI（戻るボタン・メーター撤去後の全ミッション）および両プラグインの読み込みを確認
  2. 問題なければローカル git commit および ui-redesign ブランチから main へのマージ判断
  3. 必要に応じて実素材（ボーカル・ギター）での 3-1〜3-3 基準や 2-4（Q 選択）のキャリブレーション、UI_NOTES.md §3 の文章改善
  4. ベータ準備（push・リリースは最終確認後）
- ハマっている点・注意：
  - 静的版にはダイナミック・ゲート・サプレッサーのパラメーターがない。readChainParams は無い ID を 0 として読む。エディターの添付も版で分けている
  - サプレッサーは常に N=2048 遅延。参照信号（Clean/Dirty ほか）も同じだけ遅らせている
  - ビルドを2本同時に走らせると CMake が壊れる。build.sh は1本ずつ（1回で2プラグイン、約15分）

## 作業ログ（自動スナップショット・直近3件保持）
<!-- handoff.sh とライフサイクルフックがここを自動更新する。手で消さない。 -->
<!-- AUTO-SNAPSHOT-START -->
### スナップショット 2026-12-16 07:54
- CMake VERSION: `0.2.7`
- ブランチ: `ui-redesign`
- 未コミット変更:
  - ` M CMakeLists.txt`
  - ` M DECISIONS.md`
  - ` M HANDOFF.md`
  - ` M SPEC.md`
  - ` M Source/Missions.h`
  - ` M Source/PluginEditor.cpp`
  - ` M Source/PluginEditor.h`
  - ` M UI_NOTES.md`
  - ` M test/dsp_test.cpp`
  - ` M test/shot_test.cpp`
  - `?? docs/`
- 直近コミット（5件）:
  - a89013a 12-13 16:24 Redesign Cleanup Lab learning console UI
  - df30065 12-12 23:43 0.2.3: fix UI pass 2 (missing LookAndFeel member, knob needle angle, header/source label overlap, number formatting, cap score when not passed)
  - 90d9782 12-12 23:19 Merge ui-design pass 2 (GPT): LabLookAndFeel, panel/badge helpers, mission card layout
  - 63e0595 12-12 23:14 Update project handoff for second-pass UI redesign
  - d1b51c7 12-12 23:14 Record second-pass Cleanup Lab UI design decision

### スナップショット 2026-12-15 23:38
- CMake VERSION: `0.2.6`
- ブランチ: `ui-redesign`
- 未コミット変更:
  - ` M CMakeLists.txt`
  - ` M DECISIONS.md`
  - ` M HANDOFF.md`
  - ` M SPEC.md`
  - ` M Source/PluginEditor.cpp`
  - ` M Source/PluginEditor.h`
  - ` M UI_NOTES.md`
  - `?? docs/`
- 直近コミット（5件）:
  - a89013a 12-13 16:24 Redesign Cleanup Lab learning console UI
  - df30065 12-12 23:43 0.2.3: fix UI pass 2 (missing LookAndFeel member, knob needle angle, header/source label overlap, number formatting, cap score when not passed)
  - 90d9782 12-12 23:19 Merge ui-design pass 2 (GPT): LabLookAndFeel, panel/badge helpers, mission card layout
  - 63e0595 12-12 23:14 Update project handoff for second-pass UI redesign
  - d1b51c7 12-12 23:14 Record second-pass Cleanup Lab UI design decision

### スナップショット 2026-12-15 23:35
- CMake VERSION: `0.2.6`
- ブランチ: `ui-redesign`
- 未コミット変更:
  - ` M CMakeLists.txt`
  - ` M DECISIONS.md`
  - ` M HANDOFF.md`
  - ` M SPEC.md`
  - ` M Source/PluginEditor.cpp`
  - ` M Source/PluginEditor.h`
  - ` M UI_NOTES.md`
  - `?? docs/`
- 直近コミット（5件）:
  - a89013a 12-13 16:24 Redesign Cleanup Lab learning console UI
  - df30065 12-12 23:43 0.2.3: fix UI pass 2 (missing LookAndFeel member, knob needle angle, header/source label overlap, number formatting, cap score when not passed)
  - 90d9782 12-12 23:19 Merge ui-design pass 2 (GPT): LabLookAndFeel, panel/badge helpers, mission card layout
  - 63e0595 12-12 23:14 Update project handoff for second-pass UI redesign
  - d1b51c7 12-12 23:14 Record second-pass Cleanup Lab UI design decision
<!-- AUTO-SNAPSHOT-END -->

- Naming rule: host/plugin product names are `Cleanup Lab` and `Dynamic Cleanup Lab`; `by Johan Plus Kei` and version are UI-only branding.
