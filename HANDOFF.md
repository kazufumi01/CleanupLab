# HANDOFF — 作業の現在地（CleanupLab）

<!-- 受け取るAIはまずこのファイルと SPEC.md / DECISIONS.md を読むこと。
     作業を終えるAIは、下の「現在地」を更新してから離れること。 -->

## 現在地（手動/AI更新欄）
- 2026-12-18 追記（Claude：v0.2.11）：Mac（Intel）へ導入済み・auval 合格。DAW 実機での聴き比べ・Windows は未確認、push 未承認。
- 2026-12-18 追記（Claude：v0.2.11・ローカルコミット前後）：Demo のピークを −6 dBFS 以下に（PluginProcessor.h kDemoTrimDb、DECISIONS 参照）。答えの目安のしきい値も同量更新。test/dsp_test.cpp のゲート側にも同じトリムを反映。DspTest／DspTestDyn の結果は run.log を参照（10分超）。auval・DAW 実機・導入は未実施、push 未承認。
- 2026-12-16 追記（Claude・ユーザー申告）：DAW 実機確認済み（「自分の曲」モード含む）。Windows は実機未検証のまま公開（README・リリース本文・サイトに未検証と明記済み）。下の「DAW 実機は未確認」等の記述は古い。
- 2026-12-16 記録整合（Claude・読み取り確認：git log/Releases）：MSN020/025 0.2.10 は main/mymix（05f8eac）にコミット・push 済み、GitHub Release v0.2.10（Mac pkg/zip・Windows exe/zip、020/025 両方）公開済み。下の「未コミット」「0.2.7」の記述は古い。残り：Windows 実機確認、ui-redesign ブランチの main 未マージ確認。
- 2026-12-16 追記（Claude：v0.2.10）：「自分の曲」モード実装（mymix ブランチ、未コミット）。SPEC.md「モード」参照。ShotTest/ShotTestDyn の My Mix 検証 fails=0。DspTestDyn は run.sh 内で10分超かかったため今回は中断（未確認）。フルビルド・auval・実機（DAW）は未確認。GPT の UI 作業（ui-redesign）と PluginEditor.cpp で衝突しうる。
- 2026-12-16 追記（Claude：v0.2.9）：「答え合わせ」ボタンをヘッダーから判定窓の［判定する］の右横へ移動（Pan & Width と同じ。シリーズ名：MSN020 Cleanup / MSN025 Dynamic Cleanup / MSN065 Pan&Width）。画面：`docs/after_v0.2.9_*.png`
- 2026-12-16 追記（Claude：v0.2.8）：判定を Pan & Width Lab と同じ「判定する」ボタン方式に変更（既定＝判定後に表示、「点数を常に表示」で従来の常時表示。uiState `liveScore`）。判定窓を左カラム下から、アナライザー右の幅330pxの列へ移動し、見出し・文字サイズを Pan と同じに（書体は不変）。Judge モードでは合格記録も判定時のみ。DAW表示名を `MSN020 Cleanup` / `MSN025 Dynamic Cleanup`、UI タイトルを `Mix Study Note 020 Cleanup` / `Mix Study Note 025 Dynamic Cleanup` に変更（PLUGIN_CODE・BUNDLE_ID は不変）。画面：`docs/after_v0.2.8_*.png`。旧名バンドルは `~/Developer/_drops/msn_rename_20261216/` に退避。DAW 実機は未確認
- 最終更新：2026-12-16（Antigravity：v0.2.7 レッスン0削除・戻るボタン追加・診断メーター撤去の実装・テスト・Universalビルド完了）
- バージョン（CMakeLists.txt）：0.2.7（+0.0.1 済。ヘッダーに `by Johan Plus Kei / v0.2.7` 表示）
- UI デザイン：ui-redesign ブランチで v0.2.7 を実装完了。mainには未マージ。詳細は `UI_NOTES.md` §10 および `docs/after_v0.2.7_*.png`
- ビルド・auval・実機確認：v0.2.7 の DspTest / DspTestDyn ALL PASS、ShotTest / ShotTestDyn 全19枚出力・視覚確認済。AU / VST3 / Standalone Universal Binary（`arm64;x86_64`）ビルド＆ユーザー領域へインストール完了。`Cln1` / `Dcl1` ともに `AU VALIDATION SUCCEEDED`。v0.2.7 変更後の DAW 実機確認は未確認（v0.2.5 までは確認済）。Windows 実機未検証。
- 済んだこと（直近）：
  - v0.2.7 整理：レッスン 0（`0-1` / `0-2`）を削除（静的版は全13ミッション）、2-6 文言からメーター参照を削除。診断メーターブリッジ（`MeterPanel`・`Meters` トグル・`vuRefBox`・`resetIBtn`）を UI から完全撤去（`OUTPUT` セクションの縦型出力LEDメーターのみ維持）。ヘッダーのミッション選択欄の左隣に「`◀ 戻る` / `◀ Prev`」ボタンを追加（先頭・末尾時は無効化）
  - v0.2.6 UI第4弾：左カラム（幅340px）に `MISSION BRIEF` と `JUDGE & COACH` を上下統合し、右 `1030px` をフルワイドEQアナライザー＋ハードウェアEQチャンネルストリップへ拡大（静的版の自由練習もタブ切替なしの1列ストリップ化）
  - 分割：CL_DYNAMIC（CleanDSP.h）で章・道具・パラメーターを切り替え。仕様は SPEC.md「2本に分割」
  - Dynamic 3章：jpk-lab-core 0.1.2 ResonanceSuppressor（Web reso-lab 移植）、MovingRes 汚れ、ResoMeasure、3-1/3-2/3-3、9-2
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
