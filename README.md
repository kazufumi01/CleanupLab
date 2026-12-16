# Mix Study Note 020 Cleanup / 025 Dynamic Cleanup — by Johan Plus Kei

**無料配布中 / Free.** VST3 / AU / Standalone（Mac: Apple Silicon / Intel）

MIX の「クリーニング」を、判定つきのミッションで練習するプラグインです。きれいな素材に「答えの分かっている汚れ」を混ぜ、それを道具で取り除いて、元の音との差で採点します。
Plug-ins for practising mix "cleaning" with judged missions: a known problem is added to clean audio, you remove it, and the result is scored against the original.

| MSN020 Cleanup | MSN025 Dynamic Cleanup |
|---|---|
| [![MSN020 Cleanup](docs/after_v0.2.9_m11_ja.png)](https://github.com/kazufumi01/CleanupLab/releases/latest) | [![MSN025 Dynamic Cleanup](docs/after_v0.2.9_d31_reso.png)](https://github.com/kazufumi01/CleanupLab/releases/latest) |
| 1-1 ランブル × ローカット（判定後）/ Rumble × Low Cut, judged | 3-1 動く共鳴 × サプレッサー / Moving resonances × suppressor |

| Plug-in | 道具 / Tools | Study Note |
|---|---|---|
| **MSN020 Cleanup** | ローカット・ハイカット・ベルEQ・ノッチ / filters, bell EQ, notches | 初級 2 下ごしらえ・4 クリーニング / Basic 2 & 4 |
| **MSN025 Dynamic Cleanup** | ダイナミックEQ・ゲート・共鳴サプレッサー / dynamic EQ, gate, resonance suppressor | 中級 2 共鳴 / Intermediate 2 |

- 使い方：ミッションを選び、耳で調整して［判定する］。［答え合わせ］で隠れていた汚れが分かります。
  Pick a mission, adjust by ear, press **Judge**. **Reveal** shows the hidden problem.
- **自分の曲 / My Mix**（0.2.10〜、DAW の既定）：自分のトラックに挿して、同じ道具（020：フィルター・ベルEQ、025：ダイナミックEQ・ゲート・サプレッサー）をそのまま使えます。目安ランプ（点数なし）で削りすぎ・持ち上げすぎを知らせます。025 のサプレッサーはスイッチでオンにしたときだけレイテンシー 2048 samples。［練習］に切り替えるとミッションに戻ります。
  **My Mix** (0.2.10+, default in a DAW): use the same tools on your own track, with guide lights (no score). The 025 suppressor adds 2048 samples of latency only when switched on. Switch to **Lessons** for the missions.
- ダウンロード / Download: [Releases](https://github.com/kazufumi01/CleanupLab/releases/latest)
  - Mac（macOS 11+、AU / VST3 / Standalone）：`*-mac.pkg` インストーラー、または `*-mac.zip`（手動。zip 内の HOW_TO_INSTALL.txt を参照）
    Mac: `*-mac.pkg` installer, or `*-mac.zip` for manual install (see HOW_TO_INSTALL.txt).
  - Windows（10 / 11 64bit、VST3 / Standalone）：`*-win64.exe` インストーラー、または `*-win64.zip`（手動）
    Windows: `*-win64.exe` installer, or `*-win64.zip` for manual install.
- Mac 版は未公証です。pkg を開いて止められたら「システム設定 › プライバシーとセキュリティ」の「このまま開く」を押してください（macOS 14 以前は pkg を右クリック › 開く）。zip 版は初回にターミナルで検疫フラグを外します。
  Mac builds are not notarized: if the pkg is blocked, click **Open Anyway** in System Settings › Privacy & Security (macOS 14 or earlier: right-click the pkg › Open).
- **Windows 版は実機で動作未検証です**（自動ビルド、コード署名なし。「PC が保護されました」→「詳細情報」→「実行」）。不具合は Issues へ。
  **The Windows build is untested on real hardware** (automated build, not code-signed). Please report problems via Issues.

Mix Study Note シリーズは、番号順に立ち上げていくと卓の信号の流れどおりに MIX が進むように並べています（010 Gain & Meter → 020 Cleanup → 025 Dynamic Cleanup → … → 060 Balance → 065 Pan & Width → …）。
The Mix Study Note numbers follow the console signal flow, so opening them in order walks you through a mix.

- 学習ノート / Study notes: https://kazufumi01.github.io/
- 日本語での解説はブログで → [jpk.seesaa.net](https://jpk.seesaa.net/) / Japanese tutorials on my blog: [jpk.seesaa.net](https://jpk.seesaa.net/)

© 2026 Johan Plus Kei. 無料で使えますが、無断の再配布・販売はできません（同梱の license.txt）。
Free to use; please do not redistribute or sell (see license.txt). Uses JUCE and the VST3 SDK; VST is a trademark of Steinberg Media Technologies GmbH.

---

## 開発メモ / Development
- ビルド：`./build.sh`（2本を1本ずつ。同時ビルドは CMake が壊れる）
- テスト：`test/run.sh`
- 配布 zip：`packaging/mac/build_zip.sh CleanupLab "MSN020 Cleanup" MSN020-Cleanup <ver>` / `packaging/mac/build_zip.sh DynamicCleanupLab "MSN025 Dynamic Cleanup" MSN025-DynamicCleanup <ver>`
- インストーラー（Mac）：`packaging/mac/build_pkg.sh CleanupLab "MSN020 Cleanup" MSN020-Cleanup <ver> com.jpk.cleanuplab` / `packaging/mac/build_pkg.sh DynamicCleanupLab "MSN025 Dynamic Cleanup" MSN025-DynamicCleanup <ver> com.jpk.dynamiccleanuplab`
- Windows：Actions の「Build Windows」を手動実行（release_tag に `v<ver>` で Release に添付）
- 仕様は SPEC.md、経緯は DECISIONS.md、現在地は HANDOFF.md
- 共通コード：ThirdParty/jpk-lab-core（jpk-lab-core/tools/vendor.sh で同期。ここでは編集しない）
