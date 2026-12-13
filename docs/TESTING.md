# テストの実行と確認範囲

テストは、共通表示機能、サンプルの採点・状態、ガイドのコード、端末操作を確認します。viewerの通常利用にはPythonは不要ですが、以下の補助スクリプトにはPython 3.9以降が必要です。コマンドはプロジェクトルートで実行します。

## 通常の自動テスト

```bash
python3 tests/run_tests.py
```

GCCで全サンプル・テンプレート・単体テストをビルドし、記録、数値精度、レイアウト、誤用診断、生成済み解答の状態、採点一致、保存間隔などを検査します。ビルド済みなら`--no-build`、出力先を変えるなら`--build build/check`を付けます。

Clangの場合:

```bash
python3 tests/run_tests.py --compiler clang++ --build build/clang
```

警告フラグは`-Wall -Wextra -Wshadow -Wconversion -Wno-expansion-to-defined`で、`-Werror`も指定します。WindowsネイティブではMinGW-w64系GCC/Clangを使い、スクリプトが`.exe`と`-lshell32`を補います。

## ガイドのコードを検査する

```bash
python3 tests/check_customize.py
python3 tests/check_workbench_docs.py
python3 tests/check_docs.py
```

`check_customize.py`はCUSTOMIZE.mdの実際のC++ブロックを読み、MINIMALの指定位置へ挿入して46構成をコンパイル・実行します。`check_workbench_docs.py`は同文書の独立プログラム8個を検査します。断片だけを切り出した構文確認ではなく、スニペットを利用する文脈まで含みます。

`check_docs.py`はプロジェクト内の全Markdownを対象に、相対リンク、章参照、サンプルの案内、コード例の識別子、現在のCLI・公開設定の説明、ガイドの文体を検査します。ビルド出力は対象外です。APIの記述内容や例の目的はソースと併せて確認します。

```bash
python3 tests/check_customize.py --compiler clang++ --build build/docs_clang
python3 tests/check_workbench_docs.py --compiler clang++ --output build/standalone_clang
```

クロスコンパイル時は両スクリプトの`--windows-target --compile-only`を使います。コンパイラは`--compiler`で指定します。これはコンパイル・リンクの確認で、Windows実行の確認にはなりません。

## Linux端末の操作テスト

```bash
python3 -m pip install pyte wcwidth
python3 tests/run_tests.py --no-build --pty
```

LinuxのPTYに実際のキー列を送り、端末エミュレータで画面を読み取ります。フレーム・グリッド同期、A/B履歴の共通Frame列・列送り・行詳細の切替、scalarとサマリー、再読み込み、リサイズ、日本語、ダイアログ往復、終了時の端末復元を確認します。

| スクリプト | 主な確認内容 |
| --- | --- |
| `tests/pty_test.py` | 分割されたキー列、縮小、終了・例外時の復元 |
| `tests/feature_pty.py` | 機能別サンプル、scalarページ、複合セル、一覧・カード |
| `tests/japanese_pty.py` | UTF-8パス、全角・半角の描き替え、幅・折り返し |
| `tests/workbench_pty.py` | A/B、履歴、再読み込み成功・失敗、ファイル増減 |
| `tests/summary_pty.py` | 行列サマリー、セル詳細、表示切替、カード、A/B |
| `tests/tour_pty.py` | 操作体験サンプルの全画面。スクロール後の両側の行・列番号、表示切替、scalar欄のページ番号も確認 |

## 採点・データと記録の確認

| テスト | 対象 |
| --- | --- |
| `tests/compare_masters.py` | Masters 6例で元の採点器、空Observer、表示記録ありを55ケース比較 |
| `tests/run_state_checks.py` | 小さな合法・不正ケース、観測位置、途中停止と最終判定 |
| `tests/check_samples.py` | 24実ケース、迷路系9ケース、40人工ケース、入力/出力ハッシュ、予算超過 |
| `tests/check_ab_samples.py` | AHC026のA/B計6解答と3種類の保存間隔 |
| `tests/check_sampling.py` | 間引き前後の盤面・scalar・メタデータ・評価の対応 |
| `tests/check_tour.py` | tourの24解答、採点、操作内訳、間引き、日本語と文字幅表 |
| `tests/check_score_differences.py` | 64bit境界をまたぐA/Bの得点差とソート |
| `tests/headless_interrupt.py` | `--dump`中のSIGINTと終了コード130 |

AHC034/050の同梱入力・解答には公式Rust採点器との照合結果をハッシュ付きで保持しています。通常テストは同一データであることを確認します。公式ツールを再取得・再実行する手順は[SAMPLE_DATA.md](SAMPLE_DATA.md)を参照してください。

## 実際の端末で確認すること

メンバーのWindows PowerShell / Ubuntu bashでは[操作体験サンプル](../examples/masters2025_qual_tour/README.md)を使います。端末を広げてA/B、狭めて1面、キー長押し、日本語の記号幅、再読み込み、終了後の入力とカーソルを確認してください。

自動テストはフォントの字形を描画して比較する試験ではありません。日本語環境でも曖昧幅の記号の表示列数は端末設定に依存するため、`--ambiguous-width 1`または`2`を合わせます。

## この配布物の検証範囲

| 環境 | 確認対象 | 確認内容 |
| --- | --- | --- |
| Debian 13 / GCC 14.2 | サンプル16個、テンプレート2個、単体テスト11個 | 警告なしでコンパイル・リンク・実行。採点・状態・間引き・端末操作の回帰テスト |
| Debian 13 / Clang 19.1.7 | AHC026・Masters2026予選・tourサンプル、`tour_test`、`workbench_test`、`review_v12` | 警告なしでコンパイル・リンク・実行。tourの24解答とA/B・tourの端末操作テスト |
| Windows向けMinGW-w64 GCC 14 | tourサンプル、`workbench_test`、`review_v12` | 警告なしでクロスコンパイル・リンク |
| Windows向けClang 19.1.7 | tourサンプル、`workbench_test`、`review_v12` | 警告なしでクロスコンパイル・リンク |

A/B詳細は、グリッドの登録順・大きさが違う場合や同名の盤面がない場合の移動、操作対象の切り替え、差分強調、scalar欄のページ送り、1面表示や再読み込み後の位置を検査します。

A/B履歴は、共通のFrame列、左右の見出しと列位置、Turn列の省略条件、片側にしかないInfo、各OUTの極値、欠損行、空の履歴、最後の共通行への移動を検査します。端末操作テストでは、行詳細でのOUT切り替え、幅を縮めてから広げる操作、Enterでの移動とEscでの取消も確認します。

A/B一覧は、静的scalarの共通列・A/B別列の判定、全ケースの比較、片側未設定、数値精度、非表示項目、列送り、リサイズ、再読み込み、詳細表示を検査します。tourは盤面・scalar・採点・操作内訳・サマリーと、全操作の組み合わせを検査します。

Windowsバイナリの実行、Windows実端末、Ubuntu/WSL実機での操作は未確認です。LinuxのPTYテストは、これらの実機確認の代わりにはなりません。機械可読な結果と検査対象のハッシュは[validation.json](validation.json)にあります。
