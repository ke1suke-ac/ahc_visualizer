# AHC Console Visualizer

C++20で動くコンソールVisualizerです。配布ツールのC++版 `lib.hpp` に観測用のコールバックを加え、各OUTのシミュレーション結果を保存して閲覧します。戻る操作のための逆シミュレーションは不要です。共通コードは `ahc_visualizer.hpp` 1ファイルで、実行に追加の表示ライブラリは必要ありません。

WindowsのPowerShellとUbuntuのbashを対象とし、GCCまたはClangでコンパイルします。UTF-8と日本語フォントのある端末を前提にしています。日本語環境以外はサポート・確認の対象外です。

## 目的から始める

| 目的 | ガイド |
| --- | --- |
| チームメンバーの環境と全操作を確認する | [Masters 2025予選の操作体験](examples/masters2025_qual_tour/README.md)。ソース編集不要、12入力・2種類の貪欲解答 |
| 自分の問題へ接続する | [CUSTOMIZE.md](docs/CUSTOMIZE.md)。最小コードからAPIごとの完成例へ |
| キーや実行時引数を調べる | [OPERATIONS.md](docs/OPERATIONS.md) |
| 近いデータ形式のサンプルを選ぶ | [EXAMPLES.md](docs/EXAMPLES.md) |
| 特定の表示機能を試す | [FEATURES.md](docs/FEATURES.md) |
| 日本語・記号の幅を確認する | [JAPANESE.md](docs/JAPANESE.md) |
| データ生成方法と解法を確認する | [SAMPLE_DATA.md](docs/SAMPLE_DATA.md) |
| テストを実行する・確認済み範囲を調べる | [TESTING.md](docs/TESTING.md) |

## 最小テンプレートを動かす

展開したこのREADMEのあるフォルダで実行します。

Ubuntu / WSLのbash:

```bash
g++ -std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-expansion-to-defined templates/grid.cpp -o viewer
./viewer templates/data/in templates/data/out
```

Windows PowerShell、MinGW-w64系GCC:

```powershell
g++ -std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-expansion-to-defined templates/grid.cpp -o viewer.exe -lshell32
.\viewer.exe templates/data/in templates/data/out
```

Clangでは`g++`を`clang++`へ変更します。WindowsではMinGW-w64を対象にしたClangを使います。Windows Terminal上のPowerShellなどVT出力対応のコンソールが必要で、PowerShell ISEは対象外です。

有限ケースは最終フレームから始まります。`Home`で初期状態、左右キーで前後移動、`Space`で再生・停止、`q`で終了します。グリッド不要ならコンパイル対象を`templates/scalars.cpp`に替えます。

## 自分の問題に使う

1. 共通の`ahc_visualizer.hpp`、自分の接続用`problem.cpp`、配布ツールのC++版`lib.hpp`を用意します。
2. `lib.hpp`の初期状態と各操作後に観測通知を置きます。状態更新・入力検証・正式採点は配布コードに任せます。
3. `problem.cpp`で表示項目を登録し、通知された状態を`Recorder`へ記録します。まずscalar1個で動かせます。
4. `--dump`で正常判定・正式得点・フレーム数を確認し、必要な盤面や統計を加えます。

具体的な手順と、そのままコンパイルできる最小プログラムは[CUSTOMIZE.md](docs/CUSTOMIZE.md)の1〜3節を参照してください。

## 扱えるデータと分析

- グリッド0枚のscalarのみ、1枚の盤面、名前付きの複数盤面、固定の地形や目標画像。
- 数値・文字・固定長C配列、構造体・tupleのセル。構造体などは型付きformatterを登録します。
- 入力パラメータ等の静的scalar、時点ごとの動的scalar、正式・暫定スコア。
- ヒートマップ、カテゴリ色、壁、位置・軌跡、変更セル、行・列サマリー。
- 全scalarの履歴、ターン・イベント移動、ケース一覧・末尾状態カード、検索・ソート。
- 2つのOUTのA/B比較。フレーム移動、同名グリッドの選択とスクロール、差分強調の切り替え、scalar欄のページ送りが連動します。
- 明示した保存間隔とメモリ予算、OUT更新後の再読み込み。

自由座標の図やグラフをそのまま描画する機能はありません。グリッドに適さない問題はscalar表示を使います。閲覧前に全候補をシミュレーションし、表示用履歴をメモリへ保存します。

## 同梱サンプルをまとめてビルドする

Python 3.9以降がある場合は、補助スクリプトも使えます。

```bash
python3 build.py
python3 build.py --compiler clang++ --output build/clang
python3 build.py masters2025_qual_tour ahc026
```

既定の出力先は`build/local`です。Windowsでは実行ファイルに`.exe`が付きます。Pythonがなくても、各サンプルの`problem.cpp`を前述のコマンドで直接コンパイルできます。

## チームの2つのsolverを比較する

```bash
./viewer path/to/in path/to/out_a path/to/out_b --page-step 20
```

すべてファイル、またはすべてフォルダを渡します。フォルダでは直下の同名ファイルの共通部分を候補にし、辞書順先頭を開きます。単独OUTは3番目のパスを省略します。

A/Bでは、`Tab`でケースごとの得点・差・勝者を、`t`で同じFrameのscalar履歴を左右に並べて確認できます。履歴の左端は共通のFrame列です。左右キーで両側の列を一緒に送り、`=`で両方に記録がある最後の行へ移動できます。`b`で詳細を読む側を選び、`m`で値や操作説明の全文を確認します。

A/Bの同期基準は保存フレーム番号です。問題上のturnを揃えて比べたい場合は、観測の単位を揃え、通常は`--save-every 1`を使います。細かな挙動と再読み込みは[OPERATIONS.md](docs/OPERATIONS.md)を参照してください。
