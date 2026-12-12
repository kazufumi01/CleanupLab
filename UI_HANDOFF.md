# UI_HANDOFF — UIデザイン担当（GPT／Gemini）への引き継ぎ

対象：Cleanup Lab ／ Dynamic Cleanup Lab v0.2.0（JUCE 8、C++17、Mac）
作業ブランチ：`ui-design`（`main` には直接コミットしない。中身の修正は Claude が `main` で続ける）

## 1. 目的
ミックス練習プラグインの**見た目と操作性**を良くする。
ミッション・判定・DSP・文章（中身）は変えない。

## 2. 触ってよいもの／触らないもの

| ファイル | 扱い |
|---|---|
| `Source/PluginEditor.h` / `PluginEditor.cpp` | ◯ 自由に変更してよい（配置・描画・色・フォント・部品の種類） |
| `Source/CoachText.h` / `CoachText.cpp` | △ 呼び出すだけ。文章を変えたい時は提案として `UI_NOTES.md` に書く |
| `Source/Missions.h`（ミッション表・ヒント・解説） | ✕ 変更しない（文章の要望は `UI_NOTES.md` へ） |
| `Source/CleanDSP.h` / `Analyzer.h` / `PluginProcessor.*` | ✕ 変更しない。値は読むだけ（下の「読める値」） |
| `ThirdParty/jpk-lab-core/` | ✕ 絶対に変更しない（共通コアのコピー。`../jpk-lab-core` から同期される） |
| `CMakeLists.txt` の VERSION | ✕ 変更しない（バージョンは戻ってから Claude が上げる） |

画像やフォントのファイルを追加したい時は、`Resources/` を作って `juce_add_binary_data` で追加してよい（CMake の該当箇所だけ変更可）。その場合は `UI_NOTES.md` に書く。

## 3. 必ず守ること
1. **2本とも同じソースから作る**：`CL_DYNAMIC`（0＝Cleanup Lab、1＝Dynamic Cleanup Lab）で版を切り替える。版で表示を変える時は `cl::kDynamicEdition` を使う。静的版にはダイナミック・ゲート・サプレッサーの**パラメーターが存在しない**ので、それらの Attachment を静的版で作るとクラッシュする（今のコードは `if (cl::kDynamicEdition)` で分けている）。
2. **基準サイズ 1180×800**と、右上の表示倍率メニュー（`ScalingEditor`／`ZoomButton`）は残す。拡大縮小は全体のスケールで行う。
3. **日本語・英語の切り替え**（右上 EN/JA）。文字は `tr("日本語", "English")`。新しい文言を足す時も両方書く。
4. **文字は大きめ**：今は `ui::kTextScale = 1.15`、Mac は Hiragino Sans。ユーザーの要望で「文字を大きく」している。これより小さくしない。
5. **色の意味は変えない**：Clean＝灰、Dirty＝赤系、Processed＝青緑、EQ カーブ＝白、ゲイン・リダクション（GR）とサプレッサー＝オレンジ、基準線＝金、合格＝緑、削りすぎ＝青。
6. **ミッションごとに使える道具だけを表示する**（`proc.getTools()` の `hpf / lpf / nBands / nDyn / gate / reso / lockedSlope / lockedQ / lockedDynType` に従う）。答えのヒントになる表示を勝手に増やさない（例：方法を選ぶ前は答えが分からないようにスペクトルを暗くしている）。
7. 処理は 30Hz の `timerCallback` で再描画している。描画が重くなりすぎないこと（スペクトルは数 px おきに描いている）。

## 4. 画面の部品（今の構成）
- **ヘッダー**：タイトル、ミッション選択、レベル（初級/中級/上級）、やり直し、次へ、答え合わせ、表示倍率、言語
- **ミッションカード**（`paintMissionCard`）：番号・題名、目標、合格の基準（`criteriaText`）、やり方、ヒント①②。右側に素材（Input/Demo/Sample、再生■▶、パターン/ファイル/入力合わせ）、モニター4つ（Clean/Dirty/Processed/Delta）、音量をそろえる、ヒント
- **スペクトル**（`SpectrumView`）：3本のスペクトル、EQ カーブ、ドラッグできるノード（○ベル、◇ダイナミック、□ローカット/ハイカット）、サプレッサーの削り量（オレンジ）、方法を選ぶパネル（`MethodPanel`）、3案の切り替えボタン
- **メーター**（`MeterPanel`）：VU 針、Peak/RMS/VU/LUFS-M,S,I/<40Hz/14kHz< を Clean・Dirty・処理後で表示
- **道具の欄**（`layoutTools`）：フィルター／ベル／ダイナミック／ゲート／サプレッサー。全部が入らない時はタブ。出力つまみ
- **判定パネル**（`paintResultPanel`）：目標の種類ごとにバーの形が違う（ノイズ低減、強い所と静かな所、ゲート3本、共鳴の残りと削りすぎ、点数と帯域バー）、3案の比較表、アドバイス（`coachText`）または答え合わせ（`revealText`）

## 5. 読める値（Processor、読むだけ）
`mission()`, `getTools()`, `getResult()`（valid/pass/score と目標ごとの数値）, `limits()`, `getLevel()`, `getSlots()`, `getChallenge()`, `readChainParams()`, `getAnalyzer().displayDb(sig, f)`, `getMeters()`, `getGainReduction(k)`, `getGateReduction()`, `resoDisplayGr(i)`, `resoMaxGr()`, `isPassed(i)`, `isJapanese()`, `isRevealed()`, `levelMatchGainDb()`, `isPlaying()`, `isCalibrating()`。
操作はパラメーター（`apvts`）と、`setMission / retryMission / chooseMethod / saveSlot / setLevel / setJapanese / setRevealed / setPlaying / startInputCalibration / loadSample` を使う。

## 6. 確認のしかた
```
cd test && ./run.sh          # テストと、全ミッションのスクリーンショット
```
- `test/shots/m*.png`：Cleanup Lab、`test/shots/d*.png`：Dynamic Cleanup Lab
- プラグイン本体：リポジトリ直下で `./build.sh`（2本とも作り、AU 検証まで。約15分。**同時に2本走らせない**）
- 変更の前後で、同じスクリーンショットを並べて比べる

## 7. 戻すとき
1. `ui-design` ブランチにコミット（メッセージに何を変えたか）
2. `UI_NOTES.md` に書く：変えたこと、文章や中身への要望、未完成の所、確認できていない所
3. Claude がマージして、ビルド・auval・テスト・スクショを確認し、バージョンを上げる

## 8. 参考
- 仕様：`SPEC.md`、決めたこと：`DECISIONS.md`、現在地：`HANDOFF.md`
- 同じシリーズ：Mix Balance Lab（音量）。将来は Pan & Width Lab などが同じ画面の型を使う予定なので、**共通化しやすい部品の作り**（ミッションカード、判定パネル、メーター、道具パネル）を意識してもらえると助かる
