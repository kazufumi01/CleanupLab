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
- ダウンロード / Download: [Releases](https://github.com/kazufumi01/CleanupLab/releases/latest)（zip の中の HOW_TO_INSTALL.txt を参照 / see HOW_TO_INSTALL.txt in the zip）
- 未公証のため、初回はターミナルで検疫フラグを外す必要があります / Not notarized: a one-time quarantine removal is needed.
- Windows 版は未提供・未検証です / No Windows build yet (untested).

Mix Study Note シリーズは、番号順に立ち上げていくと卓の信号の流れどおりに MIX が進むように並べています（010 Gain & Meter → 020 Cleanup → 025 Dynamic Cleanup → … → 065 Pan & Width → …）。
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
- 仕様は SPEC.md、経緯は DECISIONS.md、現在地は HANDOFF.md
- 共通コード：ThirdParty/jpk-lab-core（jpk-lab-core/tools/vendor.sh で同期。ここでは編集しない）
