# カスタマイズガイド

このガイドでは、配布ツールのC++版 `lib.hpp` に観測用の関数を接続し、盤面や数値をコンソールへ表示する手順を説明します。ユーザーが用意するのは、表示項目の設定と、シミュレーション中の状態を記録するコードです。状態更新・入力検証・正式採点は配布コード、画面表示・キー操作は共通の `ahc_visualizer.hpp` が担当します。

初めて使う場合は **1・2節で最小プログラムを動かし、3節で自分のlib.hppへ接続**してください。その後、表示したいデータに対応する節だけを取り込みます。全設定を埋める必要はありません。掲載コードは、2節の最小プログラムへの追加位置を示す断片、または独立した完全なプログラムです。

| 目的 | 読む節 |
| --- | --- |
| 最小の接続、サンプルコードの追加場所 | 1〜3節 |
| 記録する時点、ターン、イベント、評価 | 4・5節 |
| 動的・静的scalar | 6節 |
| 盤面、名前付き・固定盤面 | 7節 |
| 構造体・tuple・所有データを持つセル | 8節 |
| 1次元・C配列、可変長配列、座標変換 | 9節 |
| セル幅・日本語・記号、色・マーカー・壁 | 10・11節 |
| 行・列の集計 | 12節 |
| 保存間隔、コピー削減、保存型、予算 | 13節 |
| 起動設定、ファイル、非対話確認 | 14節 |
| 記録データと各画面の関係 | 15節 |
| 必須項目・API索引、問題の切り分け | 16・17節 |

操作だけを試す場合は[メンバー向け操作体験](../examples/masters2025_qual_tour/README.md)、キー・引数の一覧は[OPERATIONS.md](OPERATIONS.md)、目的に合う接続例は[EXAMPLES.md](EXAMPLES.md)を参照してください。

## 1. 用語とコードの役割

- **ケース**: 1組のinファイルとoutファイル。`out`も「読み込む解答ファイル」であり、このアプリの書き込み先ではありません。
- **フレーム**: 表示のために保存する1時点。通常は「初期状態＋各操作の正常終了後」です。番号は0始まりです。
- **動的scalar**: そのフレームの数値・真偽値。位置、収集数、コストなどです。本文で単にscalarと書く場合も、この値を指すことがあります。
- **静的scalar**: ケース内で固定の数値・真偽値。入力の`N`・`T`、コスト係数などです。フレームとは別にケースごとに1回保存します。
- **グリッド**: 長方形の2次元配列。1ケースに0枚でも複数枚でも構いません。
- **観測コールバック**: 配布コードが状態を更新した後に呼ぶ、表示用の記録関数です。

役割は次のように分かれます。

| 名前 | 役割 | ユーザーが用意するもの |
| --- | --- | --- |
| `Problem` | このガイドで使う接続コードの入れ物 | 名前は自由。特別な基底クラスを継承する必要はない |
| `ahcvis::AppConfig` | アプリ共通の表示設定、scalarの定義 | 1個作る。設定は通常既定値で開始できる |
| `ahcvis::Recorder` | 1ケースの履歴を受け取る窓口 | 共通側が用意し、引数`rec`として渡してくれる |
| `ahcvis::FrameBuilder` | まだ保存していない1フレーム | `auto frame = rec.frame()`で作る |
| `ahcvis::MetricId` / `StaticMetricId` / `GridId` | 登録した動的scalar / 静的scalar / グリッドを指定する識別子 | 登録関数の戻り値を保存する。自分で番号を計算しない |
| `ahcvis::run` | ファイル探索、履歴作成、画面、キー操作を起動 | `main`から1回呼ぶ |

`ahcvis::` は共通テンプレートの名前空間です。`detail::` 内部の型・関数は通常のカスタマイズでは使用しません。

## 2. そのまま動く最小の接続例

### 2.1 練習用ライブラリの契約

同梱の `templates/lib.hpp` は配布ライブラリの代役です。本番では対象問題の `lib.hpp` に置き換えます。この練習例に自分でSimを書く必要はありません。

`practice::simulate_observed(in, out, callback)` は、入力と解答を読み、初期状態と各移動後に `callback(state)` を呼び、最後に移動回数を返します。不正な入力・操作では `practice::Invalid` 例外を投げます。`state` は次の値を持ちます。

| フィールド | 型 | 意味 |
| --- | --- | --- |
| `state.board` | `std::vector<std::string>` | 地形。`#`は障害物、`.`は空きセル |
| `state.row`, `state.col` | `int` | 現在位置。初期位置は行0・列0 |
| `state.steps` | `int` | 終了した移動回数 |

### 2.2 完全なプログラム

以下をZIP展開先の `ahc_visualizer.hpp` と同じフォルダに `minimal.cpp` として保存します。scalarを1つ記録する完全な例です。盤面・色・画面サイズ・Page移動幅を設定しなくても動きます。

**コード MINIMAL（ファイル全体）**

```cpp
#include "ahc_visualizer.hpp"
#include "templates/lib.hpp"

struct Problem {
    ahcvis::AppConfig config;
    ahcvis::MetricId steps = config.metric("steps");
    // A: scalar定義を追加する場所

    // B: 全体設定用のProblem()を追加する場所

    void operator()(std::istream& in, std::istream& out,
                    ahcvis::Recorder& rec) const {
        // C: ケースごとの準備を追加する場所
        try {
            const auto score = practice::simulate_observed(
                in, out, [&](const practice::State& state) {
                    auto frame = rec.frame();
                    frame.set(steps, state.steps);
                    // D: このフレームに記録する内容を追加する場所
                    rec.push(std::move(frame));
                });
            // E: 最終評価。変更する例では次の1行を置き換える
            rec.finish(ahcvis::Evaluation::valid(score));
        } catch (const practice::Invalid& error) {
            rec.reject(error.what());
        }
    }
};

int main(int argc, char** argv) {
    Problem problem;
    return ahcvis::run(argc, argv, problem.config, std::ref(problem));
}
```

`[&](const practice::State& state) { ... }` が観測コールバックです。`[&]` によって、その外で用意した `rec` や識別子を使えます。`state`は読むだけにします。

`operator()` は `Problem` を関数のように呼べるようにするC++の書き方です。共通側がケースの各OUTごとに、また再読み込みのたびに、`in`・`out`・`rec`を渡して呼びます。`std::ref(problem)` は同じ `Problem` を参照して使う指定で、この `main` は通常そのまま使えます。

`rec.push(std::move(frame))` が履歴を保存する処理です。`std::move` は内容を共通側へ渡すために必要です。**pushしなければ記録されません。push後のframeは再利用せず、次の時点で新しく作ります。**

### 2.3 コンパイルして起動する

Ubuntu / WSLのbash:

```bash
g++ -std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-expansion-to-defined minimal.cpp -o viewer
./viewer templates/data/in templates/data/out
```

Windows PowerShell、MinGW-w64系GCC:

```powershell
g++ -std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-expansion-to-defined minimal.cpp -o viewer.exe -lshell32
.\viewer.exe templates/data/in templates/data/out
```

Clangは `g++` を `clang++` に変更します。WindowsではMinGW-w64向けのClangを使います。実行にはVT出力対応の端末が必要で、PowerShell ISEは対象外です。通常の閲覧にPythonやRustは不要です。

同梱データは移動回数が多いため、最初は次の小さいファイルでも確認できます。

`in.txt`:

```text
3 4
....
.#..
....
```

`out.txt`:

```text
R
R
D
D
L
L
```

`./viewer in.txt out.txt`（PowerShellは `.\viewer.exe in.txt out.txt`）で起動すると、初期状態を含む7フレームが保存され、`Frame 6/6`、`steps=6`、`Final score: 6`から始まります。`Home`で初期状態、左右で前後移動、`Space`で再生、`q`で終了します。フレームの暫定スコアはまだ設定していないため`provisional=-`です。

### 2.4 何が本当に必須か

| 必要なもの | 最小設定 |
| --- | --- |
| 共通設定 | `ahcvis::AppConfig config;` |
| 履歴を作る関数 | `in`・`out`を読み、`rec`に保存する処理 |
| 表示する時点 | 最低1回の`rec.frame()`と`rec.push(...)` |
| 評価 | 得点を接続できるなら`finish(valid(score))`、未接続なら5節の`finish(unknown())` |
| 起動 | 上記の`main` |

scalarの個数もグリッドの枚数も0にできます。上の例から`steps`の登録と`frame.set`の2行を消し、使わなくなったコールバック引数の名前`state`も省略して`const practice::State&`とすると、警告なしでフレームと正式スコアだけの表示になります。正式スコアがまだ用意できない場合も、架空の0点を入れず`unknown()`を使えます。正常に読み終わったケースでフレームが0件だと生成エラーです。

### 2.5 以降のスニペットを入れる場所

各コード例は、原則として**2.2のMINIMALへ個別に追加**して試します。前の節の機能がすでに追加済みであることは前提にしません。同じ例のA/C/D等はセットで使います。組み合わせるときは、同じグリッドに同じフレームで2回 `frame.grid` しないよう整理してください。

複数例を併用する場合、同じ場所にある`r`・`c`等の宣言は1つにまとめ、別の配列やグリッドIDには別の変数名を付けます。たとえばグリッドをすでに渡していてマーカーだけ足したいなら、11.3節の例から`frame.marker(...)`の呼び出しだけを追加します。

| 記号 | 位置・有効期間 | ここで行うこと |
| --- | --- | --- |
| A | `Problem`のメンバー、`config`の後 | 全ケース共通のscalar登録。`config`より後に宣言する |
| B | `Problem`の中、`operator()`の外 | `Problem()`というコンストラクタで初期設定。複数例の設定は1つのコンストラクタへまとめる |
| C | `operator()`内、`try`の前 | ケースごとのグリッド登録・補助配列・カウンタを準備する |
| D | コールバック内、`frame.set`の後、`push`の前 | `state`からその時点の値を記録する |
| E | 採点関数の戻り値`score`を受け取った後 | 既存の`rec.finish(...)`1行を置き換える |
| F | `operator()`関数全体 | 入出力や通知タイミングを変更する場合の完全な置き換え |

scalarの定義はアプリ全体で共通、グリッドの登録と補助状態はケースごとです。Cの変数は次のケースで新しく作り直されます。グリッドIDを`Problem`のメンバーへ保存して使い回す必要はありません。

例のデータには、シミュレーションから求める値と、表示機能だけを確認するテスト値があります。

| 例 | データの意味 |
| --- | --- |
| 地形・位置・訪問回数・距離 | 練習Simの状態、またはその状態から集計した値 |
| 保存型・小数書式・char32_t・ヒートマップ | 表示の違いを見比べる固定のテスト配列。練習用の地形とは別のグリッド |
| 動的壁・不正評価・記録区間 | 各節に明記した表示動作を試すための例 |

テスト配列の各数値に問題固有の意味はありません。本番では、自分のSimが持つ同じ型・形の配列へ置き換えます。グリッドへ渡す値は「各セルに何を表示するか」、markerへ渡す座標は「どのセルに印を付けるか」です。位置markerを組み合わせるときは、そのグリッドと同じ座標系の位置を使ってください。

## 3. 配布lib.hppへ接続する

この節では、2節の練習用Simを自分の問題へ置き換えます。以下の`*_observed`という名前は、配布関数へ観測通知を加えた入口の例です。共通ヘッダが問題ごとの関数を自動生成するわけではありません。表示項目の登録と記録は2節と同じ形で、静的scalarの詳細は6.3節にあります。

### 3.1 通常の手順

1. 配布コードの入力パーサ、出力パーサ、正式採点入口を確認する。
2. 状態の初期化と、正常な操作の更新が完了した場所を探す。
3. 既存の処理を残して、初期状態と更新後に観測コールバックを呼ぶ。
4. MINIMALのCと `simulate_observed` 呼び出しを、そのパーサ・採点入口へ置き換える。
5. Dで実際の状態の値を記録し、配布コードの最終判定をEへ渡す。

先にscalarを1個だけ接続して元の採点と照合すると、盤面の表示処理を追加する前に更新タイミングを確かめられます。`generate.cpp`や`solve.cpp`はサンプル解の作成用で、この接続作業には不要です。

### 3.2 観測通知を追加する場所

観測関数は、初期状態を作った直後と、各操作の状態更新が完了した直後に呼びます。各Mastersサンプルの `observer.patch` では、配布コードに観測引数と呼び出しを置く位置を確認できます。以下は、その接続方法を示す練習用ヘッダの完全な例です。本番では対象問題の配布コードに観測関数を接続します。

`Observer`は、受け取った関数の型を表すC++のテンプレート引数です。`observe(state)`でその関数を呼び、現在の状態を渡します。入力読み込み・操作処理・採点は配布コードが行い、観測関数は状態を読むだけにします。

**コード OBSERVER_LIB（教材用ヘッダ全体）**

```cpp
#pragma once
#include <istream>
#include <stdexcept>
#include <string>
#include <vector>

namespace teaching {
struct State {
    std::vector<std::string> board;
    int row = 0, col = 0, steps = 0;
};
struct Invalid : std::runtime_error {
    using std::runtime_error::runtime_error;
};

template<class Observer>
int simulate_observed(std::istream& in, std::istream& out, Observer observe) {
    int height = 0, width = 0;
    if (!(in >> height >> width) || height < 1 || width < 1 || height > 100 || width > 100) {
        throw Invalid("invalid size");
    }
    State state;
    state.board.resize(static_cast<std::size_t>(height));
    for (auto& row : state.board) {
        if (!(in >> row) || row.size() != static_cast<std::size_t>(width)) {
            throw Invalid("invalid board");
        }
    }
    observe(state); // 追加: 初期状態の通知
    std::string action;
    while (out >> action) {
        int row = state.row, col = state.col;
        if (action == "U") --row;
        else if (action == "D") ++row;
        else if (action == "L") --col;
        else if (action == "R") ++col;
        else throw Invalid("invalid action");
        if (row < 0 || col < 0 || row >= height || col >= width ||
            state.board[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)] == '#') {
            throw Invalid("invalid position");
        }
        state.row = row;
        state.col = col;
        ++state.steps;
        observe(state); // 追加: 正常な操作が完了した直後
    }
    return state.steps; // 既存の採点結果
}

// 元の呼び出し口も残すなら、何もしないObserverを渡す。
inline int simulate(std::istream& in, std::istream& out) {
    return simulate_observed(in, out, [](const State&) {});
}
} // namespace teaching
```

この教材を `teaching_lib.hpp` としてMINIMALと同じフォルダへ保存し、MINIMALの `#include "templates/lib.hpp"` を `#include "teaching_lib.hpp"` に、3か所の `practice::` を `teaching::` に変更すれば実行できます。

ユーザーが本番で選ぶのは、関数名・Observer引数・通知する情報・通知タイミング・呼び出す最終採点入口です。既存の状態構造体を丸ごと渡しても、盤面・座標・得点などを個別引数で渡しても構いません。

**注意:** 状態を実際に更新する前や、更新途中の不整合なタイミングを無意識に記録しないでください。衝突時の早期return等、正常な状態変化が複数の出口にある場合は通知漏れを確認します。また、詳細計算関数の外側に最終条件の検査がある問題では、その外側の採点入口まで接続します。

### 3.3 文字列を受け取る実際の配布パーサ

`ahcvis::read_all(stream)`は、ストリームの残りを文字列として読みます。入力・出力を文字列で受け取る配布パーサへ渡すための補助関数です。読み終えた同じstreamからもう一度入力を読むことはできません。

次はMasters2025予選の `examples/masters2025_qual/lib.hpp` を使う完全なプログラムです。このヘッダは `compute_score_details_observed` の中で既存の採点・シミュレーションを行います。

- `parse_input(text)`は入力を読みます。
- `parse_output(input,text)`の結果は `is_err()`で失敗を調べ、失敗時の`unwrap_err()`か成功時の`unwrap()`を使います。
- 採点の戻り値は得点・エラー文字列・詳細情報です。
- Observerには盤面、位置、対象の総数、収集数が渡ります。

**コード MASTERS（ファイル全体。MINIMALとは別にコンパイル）**

```cpp
#include "ahc_visualizer.hpp"
#include "examples/masters2025_qual/lib.hpp"

struct Problem {
    ahcvis::AppConfig config;
    ahcvis::StaticMetricId n = config.static_metric("N");
    ahcvis::StaticMetricId m = config.static_metric("M");
    ahcvis::MetricId collected = config.metric("collected");
    ahcvis::MetricId remaining = config.metric("remaining");

    void operator()(std::istream& in, std::istream& out,
                    ahcvis::Recorder& rec) const {
        const auto input = parse_input(ahcvis::read_all(in));
        rec.set_static(n, input.N);
        rec.set_static(m, input.M);
        const auto parsed = parse_output(input, ahcvis::read_all(out));
        if (parsed.is_err()) {
            rec.reject(parsed.unwrap_err());
        }
        const auto [score, error, details] = compute_score_details_observed(
            input, parsed.unwrap().out,
            [&](const auto& cells, const auto& position,
                std::size_t total, std::size_t count) {
                auto frame = rec.frame();
                frame.set(collected, count);
                frame.set(remaining, total - count);
                frame.grid(cells);
                frame.marker(position.first, position.second, "P");
                rec.push(std::move(frame));
            });
        static_cast<void>(details);
        if (!error.empty()) {
            rec.reject(error);
        }
        rec.finish(ahcvis::Evaluation::valid(score));
    }
};

int main(int argc, char** argv) {
    Problem problem;
    return ahcvis::run(argc, argv, problem.config, std::ref(problem));
}
```

このファイルを `masters_viewer.cpp` としてルートに置き、MINIMALと同じフラグでコンパイルします。渡すデータは `examples/masters2025_qual/data/in` と `examples/masters2025_qual/data/out` です。練習用dataとは形式が違います。

**注意:** パーサの戻り値やObserver引数は問題固有です。別の問題でも `is_err()` / `unwrap()` が使えるという共通契約ではありません。例えば他のMasters例では `std::variant` の成功・失敗を調べる形もあります。実際の配布型に合わせてCと呼び出し部分を変更します。

## 4. いつ、どこまで記録するか

問題上の時点と表示用の保存番号は別のものです。まず観測の単位を決め、必要ならターン・段階・イベントを添えます。

### 4.1 初期状態とサブステップ

フレーム番号は保存順です。ライブラリのターン番号と一致させたい場合は、初期状態1回＋各ターン後1回を記録します。1操作に複数の中間段階がある場合は、その段階ごとに通知しても構いません。その場合は元のターン番号や段階をFrameInfoへ記録できます（4.2節）。

`rec.frame_count()`は保存済みフレームの数です。保存間隔1のときは、push前に今作るフレームの0始まりの番号として使えます。保存間隔を広げる場合の元の観測番号には`rec.observation_count()`を使います。問題上の時点と段階は4.2節のFrameInfoへ記録できます。

**コード FRAME_NUMBER_D（Dに追加）**

```cpp
frame.action("Observation " + std::to_string(rec.observation_count()) +
             ": simulator step " + std::to_string(state.steps));
```

この例のObservationは間引き前の通知番号です。PageUp/PageDownが動かすのは、保存済みフレームの数です。Simのターンや実時間へ自動換算する機能はありません。

### 4.2 ターン・処理段階・イベント

保存フレームは表示用の連番です。問題のターンと区別するため、`FrameInfo`に問題上の時点を記録できます。すべて任意で、省略しても2節の最小コードで動きます。

| FrameInfoのフィールド | 型・既定値 | 使い方 |
| --- | --- | --- |
| turn | `optional<int64_t>`、未設定 | ターン、日、注文番号など。初期状態を0にするか等は問題側で決める |
| phase | string、空 | 「搬入後」「移動後」「搬出後」など。その時点が操作前か後かを明確にする |
| event | string、空 | 注目したい出来事。空でないフレームは保存間隔にかかわらず残る |
| final | bool、false | 保存間隔にかかわらず残す末尾状態。正式スコアの設定とは別 |

**コード METADATA_D（2節のDに追加）**

```cpp
frame.info({state.steps, state.steps == 0 ? "初期" : "移動後",
            state.steps == 3 ? "3手完了" : "", false});
```

`frame.info(info)`はそのフレームの情報を設定します。この例は初期状態と移動後を区別し、3手目にイベントを付けます。`turn`は整数で、段階名は任意のUTF-8文字列です。同一ターンに複数フレームを記録して構いません。

- `g`: 保存フレーム番号へ移動します。
- `T`: 保存されている問題上のturnへ移動します。同じturnが複数ある場合は最初の段階へ移動します。未保存のturnはエラー表示になります。
- `{` / `}`: 前／次のイベントへ移動します。見つからない場合は現在位置を維持します。
- `e`: イベント一覧。上下・PageUp/Down・Home/Endで選び、Enterで移動、Escで閉じます。

Frame・Raw・Turn・段階名と再生状態は同じ1行に表示します。暫定スコアは上部のFinal scoreと同じ行に表示します。画面幅に収まらない情報は`m`で折り返して確認できます。イベントと操作説明は内容がある場合だけ次の行に表示します。

画面の`Raw`は、記録APIへ通知した元の観測番号です。Simのターン番号ではありません。`Turn`には明示的に設定した値を表示します。Windowedでも同じ情報が使えます。独立した完成解を並べる問題ではturnを候補番号、phaseを「候補解」として扱えます。採点対象は問題のルールに従って`rec.finish`へ渡してください。

### 4.3 Windowedと記録する長さ

既定は `TimelineKind::Finite` で、初回表示は末尾です。無限動作・周期運動の有限区間を記録する場合は、最初のpush前に `rec.timeline(ahcvis::TimelineKind::Windowed)` とします。初回表示は先頭になり、区分はWINDOW ENDになります。これだけで無限ループが止まるわけではありません。

次は**MINIMALのoperator()全体を置き換える例**です。練習用の有限シミュレーションを最後まで採点しつつ、保存だけを初期状態〜3手目に制限します。in.txt/out.txtの例では4フレーム、正式得点6、初期表示0/3になります。

**コード WINDOW_F（Fとして置き換え）**

```cpp
void operator()(std::istream& in, std::istream& out,
                ahcvis::Recorder& rec) const {
    const std::size_t display_steps = 3;
    rec.timeline(ahcvis::TimelineKind::Windowed);
    try {
        const auto score = practice::simulate_observed(
            in, out, [&](const practice::State& state) {
                rec.check_cancel();
                if (rec.observation_count() >= display_steps + 1) {
                    return; // 記録だけ省略。simulate_observed自体は続く
                }
                auto frame = rec.frame();
                frame.set(steps, state.steps);
                rec.push(std::move(frame));
            });
        rec.finish(ahcvis::Evaluation::valid(score));
    } catch (const practice::Invalid& error) {
        rec.reject(error.what());
    }
}
```

ユーザーが決めるのは「Windowedとして扱うか」「どの状態を何フレーム記録するか」です。表示区間の長さを指定する共通CLIはありません。この例の `display_steps` は接続コード側の変数です。

**注意:** 真の無限運動では無限回simulateするのではなく、配布コードの周期検出・解析結果から有限区間の状態を復元します。Masters2026予選の `Trace` が具体例です。表示区間を短くしても、正式得点の周期解析は最後まで実施します。複数ロボットを個別に解析する場合は、解析順のまま記録せず同じ時刻へ揃えます。

### 4.4 長い補助計算で中断に応答する

通常の記録関数も中断を確認します。フレームを作らずに長く計算する箇所では、途中で `rec.check_cancel()` を呼びます。次は盤面を走査する集計に入れる例です。練習Simの地形は不変なので、空きセル数は最初の通知で1回だけ集計し、静的scalarへ保存します。Cではまだ地形を取得できないため、Dで最初の通知を判別します。

**コード CANCEL_A（Aに追加）**

```cpp
ahcvis::StaticMetricId open_cells = config.static_metric("open_cells");
```

**コード CANCEL_D（Dに追加）**

```cpp
if (rec.observation_count() == 0) {
    std::size_t count = 0;
    for (const auto& row : state.board) {
        rec.check_cancel();
        count += static_cast<std::size_t>(std::count(row.begin(), row.end(), '.'));
    }
    rec.set_static(open_cells, count);
}
```

`check_cancel`には設定値や戻り値はなく、中断要求があると共通側へ制御を戻します。この例のように、ループの適度な粒度で呼びます。対話実行と`--dump`の両方でCtrl+Cの中断要求を扱い、記録関数または`check_cancel()`が要求を確認した時点で終了コード130で終了します。呼び出しのない長い計算の途中では、応答が遅れることがあります。

## 5. スコアとケースの評価

### 5.1 正式スコア・暫定スコア・操作説明

正式スコアはケース全体の評価で、Eの `rec.finish(...)` に渡します。暫定スコアはフレームごとの参考値で、Dの `frame.score(...)` に渡します。片方を設定しても、もう片方は自動では埋まりません。

**コード SCORE_B（Bに追加）**

```cpp
Problem() {
    config.score_options.larger_is_better = false;
    config.score_options.format = ahcvis::MetricFormat::fixed(2);
}
```

**コード SCORE_D（Dに追加）**

```cpp
frame.score(static_cast<double>(state.steps));
frame.action(state.steps == 0
    ? "Initial state"
    : "Move completed: step=" + std::to_string(state.steps));
```

練習用では移動回数を暫定評価としています。本番は配布コードの計算済みコスト等へ置き換えます。正式得点欄でも小数2桁の効果を試す場合は、Eを次に置き換え、doubleを渡します。

**コード SCORE_E（Eを置き換え）**

```cpp
rec.finish(ahcvis::Evaluation::valid(static_cast<double>(score)));
```

このB/D/Eの組み合わせでは、正式得点欄も暫定欄も`6.00`になります。`score_options.format`は、詳細・一覧・カード・`--dump`の得点表示に共通して適用されます。内部の値やソートには表示上の丸めを適用しません。

| 項目 | 最小設定 | 任意設定・効果 |
| --- | --- | --- |
| 正式スコア | `rec.finish(ahcvis::Evaluation::valid(score))` | 全画面と`--dump`で`score_options.format`を適用 |
| 暫定スコア | Dに`frame.score(value)` | 省略は`-`。`score_options.format`を適用 |
| 大小の意味 | 既定は大きいほど良い | `larger_is_better=false`で得点ソートを小さい順にし、A/Bも小さい得点を勝者にする |
| 操作説明 | Dに`frame.action("text")` | 省略は空欄。番号・操作名・引数等を1行で記録 |

`larger_is_better`は得点の計算・符号・初期のケース順を変更しません。一覧で得点ソートの方向を省略した場合の並び順と、A/B比較の勝者判定に使います。`score asc` / `score desc`と明示すればそちらを使います。

**注意:** 得点とは違う書式で表示したい参考値は、個別の書式を指定したscalarとして登録します。正式・暫定スコアにはNaN・無限大を渡せません。未計算なら暫定値は省略、正式評価は`unknown()`にします。actionは幅を超える部分が見切れるため、短い1行にし（日本語も使用可能）、長い分析結果はscalar群で扱ってください。

### 5.2 正式評価を決める

| 状況 | Eで行う処理 | 表示 |
| --- | --- | --- |
| 正常に採点完了 | `finish(Evaluation::valid(score))` | VALID FINAL |
| 全操作は処理したが最終条件違反 | `finish(Evaluation::invalid(message, value_of(score)))` | INVALID FINAL |
| 採点をまだ接続していない | `finish(Evaluation::unknown())` | UNKNOWN FINAL、正式得点`-` |
| 不正操作で途中終了 | 問題箇所で`rec.reject(message)` | INVALID PARTIAL、直前までの履歴 |

表の`Evaluation`・`value_of`は `ahcvis::` 内のものです。`value_of`は整数・double等を共通の `Value` へ変換する補助関数です。`valid`は通常の数値を直接受け取れますが、`invalid`に得点を渡す例では明示的に変換しています。

最終条件違反の表示を試すにはEを次に置き換えます。この例では意図的に失敗扱いにします。

**コード INVALID_E（Eを置き換え）**

```cpp
static_cast<void>(score);
rec.finish(ahcvis::Evaluation::invalid("demo: final condition not satisfied",
                                     ahcvis::value_of(0)));
```

`static_cast<void>(score)`は、この表示例ではライブラリの返した得点を使わないことを示し、未使用変数の警告を避けています。本番では配布コードが返したエラー有無でvalid/invalidを分け、その問題の正式得点を使います。得点が定義されない最終違反なら `invalid("reason")` と第2引数を省略できます。

未接続の例:

**コード UNKNOWN_E（Eを置き換え）**

```cpp
static_cast<void>(score);
rec.finish(ahcvis::Evaluation::unknown());
```

`finish`を呼ばずに正常returnしたケースも現実装ではUNKNOWNとして扱われますが、意図がわかるよう `finish(unknown())` を書くことを推奨します。`finish`後はそのケースへ追加の登録・記録・finishを行いません。

### 5.3 操作途中で止める

MINIMALのDへ次を追加すると、3手目の状態を保存せず止まり、0〜2番の3フレームだけが残ります。

**コード REJECT_D（Dに追加）**

```cpp
if (state.steps == 3) {
    rec.reject("demo: invalid operation at step 3");
}
```

`reject`は例外を投げてそのケースを終了し、共通側が次のケースへ進みます。戻り値ではありません。通常は、配布コードが操作を不正と判定した位置で呼びます。配布ライブラリが専用の例外を使う場合はMINIMALのようにその例外だけをcatchして `rec.reject(error.what())` へ変換します。

**注意:** 未完成でも合法な解答がある問題では、勝手にrejectしません。何が不正かは配布ツールの判定に合わせます。パーサが出力全体を先に検査する方式では、解析段階のエラーまで部分再生できるとは限らず、0フレームのPARTIALになる場合があります。

### 5.4 表示接続のバグと解答の不正を分ける

動的盤面の渡し忘れ、サイズ変更、IDの誤り、範囲外marker等は「生成エラー」です。通常はUNKNOWN PARTIALと診断文を表示し、一覧の生成エラーフィルタで抽出できます。`case_gallery` の `08_error.txt` が例です。

`catch(const std::exception&) { rec.reject(...); }` のように広く捕捉すると、配布コード以外のバグやメモリ不足まで不正解答に変換してしまいます。catchするのは配布コードの不正操作用例外に限定します。メモリ予算超過・メモリ確保失敗・中断はアプリ全体を終了します。

## 6. 動的・静的scalar

数値や真偽値だけで分析する場合、グリッドは不要です。時点ごとに変わる値は動的scalar、ケース内で変わらない値は静的scalarへ記録します。

### 6.1 最小設定と表示書式

必要なのは「登録してIDを受け取る」「各フレームでそのIDへ値を渡す」の2段階です。ラベルと書式は省略できます。次のA/Dをセットで追加すると、stepsに加えて4項目が表示されます。

**コード METRICS_A（Aに追加）**

```cpp
ahcvis::MetricId position_row = config.metric("row");
ahcvis::MetricId distance = config.metric("distance", ahcvis::MetricFormat::fixed(2));
ahcvis::MetricId distance_exp = config.metric("dist_exp", ahcvis::MetricFormat::scientific(4));
ahcvis::MetricId moved = config.metric();
```

**コード METRICS_D（Dに追加）**

```cpp
const double from_start = std::hypot(static_cast<double>(state.row),
                                    static_cast<double>(state.col));
frame.set(position_row, state.row);
frame.set(distance, from_start);
frame.set(distance_exp, from_start);
frame.set(moved, state.steps != 0);
```

`distance`と`dist_exp`は、初期位置 $(0,0)$ から現在位置までの同じ直線距離を異なる書式で表示します。障害物を避ける経路の長さではありません。2.3節の解答の末尾では、それぞれ`2.00`と`2.0000e+00`になります。自分の問題ではID名・ラベル・値を置き換えます。

`moved`は「開始後に1回以上移動したか」です。初期位置へ戻ってもtrueのままです。ラベルを省略したため、この例では登録順が5番目の`v5`になります。

| 項目 | 必須か | 設定方法・既定値 |
| --- | --- | --- |
| IDを保持する変数 | 必須 | `config.metric(...)`の戻り値を`MetricId`へ保存 |
| ラベル | 任意 | 省略・空文字は`v1`、`v2`、… |
| 項目数・順番 | 別設定不要 | `metric`を呼んだ回数・順番で決まる |
| 値 | 表示したいフレームで必要 | `frame.set(id, value)`。省略したフレームでは`-` |
| 書式 | 任意 | 省略は整数を整数、小数を小数点以下3桁で表示 |
| 一覧表示 | 任意 | 第3引数`show_in_list`、既定`true`。6.4節を参照 |

| 書式 | 浮動小数の表示 | 指定する値 |
| --- | --- | --- |
| 省略または`ahcvis::MetricFormat{}` | 固定小数、既定3桁 | 不要 |
| `MetricFormat::integer()` | 小数点以下0桁へ丸める | 不要 |
| `MetricFormat::fixed(n)` | 小数点以下n桁 | nは0〜18、省略時3 |
| `MetricFormat::scientific(n)` | 指数表記、仮数の小数点以下n桁 | nは0〜18、省略時3 |

上表の`MetricFormat`はすべて`ahcvis::MetricFormat`です。**整数型やboolは、fixed/scientificを指定しても通常は整数・true/falseの表示を維持します。** `3.00`と表示したければ`3.0`や`static_cast<double>(value)`を渡します。これは表示だけの設定とは違い、保存する型もdoubleへ変えるので、大きな64bit整数の精度が必要なら整数のまま渡してください。

### 6.2 未設定値、精度、特殊値

`frame.set`は符号付き整数・符号なし整数・浮動小数・boolを受け取ります。文字列はscalarではなく5.1節のactionなどへ入れます。符号付き・符号なし整数はそれぞれ64bitのまま保存し、浮動小数はdoubleとして保存します。

**コード OPTIONAL_A（Aに追加）**

```cpp
ahcvis::MetricId direct_ratio = config.metric("directness", ahcvis::MetricFormat::fixed(4));
ahcvis::MetricId largest = config.metric("uint64max");
```

**コード OPTIONAL_D（Dに追加）**

```cpp
if (state.steps > 0) {
    const int direct_steps = state.row + state.col;
    frame.set(direct_ratio, static_cast<double>(direct_steps) /
                           static_cast<double>(state.steps));
}
frame.set(largest, std::numeric_limits<std::uint64_t>::max());
```

`directness`は「 $\text{初期位置からのマンハッタン距離} \div \text{実際の移動回数}$」です。この練習Simでは初期位置が $(0,0)$、座標が非負なので、距離は`row + col`で求まります。寄り道がなければ1、初期位置へ戻れば0になります。障害物を無視した距離なので、障害物を避ける最短経路の評価ではありません。2.3節の末尾では $2 \div 6$ で`0.3333`です。

0回移動時には割り算ができないため設定せず、初期状態の欄は`-`になります。値を設定しなかった場合に、前フレームの値を引き継ぐことはありません。`uint64max`は64bit整数の精度・表示を確認するための境界値で、シミュレーションの統計量ではありません。

NaN・正負の無限大もscalarには保存でき、`NaN` / `+Inf` / `-Inf`と表示します。未設定とNaNはソートでは欠損値として末尾に置かれます。

表示枠は「ラベル10列＋空白1列＋値10列」、項目間は2列です。幅に応じて横へ並べ、収まらなければ複数行にします。高さにも収まらない場合だけ`j` / `k`でページを切り替えます。この幅自体を変更する設定はありません。長い数値は指数表記などへ切り替わりますが、元の値は保持されます。`m`で幅による省略のない値・ラベルを確認できます。小数の詳細表示にも指定した桁数は適用されます。

**注意:** scalarの定義をCやDで増やしたり、ケースによって登録順を変えたりしないでください。全ケースの一覧でも同じ列として使います。日本語ラベルも使用できます。10列の枠には全角5文字まで入り、長ければ文字を分断せず末尾を`~`で省略します。`m`の詳細では全文を確認できます。

### 6.3 ケースごとに固定のscalarを持つ

入力の`N`・`T`、盤面の縦横、コスト係数など、フレームによらない値には**静的scalar**を使います。「static」はケース内で値が固定という意味で、C++の`static`変数にする指定ではありません。次のケースでは別の値を保存します。

動的scalarとの違いは、登録に`config.static_metric`、記録に`rec.set_static`を使うことです。戻り値は`ahcvis::StaticMetricId`です。動的scalarの`MetricId`とは別の型なので、`frame.set`へ誤って渡すとコンパイル時に気付けます。静的な値を毎フレーム複製する必要はありません。

練習用ライブラリは内部でinを読むため、最初の観測通知で`state.board`から縦横を取り出します。次のA/DをセットでMINIMALに追加してください。グリッドの表示は追加せず、固定値とstepsだけで動きます。

**コード STATIC_METRICS_A（Aに追加）**

```cpp
ahcvis::StaticMetricId input_height = config.static_metric("H");
ahcvis::StaticMetricId input_width = config.static_metric("W");
```

**コード STATIC_METRICS_D（Dに追加）**

```cpp
if (rec.observation_count() == 0) {
    rec.set_static(input_height, state.board.size());
    rec.set_static(input_width, state.board.front().size());
}
```

`rec.frame_count()`は**保存済み**フレームの件数です。Dでは現在の`frame`を作った後でも、`rec.push`前なので最初の通知なら0です。次の通知からは1以上になるため、固定値を再設定しません。練習用ライブラリは空でない盤面を検証してから通知するので、ここでは`front()`が利用できます。

本番の配布パーサを呼び出し側で使える場合は、`input`の読み取り直後、最初の`rec.push`より前に`rec.set_static(id, input.N)`等を呼ぶ方が簡単です。3.3節の完全なMasters例がこの形です。出力のパースより前に記録しておけば、解答の読み取りに失敗してフレームが0件でも、読み取り済みの入力パラメータを確認できます。

| 項目 | 必須か | 設定方法・既定値 |
| --- | --- | --- |
| 定義とID | 必須 | Aで`config.static_metric(...)`の戻り値を`StaticMetricId`へ保存 |
| ケースの値 | 表示するなら必要 | C、または最初のDで`rec.set_static(id, value)` |
| ラベル | 任意 | 省略・空文字なら静的scalarの登録順で`p1`、`p2`、… |
| 書式 | 任意 | 第2引数に`MetricFormat`。6.1節と同じ、既定は整数・小数点以下3桁 |
| 個数・順番 | 別設定不要 | `static_metric`を呼んだ回数・順番で決まる |
| 一覧に出すか | 任意 | 第3引数`show_in_list`。既定`true`、詳細は6.4節 |
| 未設定の値 | 記録不要 | `-`。別ケースの値は引き継がない |

詳細画面では、ケース名と正式スコアの下に`Case parameters`として表示します。その下がフレーム番号・操作説明、`Frame scalars`、グリッドです。静的scalarの定義が0個なら固定値の欄は作りません。固定値も10列＋10列で折り返し、多い場合は`J` / `K`（Shift+j / Shift+k）でページを切り替えます。動的scalarは小文字の`j` / `k`です。`m`なら両方のラベルと値を詳細表示できます。

**注意:** 値は最初の`rec.push`後や`rec.finish`後には設定できません。毎フレーム変わる値は動的scalarにしてください。保存型・NaN・無限大・表示書式の扱いは6.2節と同じです。静的scalarだけのケースも、正常に表示を開始するには1件以上のフレームが必要です。MINIMALから動的scalarの登録・記録を削っても、`rec.frame()`と`rec.push(...)`は残してください。

### 6.4 一覧に出すscalarを選ぶ

登録関数の引数は、静的・動的とも **ラベル、書式、一覧表示の有無** の順です。第3引数を`false`にすると、数値表と比較カードからその項目を省きます。省略すれば`true`です。詳細画面と`m`には常に全項目を表示するため、一時的な分析値も確認できます。

次のA/DはMINIMALへセットで追加する独立した例です。6.3節のスニペットを先に入れる必要はありません。H・colは一覧にも表示し、W・rowは詳細でのみ確認する設定です。

**コード LIST_METRICS_A（Aに追加）**

```cpp
ahcvis::StaticMetricId case_h = config.static_metric("H");
ahcvis::StaticMetricId case_w = config.static_metric("W", {}, false);
ahcvis::MetricId current_col = config.metric("col");
ahcvis::MetricId current_row = config.metric("row", {}, false);
```

**コード LIST_METRICS_D（Dに追加）**

```cpp
if (rec.observation_count() == 0) {
    rec.set_static(case_h, state.board.size());
    rec.set_static(case_w, state.board.front().size());
}
frame.set(current_col, state.col);
frame.set(current_row, state.row);
```

`{}`は「既定の書式」を渡す指定です。書式も選ぶなら、第2引数を`ahcvis::MetricFormat::fixed(2)`などに置き換えます。第3引数は個々の項目に指定でき、静的項目だけ・動的項目だけ・全項目を非表示にすることもできます。第3引数を省略した項目は一覧に表示されます。

| 表示場所 | 値・順番・非表示指定の効果 |
| --- | --- |
| ケース詳細 | 固定値 → フレーム情報・操作説明 → 動的値 → グリッド。非表示指定によらず全項目を表示 |
| 数値表 | ケース名・妥当性・完了区分・正式得点 → 一覧表示する静的scalar → 一覧表示する動的scalar |
| 比較カード | ケース名・正式得点などの見出し → 一覧表示するscalar（静的が先）→ 末尾のグリッド |
| `m` | 静的と動的を分け、非表示の項目も含めて表示。静的は`p1`、動的は`1`から番号を付ける |

A/B比較の数値表では、静的scalarごとに**読み込み済みの全ケース**でA/Bの値を比較します。すべてのケースで一致する項目は共通の1列、1件でも異なる項目は全行で`A:`・`B:`の2列です。片側だけ未設定の場合も異なるとみなし、未設定側を`-`で表示します。両側とも未設定なら一致として扱います。動的scalarは常にA/Bの2列です。

比較には表示で丸める前の数値を使い、64bit整数の差も保持します。整数の`1`と浮動小数の`1.0`は同じ値で、NaN同士も同一扱いです。未設定とNaNは区別します。検索・絞り込み・並べ替えでは列構成を変えず、`r`・`R`による再読み込みが成功すると判定し直します。`--case`で1件だけ読み込んだ場合は、その1件が判定対象です。`m`の詳細では列構成にかかわらず両側の値を確認できます。

静的同士・動的同士はそれぞれ登録順です。動的値は一覧・カードでは**保存した末尾フレーム**の値を使います。幅や高さに収まらなければ`u` / `o`で一覧のscalarページを切り替えます。非表示の項目は列幅やページ数を消費しません。盤面のあるカードにもscalarが付きます。

**注意:** これは登録時に決める全ケース共通の表示設定です。閲覧中に項目の表示を切り替えるチェックボックスはありません。非表示でも記録とメモリ使用は続き、ソートの対象にも指定できます。ソート番号は表示列番号ではなく登録順です。静的scalarは`p1 asc`、動的scalarは`1 desc`のように入力し、番号は`m`で確認してください。静的scalarを追加しても、既存の動的scalarの番号や既定ラベル`v1`等は変わりません。

## 7. グリッドを記録する

最初は1枚を既定設定で記録し、必要になったら名前・静的データ・複数枚へ進めます。サイズは最初に渡した配列から決まります。

### 7.1 最小設定

MINIMALのDに次の1行を追加するだけです。グリッド名・サイズ・セル幅は省略できます。

**コード GRID_D（Dに追加）**

```cpp
frame.grid(state.board);
```

`state.board`がコピーされ、最初のグリッドとして名前`grid`で登録されます。練習用の地形は不変ですが、この方法は各フレームで配列を保存する「動的グリッド」の使い方です。位置はまだ表示しないので、11.3節の`frame.marker(...)`だけを足します。地形を1回だけ保存する方法は7節です。

自分の盤面へ置き換える場合、渡せる代表的な型は次のとおりです。

| 配列 | 表示 |
| --- | --- |
| `std::vector<std::vector<int>>`等の整数行列 | セルごとの数値 |
| `std::array<std::array<double,W>,H>`等の数値行列 | セルごとの小数 |
| `std::vector<std::string>` | 1セル1個のchar文字 |
| `std::vector<std::u32string>` | 1セル1個のchar32_t。通常の日本語はそのまま、未対応文字は`U+...`表記 |
| boolを要素とする2次元配列 | 0/1の数値盤面 |
| 構造体・tuple・pair等の2次元配列 | 型付きformatterが必須。8.1節から8.4節 |

固定長のC配列も直接渡せます（9.3節）。1次元の連続配列には9節のGridViewを使います。

数値グリッドの例として、**各マスの訪問回数**を表示します。地形と同じ縦横の配列を用意し、現在いるマスのカウントを増やして、その配列を渡します。

練習用ライブラリの`state.board`は文字の地形なので、訪問回数は表示側の補助配列`visit_counts`で集計します。移動処理はライブラリに任せます。MINIMALのCにNUMERIC_Cを追加し、DにはGRID_Dの代わりにNUMERIC_Dを追加してください。この2つをセットで使います。

**コード NUMERIC_C（Cに追加）**

```cpp
std::vector<std::vector<int>> visit_counts;
```

**コード NUMERIC_D（GRID_Dの代わりにDへ追加。NUMERIC_Cも必要）**

```cpp
if (visit_counts.empty()) {
    visit_counts.assign(state.board.size(),
                        std::vector<int>(state.board.front().size(), 0));
}
const auto r = static_cast<std::size_t>(state.row);
const auto c = static_cast<std::size_t>(state.col);
++visit_counts[r][c];
frame.grid(visit_counts);
```

`visit_counts[r][c]`が盤面の行r・列cに表示する数値です。行・列は0始まりです。`state.row`と`state.col`は更新する配列要素を選ぶために使っており、座標値そのものをセルの値として渡しているわけではありません。`std::size_t`への変換は、int型の座標を配列の添字の型に合わせるためです。

Cで宣言することで、同じケースの通知間ではカウントを保持し、次のケースでは空の配列から作り直します。最初の通知時にだけ、検証済みの空でない`state.board`から縦横を取得して全セルを0で初期化します。その後、初期状態を含む各通知で現在のマスを1増やします。初期位置の $(0,0)$ は最初から1、右へ進むと $(0,1)$ が1、左へ戻ると $(0,0)$ が2になります。訪れていないマスは0です。

この例で渡すグリッドは訪問回数だけです。移動回数はMINIMALの`steps`欄に表示されます。現在位置を盤面上で示したい場合は、11.3節の`frame.marker(...)`の呼び出しだけを追加します。同節の`frame.grid(state.board)`は追加しません。地形も別のグリッドとして確認したい場合は7.5節の例を使います。数値0だけでは障害物と未訪問の空きマスを区別できません。

自分のSimがすでに各マスの高さ・訪問回数・配置番号などの数値配列を持っているなら、この補助集計は不要です。その2次元配列を`frame.grid(...)`へ渡す1行だけで表示できます。

### 7.2 サイズと型の条件

| ユーザーが用意するもの | 条件 |
| --- | --- |
| セルの値 | 整数・浮動小数・bool・char・char32_t、またはformatterを登録したコピー可能な値型 |
| 行・列 | それぞれ1以上。全行の列数が同じ長方形 |
| 同一グリッドの時系列 | 同じケースの全フレームで形状と保存型を統一 |
| 毎フレームの盤面 | 動的グリッドは必ず各フレームで1回渡す |

サイズはデータから取得するため、別途H/Wを登録する必要はありません。別のケースなら同名グリッドのサイズが違っても構いません。配列は `frame.grid` の呼び出し中にコピーされるため、その後に元配列を変更・破棄しても保存済み履歴は変わりません。

**注意:** 空行列・長さの違う行・途中の型変更は生成エラーです。座標を表す点のリストを自動で2次元配置する機能ではありません。盤面に向かない問題はscalarだけで接続できます。

### 7.3 名前を付ける

名前付きグリッドはCで登録し、返ったIDをDで指定します。UIの `[` / `]` による切り替えや、ケース間の同名比較にその名前を使います。

**コード NAMED_C（Cに追加）**

```cpp
const auto terrain = rec.add_grid("terrain");
```

**コード NAMED_D（Dに追加）**

```cpp
frame.grid(terrain, state.board);
```

必須なのは名前と毎フレームのデータだけです。グリッドのIDを省略する `frame.grid(board)` 等は、**名前に関係なく最初に登録したグリッド**を対象にします。複数枚ではIDを明示すると取り違えを防げます。

### 7.4 地形を1回だけ保存する

静的グリッドは、全フレームで同じ地形・目標画像・固定表を表示するときに使います。各フレームではmarkerだけを変えられます。

**コード STATIC_C（Cに追加）**

```cpp
const auto terrain = rec.add_grid("terrain");
bool first = true;
```

**コード STATIC_D（Dに追加）**

```cpp
if (first) {
    rec.set_static_grid(terrain, state.board);
    first = false;
}
frame.marker(terrain, static_cast<std::size_t>(state.row),
             static_cast<std::size_t>(state.col), "P");
```

この教材では盤面を初期コールバックの `state` から得るため、最初のpushより前に1回だけ保存しています。入力パーサから先に盤面を取り出せる本番コードなら、Cで `rec.set_static_grid(id, input.board)` を行う形にもできます。

**注意:** 静的な盤面へ `frame.grid` を重ねることはできません。動的版のGRID_D/NAMED_Dは追加しないでください。地形を静的にしたときも、マーカーは各フレームに記録します。前フレームからは引き継がれません。

### 7.5 静的な地形と動的な訪問回数を分ける

2枚を同時に登録する、完結した追加例です。1画面で重ねるのではなく、`]`で切り替えます。

**コード MULTI_C（Cに追加）**

```cpp
const auto terrain = rec.add_grid("terrain");
const auto visits = rec.add_grid("visits");
bool first = true;
std::vector<std::vector<int>> counts;
```

**コード MULTI_D（Dに追加）**

```cpp
if (first) {
    rec.set_static_grid(terrain, state.board);
    counts.assign(state.board.size(), std::vector<int>(state.board[0].size(), 0));
    first = false;
}
const auto r = static_cast<std::size_t>(state.row);
const auto c = static_cast<std::size_t>(state.col);
++counts[r][c];
frame.grid(visits, counts);
frame.marker(terrain, r, c, "P");
frame.marker(visits, r, c, "P");
```

| 指定項目 | 最小設定・条件 |
| --- | --- |
| グリッド名 | ケース内で重複しない名前。比較するケース間では同じ意味の名前を使う |
| 登録するタイミング | 全グリッドを最初のpushより前に登録 |
| 静的データ | `set_static_grid`を最初のpush前に1回 |
| 動的データ | 各フレームで全動的グリッドを渡す |
| 表示設定 | 省略時は`config.grid_defaults`。個別指定は10節 |

**注意:** ケース間の比較は登録順ではなく名前で行います。同名グリッドがないケースには `No grid named ...` と表示し、別名グリッドを代用しません。登録済みのグリッドを途中で追加・削除・非表示にする機構はありません。

## 8. 構造体・tupleをセルにする

表示したい情報が複数あるセルは、元の型のまま記録できます。数値盤面と異なり、文字列へ変換するformatterの登録が必須です。

### 8.1 構造体をそのまま保存・表示する

構造体の配列も`frame.grid(id, 配列)`で記録できます。数値配列への変換は不要です。その代わり、グリッドを登録する前に`options.set_cell_formatter<要素型>(表示関数)`を必ず指定します。表示関数は保存済みの要素を`const 要素型&`で受け取り、`std::string`を返します。

次は「地形と訪問回数」を1つのセルに持つ完全な追加例です。MINIMALへC/Dをセットで追加してください。Cellの定義・表示設定・配列の準備を全て含みます。初期位置も1回に数えます。

**コード COMPOSITE_C（Cに追加）**

```cpp
struct Cell {
    char terrain = '.';
    int visits = 0;
};
auto options = config.grid_defaults;
options.cell_height = 2;
options.set_cell_formatter<Cell>([](const Cell& cell) {
    return std::string(1, cell.terrain) + "\nn=" + std::to_string(cell.visits);
});
const auto cells_id = rec.add_grid("cells", options);
std::vector<std::vector<Cell>> cells;
```

**コード COMPOSITE_D（Dに追加。COMPOSITE_Cも必要）**

```cpp
if (cells.empty()) {
    cells.assign(state.board.size(), std::vector<Cell>(state.board.front().size()));
    for (std::size_t r = 0; r < cells.size(); ++r) {
        for (std::size_t c = 0; c < cells[r].size(); ++c) {
            cells[r][c].terrain = state.board[r][c];
        }
    }
}
++cells[static_cast<std::size_t>(state.row)][static_cast<std::size_t>(state.col)].visits;
frame.grid(cells_id, cells);
```

上段に地形、下段に`n=訪問回数`が表示されます。初期状態の $(0,0)$ は上段`.`・下段`n=1`、障害物は上段`#`・下段`n=0`です。改行は表示関数が返す文字列の`\n`、表示する行数は`cell_height=2`で指定します。幅を省略すると10列になります。

自分のSimがすでに構造体の盤面を持っているなら、上の補助配列の初期化・集計は不要です。Cでその要素型のformatterを登録し、Dで`frame.grid(cells_id, state.board)`と渡すだけです。名前を省略したい場合は、Bの`config.grid_defaults`に同じformatterを設定すれば、Dは`frame.grid(state.board)`にできます。この場合、要素型はBからも見える場所で定義します。

| 指定するもの | 必要性・契約 |
| --- | --- |
| `set_cell_formatter<T>(fn)` | 必須。Tは配列の要素型そのもの。constや参照は付けない |
| fnの引数 | 最小は`const T&`。座標も使う場合は`const T&, std::size_t row, std::size_t col`の3引数も可 |
| fnの戻り値 | `std::string`、またはそれへ変換できる文字列。改行可 |
| 盤面 | 各フレームの`frame.grid`、または初回だけの`rec.set_static_grid`。静的版の手順は7.4節 |
| セル幅・高さ | 任意。ただし複数行を見せるには高さを指定する |
| 比較演算子 | 不要。構造体の`operator==`を用意する必要はない |

**保存と表示のタイミング:** 記録時に、文字列だけへ変換するのではなく構造体そのものをコピーして保持します。formatterは後の描画・差分確認・セル詳細でも呼ばれます。元の盤面を変更・破棄しても、保存済み要素は残ります。ただし参照先まで独立するかは要素のコピー処理によります。8.4節を参照してください。

**注意:** 数値用の`options.formatter`と、ここで使う`set_cell_formatter<T>`は別の設定です。構造体を数値用formatterへ渡すことはできません。型付きformatterを優先して使い、`options.format`による数値書式も自動適用しません。必要な小数書式は表示関数内で指定します。formatterには、後で消えるローカル変数や現在のSimを参照キャプチャせず、受け取った保存済み要素と座標から表示を決めてください。呼び出し回数や外部の可変状態によって結果が変わる関数は使いません。

### 8.2 構造体の差分強調・色分け・詳細

`x`による差分強調は、前フレームと現在フレームの**formatterが返す文字列全体**を比較します。セル幅や表示行数による切り詰め前の比較です。非表示のメンバーだけが変わった場合や、小数の丸め後の文字列が同じ場合は強調されません。数値型のグリッドでは保存した数値を比較します。

構造体には代表となる数値を自動で選びません。ヒートマップやpaletteを使う場合だけ、`set_cell_color_value<T>(fn)`で色に使う値を取り出します。fnは`const T&`を受け取り、整数・浮動小数・bool、または`ahcvis::Value`を返します。表示文字列の内容や差分の比較方法は変わりません。

**コード COMPOSITE_COLOR_C（COMPOSITE_Cのrec.add_gridの直前に追加）**

```cpp
options.set_cell_color_value<Cell>([](const Cell& cell) {
    return cell.visits;
});
options.heatmap = true;
```

これで訪問回数によるヒートマップになります。11節の`range`・`zero_center`も使え、範囲は取り出した値から全ケース・全フレームで集計します。paletteを使う場合は整数またはboolを返し、その値に色を登録します。値を取り出す関数がなければ、heatmapやpaletteを設定しても構造体の数値色分けは行いません。NaN・無限大の扱いは通常の数値グリッドと同じです。

`i`のセル詳細では、formatterの全文を確認できます。色用の関数を指定した場合は`color value`も表示します。構造体の全メンバーを自動列挙する機能ではないため、確認したい項目はformatterに含めてください。マーカー・壁・スクロール・一覧カードは使えます。

### 8.3 tuple・pairを要素にする

次は8.1節と同じ「地形と訪問回数」を`std::tuple<char, int>`にした独立した追加例です。COMPOSITE_C/Dと重ねず、このC/DをMINIMALへ追加します。`std::get<0>`が地形、`std::get<1>`が訪問回数です。番号はtupleの型の並びに対応します。

**コード TUPLE_C（Cに追加）**

```cpp
using Cell = std::tuple<char, int>;
auto options = config.grid_defaults;
options.cell_height = 2;
options.set_cell_formatter<Cell>([](const Cell& cell) {
    return std::string(1, std::get<0>(cell)) + "\nn=" + std::to_string(std::get<1>(cell));
});
const auto cells_id = rec.add_grid("cells", options);
std::vector<std::vector<Cell>> cells;
```

**コード TUPLE_D（Dに追加。TUPLE_Cも必要）**

```cpp
if (cells.empty()) {
    cells.assign(state.board.size(), std::vector<Cell>(state.board.front().size()));
    for (std::size_t r = 0; r < cells.size(); ++r) {
        for (std::size_t c = 0; c < cells[r].size(); ++c) {
            cells[r][c] = {state.board[r][c], 0};
        }
    }
}
++std::get<1>(cells[static_cast<std::size_t>(state.row)][static_cast<std::size_t>(state.col)]);
frame.grid(cells_id, cells);
```

2項目なら、TUPLE_Cの型を`using Cell = std::pair<char, int>;`へ変更するだけで他の行はそのまま使えます。構造体・tuple・pairとも、9節の`GridView::row`や`GridView::from`にも対応します。同じグリッドの途中で構造体からtupleへ変えることはできません。サイズが同じ型でも、別の型なら不一致として診断します。

### 8.4 vector等を持つ要素とメモリ予算

整数や固定長配列だけの構造体なら、formatter以外の追加設定は不要です。`sizeof(T)`とセル配列の容量は共通側で計上します。

要素自体が標準のstring・vector・array・tuple・pair・optionalなら、その組み合わせの動的領域も自動で見積もります。一方、**独自構造体のメンバーは自動列挙できません。** stringやvector等を持つ独自構造体では、`set_cell_extra_bytes<T>(fn)`で追加領域のバイト数を指定します。

次は各セルに訪問時点のリストを持つ例です。初期位置には0、1手目に訪れたセルには1を記録します。C/DをMINIMALへ追加してください。

**コード OWNED_C（Cに追加）**

```cpp
struct VisitLog {
    std::vector<int> turns;
};
auto options = config.grid_defaults;
options.set_cell_formatter<VisitLog>([](const VisitLog& cell) {
    std::string text;
    for (int turn : cell.turns) {
        if (!text.empty()) text += ',';
        text += std::to_string(turn);
    }
    return text.empty() ? "-" : text;
});
options.set_cell_extra_bytes<VisitLog>([](const VisitLog& cell) {
    return ahcvis::dynamic_bytes(cell.turns);
});
const auto logs_id = rec.add_grid("visits", options);
std::vector<std::vector<VisitLog>> logs;
```

**コード OWNED_D（Dに追加。OWNED_Cも必要）**

```cpp
if (logs.empty()) {
    logs.assign(state.board.size(), std::vector<VisitLog>(state.board.front().size()));
}
logs[static_cast<std::size_t>(state.row)][static_cast<std::size_t>(state.col)].turns.push_back(state.steps);
frame.grid(logs_id, logs);
```

この例ではvectorの通常のコピーが内部の整数も複製するため、後からturnsへ追加しても過去フレームのリストは変わりません。表示幅に収まらないリストは`i`で全文を確認できます。

| 指定・補助関数 | 意味 |
| --- | --- |
| `set_cell_extra_bytes<T>(fn)` | `const T&`から、要素本体に含まれない所有領域のバイト数をsize_tで返す。`sizeof(T)`を足さない |
| `ahcvis::dynamic_bytes(value)` | 上記の標準型の追加領域を再帰的に計算する。独自構造体自体に対しては0 |
| 独自構造体の複数メンバー | 各所有メンバーのdynamic_bytesを合計して返す。さらに独自型を含む場合も、その中の所有領域を計上する |
| stringの見積もり | 小さい文字列の内部保持も含めて保守的に計算するため、実使用量より大きい場合がある |

保存前に元要素の見積もりで予算を確認し、コピー後の容量でも確認します。元vectorに大きな未使用capacityがある場合は、保守的な事前検査により停止することがあります。予算は保存データの概算で、allocatorの管理領域やユーザー関数のキャプチャ等を含むプロセス全体の厳密な上限ではありません。

**注意:** ポインタ・参照・string_view・span・shared_ptr等の参照先は、通常のコピーでは独立しません。それらをメンバーに持つ場合は、履歴が元のSimや破棄されたメモリを参照しないよう、所有する値へ変換するか、独立したコピーを作るコピーコンストラクタが必要です。生ポインタ自体をセル型に指定することはできません。コピー不能な型も対象外です。独自コピー処理を除き、通常はstring/vector等の値として所有する形にします。

`examples/composite_cells/problem.cpp`では、構造体、列ごとの集計tuple、vectorを持つ構造体、静的pairの4グリッドを切り替えられます。入力と解答は障害物のある盤面を貪欲に全域探索した実データです。

## 9. 配列の形と座標を合わせる

配布Simの配列を使い、表示のためだけの詰め直しを減らします。固定サイズの配列は直接、1次元配列はGridView、可変長の列はpaddingを使います。

### 9.1 1行に並べる

例として、**元の盤面の列ごとの訪問回数**を1行に表示します。列数と同じ長さの配列をCに用意し、Dで現在いる列を1増やします。このC/Dをセットで使います。

**コード ROW_C（Cに追加）**

```cpp
std::vector<int> column_visits;
```

**コード ROW_D（Dに追加。ROW_Cも必要）**

```cpp
if (column_visits.empty()) {
    column_visits.assign(state.board.front().size(), 0);
}
++column_visits[static_cast<std::size_t>(state.col)];
frame.grid(ahcvis::GridView::row(column_visits));
```

初期位置も1回に数えます。2.3節の解答では最初は`1, 0, 0, 0`、末尾は`2, 2, 3, 0`です。表示する1行は元の盤面の全行を集計した結果で、元の地形の1行目ではありません。`state.row`をそのままmarkerの行へ使うこともできません。

Simがすでに1次元配列を持っていれば、集計用のCとDの初期化・加算は不要で、`frame.grid(ahcvis::GridView::row(配列))`の1行が最小設定です。必要なのは空でない連続配列だけです。幅は要素数、高さは1になります。`std::array`、通常の`std::vector`などが使えます。名前付きなら `frame.grid(id, ahcvis::GridView::row(配列))`です。

### 9.2 行優先のフラット配列を $H \times W$ にする

7.1節と同じ**各マスの訪問回数**を、ここでは1次元配列に保存します。NUMERIC_C/Dは追加せず、次のC/DだけをMINIMALへ追加します。

**コード FLAT_C（Cに追加）**

```cpp
std::vector<int> flat_visits;
```

**コード FLAT_D（Dに追加。FLAT_Cも必要）**

```cpp
const auto height = state.board.size();
const auto width = state.board.front().size();
if (flat_visits.empty()) {
    flat_visits.assign(height * width, 0);
}
const auto r = static_cast<std::size_t>(state.row);
const auto c = static_cast<std::size_t>(state.col);
++flat_visits[r * width + c];
const auto view = ahcvis::GridView::from(flat_visits, height, width);
frame.grid(view);
```

`GridView::from(flat_visits, height, width)`は、配列の型を自動で判定し、コピーせず一時的に参照する指定です。要素`flat_visits[r * width + c]`をセル`(r,c)`の値として読みます。`r * width + c`は保存先の添字であり、表示する数値ではありません。この例で表示する値は訪問回数で、7.1節と同じ表示になります。初期位置も1回に数えます。

Simがすでにフラット配列を持っていれば補助集計は不要で、最後の`view`作成と`frame.grid(view)`の2行だけで表示できます。ユーザーが指定するのは配列・高さ・幅だけで、要素数を`height * width`と一致させます。std::vector、std::array、C配列、const付き・なしのstd::spanに対応します。高さと幅は両方1以上です。

**注意:** view自体は配列を所有しません。`frame.grid(view)`が終わるまでは元配列を生存させます。それ以降は履歴側にコピー済みです。`std::vector<bool>`は通常の連続配列ではないため、このrow/fromの入力には使えません。0/1の `std::vector<std::uint8_t>` 等へ変換してください。

`row`にもC配列を直接渡せます。`std::vector<bool>`の2次元配列そのものは通常の`frame.grid`で扱えますが、連続領域を要求するGridViewには渡せません。

### 9.3 固定長C配列をそのまま記録する

`int board[H][W]`のようにコンパイル時に縦横が決まる2次元配列も、`frame.grid(board)`へ渡せます。`vector<vector<int>>`への詰め直しは不要です。`std::array`、`vector`、`GridView`と同様、記録時点のセルがコピーされるため、その後で元配列を更新しても保存済みの盤面は変わりません。

この最小例は2行3列の訪問回数を記録します。初期位置 $(0,0)$ から、 $(0,1) \to (1,1) \to (1,2)$ へ進む固定の教材です。IN/OUTファイルは起動時に必要ですが、内容は使用しません。実問題では、このループを配布Simからの観測通知に置き換え、Simが持つ配列を渡します。

**コード RAW_ARRAY_MINIMAL（独立したファイル全体）**

```cpp
#include "ahc_visualizer.hpp"

int main(int argc, char** argv) {
    ahcvis::AppConfig config;
    auto build = [](std::istream&, std::istream&, ahcvis::Recorder& rec) {
        int visits[2][3]{};
        const std::array<ahcvis::CellPosition, 4> route{{
            {0, 0}, {0, 1}, {1, 1}, {1, 2}
        }};
        for (const auto position : route) {
            ++visits[position.row][position.col];
            auto frame = rec.frame();
            frame.grid(visits);
            frame.marker(position.row, position.col);
            rec.push(std::move(frame));
        }
        // 配布採点器へ接続していない教材なので正式得点は未評価。
        rec.finish(ahcvis::Evaluation::unknown());
    };
    return ahcvis::run(argc, argv, config, build);
}
```

最低限必要なのは配列と`frame.grid`です。名前、縦横の別登録、セル幅、scalar、暫定スコア、マーカーは必須ではありません。この例では現在位置を示すためマーカーだけ加えています。

`grid_as<T>`・`set_static_grid`・`padded_rows`・`padded_columns`・`WallGrid::from_down_right`も固定長配列を受け取れます。構造体やtupleの配列では8.1節と同じ型付きformatterが必要です。C配列も同じID内では縦横と要素型を固定します。`char board[][W]`を文字列で初期化した場合、終端の`\0`も配列の1要素なので幅に含まれます。文字列の長さだけを盤面幅にしたい場合は`vector<string>`等を使用してください。

### 9.4 可変長配列を固定サイズへ詰める

記録グリッドの縦横は同じID内で固定です。箱の山や車両列など、長さが変化するデータはヘルパーで固定サイズの`vector<vector<optional<T>>>`へ変換できます。空いた場所はnulloptなので、値0と区別できます。

| 呼び方 | 配置 |
| --- | --- |
| `padded_rows(rows,H,W,Align::Begin)` | 入力の各配列を1行として左詰め。Beginは省略可 |
| `padded_rows(rows,H,W,Align::End)` | 各行を右詰め |
| `padded_columns(columns,H,W,Align::End,true)` | 各配列を1列として下詰めし、入力の先頭を底にする。最後の2引数は省略可 |
| `padded_columns(columns,H,W,Align::Begin,false)` | 上詰めし、入力順を上から下へ表示 |

H/Wは1以上で、全履歴で収まる値をユーザーが指定します。大きさを超えた場合は切り捨てずエラーになります。戻り値は所有配列です。`GridView`のような借用ビューではありません。

optionalセルにはformatterが必要です。`padded_options<T>(formatter)`を使うと、値があるセルだけ指定したformatterを呼び、空白セルは空文字になります。空の`std::function`やnullの関数ポインタをformatterとして渡すと、その場で設定エラーになります。数値型なら色に使う値も設定され、文字列等の追加所有メモリも見積もります。通常のGridOptions同様、これをグリッド登録前に渡します。

次は機能確認用の完全なプログラムです。箱の山2本のうち、箱20を左から右へ移した前後を記録します。IN/OUTの内容は使わない固定の教材です。実際のファイルから箱をシミュレーションする接続は`examples/ahc026/problem.cpp`にあります。

**コード PADDING_MINIMAL（独立したファイル全体）**

```cpp
#include "ahc_visualizer.hpp"
int main(int argc, char** argv) {
    ahcvis::AppConfig config;
    return ahcvis::run(argc, argv, config,
        [](std::istream&, std::istream&, ahcvis::Recorder& rec) {
            auto options = ahcvis::padded_options<int>([](int box) { return std::to_string(box); });
            options.cell_width = 3;
            const auto horizontal = rec.add_grid("山ごとの箱（左が底）", options);
            const auto vertical = rec.add_grid("箱の山", options);
            std::vector<std::vector<int>> stacks{{10, 20}, {30}};
            for (int step = 0; step < 2; ++step) {
                if (step) { stacks[0].pop_back(); stacks[1].push_back(20); }
                auto frame = rec.frame();
                frame.info({step, step == 0 ? "初期" : "移動後", "", step == 1});
                frame.grid(horizontal, ahcvis::padded_rows(stacks, 2, 3));
                frame.grid(vertical, ahcvis::padded_columns(stacks, 3, 2));
                rec.push(std::move(frame));
            }
            rec.finish(ahcvis::Evaluation::unknown());
        });
}
```

空ファイル2つをIN/OUTとして渡せば動きます。`]`で縦の山へ切り替え、Home/Endで移動前後を比較できます。構造体の配列にも使えます。その場合は`padded_options<Cell>([](const Cell& cell){ ... })`のformatterで、表示するメンバーを選びます。構造体内部の独自所有領域は、8.4節と同様に追加見積もりを指定してください。

### 9.5 左下原点と1始まり座標

`GridOptions.reverse_rows=true`にすると、保存した`board[y][x]`のyが大きい行を画面上に表示します。データは反転コピーせず、座標ラベル、壁、マーカー、変更セルを一緒に反転描画します。セル詳細の`i`には保存データのrow/colを指定します。既定はfalseです。

`Coordinates{H,W,base}`は問題の座標から0始まりの保存座標へ変換します。baseは省略時0、指定可能値は0か1です。`row_col(row,col)`は行列順、`xy(x,y)`はXY順で受け取ります。戻り値は`CellPosition{row,col}`です。範囲外や負の座標はsize_tへの変換前に検出します。

以下は、1始まりのXY座標で右へ1、上へ1と歩く固定の表示教材です。入力内容は使いません。

**コード COORDINATE_MINIMAL（独立したファイル全体）**

```cpp
#include "ahc_visualizer.hpp"
int main(int argc, char** argv) {
    ahcvis::AppConfig config;
    return ahcvis::run(argc, argv, config,
        [](std::istream&, std::istream&, ahcvis::Recorder& rec) {
            ahcvis::GridOptions options;
            options.reverse_rows = true;
            const auto board = rec.add_grid("左下原点", options);
            rec.set_static_grid(board, std::vector<std::string>{"....", "....", "...."});
            const ahcvis::Coordinates coordinates{3, 4, 1};
            const std::vector<std::pair<int, int>> path{{1,1}, {2,1}, {2,2}};
            for (const auto& [x,y] : path) {
                auto frame = rec.frame();
                frame.marker(board, coordinates.xy(x,y), "人");
                rec.push(std::move(frame));
            }
            rec.finish(ahcvis::Evaluation::unknown());
        });
}
```

この例で画面の座標ラベルは変換後の0始まりです。問題の $(1,1)$ は保存座標 $(\mathrm{row}=0,\mathrm{col}=0)$ になります。XYの順序交換・baseの減算はCoordinatesが行い、上下の表示方向はreverse_rowsが決めます。`reverse_rows`を使うときに配列も手で上下反転すると二重反転になります。

壁のdown配列は、保存座標の $\mathrm{row}$ と $\mathrm{row}+1$ の間の境界です。reverse_rows時には、その境界が画面上では上方向になることに注意してください。平面座標の任意変換や、問題固有のトーラス移動規則はこのヘルパーでは変更しません。

## 10. セルの見た目と日本語

### 10.1 全グリッドに共通の既定値

Bで `config.grid_defaults` を変更すると、その設定を使って登録するグリッドに適用されます。次のB/Dをセットで使うと設定の効果が見えます。

DECIMAL_Dは、負数・0・小数・大きい値の表示を比較する固定テスト配列です。移動回数や座標をセル値に混ぜず、全フレームで同じ値を使います。10.3節と11.2節でもこの配列を使います。本番では表示したいdouble行列へ置き換えてください。

**コード GRID_OPTIONS_B（Bに追加）**

```cpp
Problem() {
    config.grid_defaults.cell_width = 6;
    config.grid_defaults.cell_height = 1;
    config.grid_defaults.lines = true;
    config.grid_defaults.coordinates = false;
    config.grid_defaults.format = ahcvis::MetricFormat::fixed(2);
}
```

**コード DECIMAL_D（Dに追加）**

```cpp
const std::vector<std::vector<double>> sample_values{
    {-1.5, 0.0, 2.25},
    {0.5, 10.125, 100.0}
};
frame.grid(sample_values);
```

| `GridOptions`の設定 | 既定値 | 指定するもの・意味 |
| --- | --- | --- |
| `cell_width` | 0 | セル幅の半角列数。0は自動、明示時1〜10,000 |
| `cell_height` | 1 | セルの高さ。1〜10,000行 |
| `lines` | false | trueで装飾罫線を表示 |
| `coordinates` | true | 行番号・列番号を表示。不要ならfalse |
| `reverse_rows` | false | 行の表示順を反転し、0行目を下へ。元の添字は変えない |
| `row_summaries` / `col_summaries` | 空 | 行・列の集計定義。12節 |
| `row_summary_width` | 10 | 右側の各サマリー項目の表示幅。12節 |
| `summaries_in_cards` | false | 末尾状態カードにもサマリーを表示。12節 |
| `format` | Auto、3桁 | 数値セルの書式。6節のMetricFormatと同じ |
| `heatmap` | false | 数値に応じた背景色。11節 |
| `zero_center` | false | 自動色範囲を0中心の左右対称にする。11節 |
| `range` | 未指定 | 色範囲の下限・上限。11節 |
| `palette` | 空 | 整数・文字値ごとの色。11節 |
| `formatter` | 未設定 | 数値・文字セルの表示文字列を返す関数。10.3。構造体は8.1のset_cell_formatterを使う |

通常は何も設定せず動かし、必要な項目だけ変更します。自動幅は同名グリッドの全ケース・全フレームの数値から決まり、通常2〜12列の範囲です。文字グリッドの基本幅は2列、独自formatterがあり幅を明示しない場合は基本10列です。列サマリーに長い値があれば、その幅も考慮して最大12列まで広げます。高さは自動計算しないため、複数行セルでは明示します。セルが表示領域より大きければ見える範囲に制限されます。

### 10.2 1枚だけ設定を変える

**コード INDIVIDUAL_C（Cに追加）**

```cpp
auto options = config.grid_defaults;
options.cell_width = 8;
options.lines = true;
const auto terrain = rec.add_grid("terrain", options);
```

Dには7.3のNAMED_Dを使います。この例は共通設定をコピーしてから必要な部分だけ変えています。

**注意:** `rec.add_grid("name", options)` のoptionsは、共通設定との差分として合成されるわけではありません。`ahcvis::GridOptions options;` と新規作成すると、共通設定とは独立した初期値から始まります。設定を継承したいときは上のコピーを使います。登録後に元のoptionsを変更しても、登録済みグリッドは変わりません。

セル幅・高さ・罫線は、起動時の `--cell-width` / `--cell-height` / `--grid-lines` / `--no-grid-lines` が指定されれば全グリッドでそれを優先します。座標・色・formatterをCLIで変更する機能はありません。

### 10.3 独自のセル表示・複数行セル

たとえば「上段に値、下段に座標」を出すにはformatterを設定します。返した文字列の改行でセル内の行を区切ります。文字色の設定とは独立した機能です。

この節は数値・文字のセルを対象とします。構造体・tuple等では、8.1節の`set_cell_formatter<T>`を使って元の要素型を受け取ります。

formatterは `value`、`row`、`col`を受け取り、`std::string`を返します。`value`の型 `ahcvis::Value` は、数値の型を保って格納する入れ物（`std::variant`）です。この例のDECIMAL_Dはdouble盤面なので、`std::get<double>(value)`でdoubleを取り出せます。

**コード FORMATTER_B（Bに追加。DにはDECIMAL_Dを使う）**

```cpp
Problem() {
    config.grid_defaults.cell_width = 8;
    config.grid_defaults.cell_height = 2;
    config.grid_defaults.formatter = [](ahcvis::Value value,
                                       std::size_t row, std::size_t col) {
        std::ostringstream text;
        text.imbue(std::locale::classic());
        text << std::fixed << std::setprecision(1) << std::get<double>(value)
             << '\n' << row << ',' << col;
        return text.str();
    };
}
```

| 指定するもの | 必要性 |
| --- | --- |
| formatter本体 | この機能を使う場合に必須。値と座標から文字列を返す |
| 受け取るセルの型 | 必須の前提。例はdouble盤面専用 |
| `cell_height` | 複数行を出すなら必要。省略すると1行しか出ない |
| `cell_width` | 任意。省略は10列だが、必要な端末の列数に合わせる（日本語の全角文字は2列） |
| `format` | formatter内では自動適用されない。必要な書式は関数内で指定 |

**注意:** formatterはシミュレーション中ではなく、後の画面描画やセル詳細表示でも呼ばれます。消えるローカル変数・`state`を参照キャプチャしてはいけません。上の例のようにキャプチャを使わないか、必要な不変の情報を値で保持してください。整数盤面にこのdouble専用例を使うと型の不一致で失敗します。整数の符号付き値は `std::int64_t`、符号なし値は `std::uint64_t`としてValueに入ります。

### 10.4 char32_tを表示する

UTF-8の日本語や記号を `std::string` へ入れても、1文字1セルにはなりません。1コードポイント1セルにしたいときは `std::u32string` と `U"..."` を使います。通常の日本語はそのまま表示します。矢印・丸・罫線などにも対応します。端末によって幅が変わる記号は、10.6節の`--ambiguous-width`で幅を合わせます。

**コード CHAR32_B（Bに追加）**

```cpp
Problem() {
    config.grid_defaults.cell_width = 2;
}
```

**コード CHAR32_D（Dに追加）**

```cpp
const std::vector<std::u32string> sample_values{U"AB→", U"01■"};
frame.grid(sample_values);
```

これはASCIIと記号の表示を比べる固定テスト配列で、練習Simの地形ではありません。幅2は1列・2列のどちらの記号も入る設定です。char32_t盤面の既定も2なので、CHAR32_Bは省略できます。

### 10.5 通常の日本語を表示する

ソースファイルと文字列はUTF-8で用意します。追加のライブラリや日本語表示を有効にする設定は不要です。ラベルやformatterの戻り値は通常の`"日本語"`を使います。C++20の`u8"日本語"`はchar8_t型になるため、std::stringを受けるこれらの引数へはそのまま渡せません。例えば2節の`config.metric("steps")`を`config.metric("移動回数")`に変えるだけで、ラベルが日本語になります。静的scalar・グリッド名・action・marker・評価メッセージ・formatterの戻り値にも同じUTF-8文字列を使えます。

**動作する最小設定:** 2節のMINIMALへ次のDだけを追加します。7節のGRID_D等は同時に追加しません。既存Simの地形を、1セル1文字の日本語へ変換して表示する例です。障害物を「壁」、空きセルを「道」、現在位置を「人」として表示します。保存する高さ・幅・座標は元の盤面と同じです。

**コード JAPANESE_D（Dに追加）**

```cpp
std::vector<std::u32string> board;
for (const auto& source_row : state.board) {
    std::u32string row;
    for (char cell : source_row) {
        row += cell == '#' ? U'壁' : U'道';
    }
    board.push_back(std::move(row));
}
frame.grid(board);
frame.marker(static_cast<std::size_t>(state.row),
             static_cast<std::size_t>(state.col), "人");
frame.action("移動 " + std::to_string(state.steps) + " 手目");
```

- **必須:** ソースをUTF-8で保存すること。1文字1セルの盤面には`char32_t` / `std::u32string`と`U'壁'`のような文字リテラルを使用すること。
- **省略可能:** セル幅は既定の2列で全角1文字が入ります。名前・色・formatter等はこの例には不要です。`frame.grid`はその時点の配列をコピーします。
- **formatterの場合:** 数値用formatter・構造体用`set_cell_formatter<T>`から、UTF-8の`std::string`を返します。複数行は`\n`と`cell_height`を指定します。全角3文字を出すなら`cell_width=6`が必要です。
- **幅の単位:** ラベル幅・セル幅・画面幅は端末の列数です。通常の日本語は2列、ASCIIと半角カナは1列です。省略・折り返し・画面端の切り取りでUTF-8の途中や全角文字の半分だけを表示しません。

**注意:** `std::vector<std::string>{"壁道"}`を直接盤面にすると、1バイト1セルになります。文字列をセルの中に表示したい場合は構造体等にstringを持たせ、formatterから返してください。日本語の文字そのものを1セルにする場合は上のu32stringを使います。

対応範囲は漢字・ひらがな・カタカナ・一般的な日本語句読点・全角英数字・半角カナ、および10.6節の記号です。対応表にない文字、絵文字、結合文字、異体字セレクタは`U+...`、不正なUTF-8バイトや制御文字は`\xHH`の形で表示します。「が」のような合成済みの文字は表示できますが、「か＋結合濁点」は`かU+3099`となり、自動合成しません。文字幅表はUnicode 15.0の日本語向け範囲に固定しています。

Windowsでは`run`の間、コンソール出力をUTF-8に設定し、通常終了・例外・Ctrl+Cの処理後に元の設定へ戻します。LinuxではUTF-8の端末を使用してください。両方とも日本語のグリフがあるフォントと、日本語2列・ASCII/半角カナ1列の表示が必要です。曖昧幅記号は10.6節の設定で合わせます。dumpはUTF-8です。画面内の入力欄はASCIIのままで、IME入力・日本語編集機能はありません。

日本語ケース名、静的・動的scalar、u32stringの地形、構造体formatter、マーカーをまとめて試すサンプルは`examples/japanese/problem.cpp`です。生成した3盤面と貪欲な全域探索の解答を同梱しています。

### 10.6 記号の対応範囲と文字幅

対応する文字は、コード表記へ置換せずUTF-8で出力します。表示先には、その字形のある日本語フォントが必要です。幅の単位は「端末の表示列」で、1列と2列のどちらかです。日本語環境でも、丸・矢印・罫線などは端末によって幅が異なります。

**動作する最小設定:** 通常の日本語と、下の表の記号をそのまま文字列・char32_t盤面・formatter・markerへ渡します。追加設定は不要で、曖昧な幅の記号は既定で1列です。幅2のセルなら1文字をどちらの幅でも収められます。

**2列で扱う文字**

| 種類 | コピーして使える代表例 |
| --- | --- |
| 全角の線・区切り | `－ ｜ ＋ ＝ ＿ ／ ＼ ：` |
| 日本語の句読点・括弧 | `、 。 ・ ： ； ！ ？ 「 」 『 』 【 】 〔 〕 〈 〉 《 》` |
| 全角の括弧・目印・通貨 | `（ ） ［ ］ ｛ ｝ ＜ ＞ ＃ ＠ ＊ ％ ＆ ＄ ￥` |
| 長音・波線・繰返し等 | `ー 〜 ～ 々 〃 〆 〒 〓 ゛ ゜` |
| 漢数字のゼロ・全角スペース | `〇`、U+3000 |
| 囲み文字 | `㈱ ㈲ ㈳ ㊤ ㊥ ㊦ ㊧ ㊨` |
| 単位記号 | `㎜ ㎝ ㎞ ㎡ ㎥ ㎏` |
| 丸数字の一部 | `㉑ ㉒ ㉟ ㊱ ㊿` |

通常の漢字・かな・全角英数字も2列です。囲み文字・単位記号はUnicode 15.0のW/F分類に沿って扱います。

**設定で1列／2列を選ぶ文字**

| 種類 | コピーして使える代表例 |
| --- | --- |
| 細い罫線 | `─ │ ┌ ┐ └ ┘ ├ ┤ ┬ ┴ ┼` |
| 太い・二重・丸角の罫線 | `━ ┃ ┏ ┓ ┗ ┛ ╋ ═ ║ ╔ ╗ ╚ ╝ ╬ ╭ ╮ ╰ ╯` |
| 矢印 | `← → ↑ ↓ ↔ ↕ ⇒ ⇔` |
| 丸・四角・三角・菱形 | `○ ● ◎ ◯ □ ■ △ ▲ ▽ ▼ ◇ ◆` |
| 星・丸数字・ローマ数字 | `☆ ★ ① ② ③ ⑳ Ⅰ Ⅱ Ⅲ Ⅳ Ⅸ` |
| 数学記号 | `× ÷ ± ≤ ≥ ≠ ∞ ∑ √ ∫ ∼` |
| 注記・省略・ダッシュ | `※ … ‥ ― — –` |
| その他 | `· • ℃ №` |

これらはUnicodeのEast Asian Ambiguousという分類です。既定は1列で、2列を使う端末では次のように起動します。

```bash
./viewer IN OUT_A OUT_B --ambiguous-width 2
```

この指定は単独OUT、A/B、詳細・一覧・履歴・ダイアログ・dumpのすべてに適用されます。`1`と`2`以外はエラーです。実際の端末の幅を変更する指定ではなく、Visualizerの幅計算を端末に合わせる指定です。自動判定やOS言語による切り替えは行いません。

アプリの既定値を変える場合だけ、2節のProblem内のBに次を追加します。すでにProblem()があれば、その中へ代入行だけを追加してください。実行時の引数はこの値より優先します。

**コード AMBIGUOUS_B（Bに追加、任意）**

```cpp
Problem() {
    config.ambiguous_width = 2;
}
```

設定は`ahcvis::run`の実行中に有効です。スカラー・セルの保存値やソート順、シミュレーション結果は変わりません。

**常に1列で扱う文字**

| 種類 | コピーして使える代表例 |
| --- | --- |
| ASCII | `- + = _ : /`、半角の縦棒、括弧、英数字などU+0020〜U+007Eの全表示可能文字 |
| 半角の日本語句読点・カナ | `｡ ｢ ｣ ､ ･ ｰ ﾞ ﾟ ｱ ｶ` |
| チェック・交差 | `✓ ✔ ✕ ✖` |
| その他 | `¥ © − ⇐` |

見た目が似ても別の幅分類の文字があります。`〇`は常に2列ですが`○`は設定に従います。`￥`は2列、`¥`は1列です。数学のマイナス`−`と左二重矢印`⇐`は1列で、ダッシュ`―`や右二重矢印`⇒`の設定とは異なります。①〜⑳は設定に従い、㉑〜㊿は2列です。

**コード表記になる文字**

絵文字、結合文字、異体字セレクタ、ZWJなどは`U+...`になります。例えば`😀`は`U+1F600`、結合濁点は`U+3099`です。表にないUnicode文字をすべて表示する仕様ではありません。不正なUTF-8や制御バイトは`\xHH`として出し、端末の制御列として実行しません。コード表記の16進数は桁を0埋めしません。

**罫線・マーカーの注意**

- セル間の区切りは`options.lines`、問題の壁は`WallGrid`で指定できます。これらの標準描画はASCIIを使うため、曖昧幅の設定による影響を受けません。
- 日本語や記号を1文字1セルにする場合は`std::u32string`と`U"..."`を使います。UTF-8の`std::string`を盤面の行にすると1バイト1セルになってしまいます。文字列を1セルに出すならformatterを使います。
- 罫線文字をセルに並べて接続する場合は、セル幅をその文字の幅に合わせ、`cell_height=1`、`coordinates=false`、`lines=false`にします。幅2のセルに幅1の罫線を置くと、間に1列の余白が入ります。字形の接続自体はフォントにも依存します。
- 全角・曖昧幅の文字とASCIIを同じ行に混ぜる場合、空白はASCIIなら1列です。枠を手書きする際には文字数ではなく表示列数を揃えます。
- 未対応文字のコード表記を一覧で確認するときは`cell_width=10`等へ広げます。省略された値は`i`で確認できます。

**サンプルで端末の幅を確認する**

```bash
python3 build.py japanese
./build/local/japanese examples/japanese/data/in examples/japanese/data/out
```

japaneseサンプルは地形・訪問回数の後に、次の6個の固定グリッドを持ちます。`[` / `]`で切り替えます。

| グリッド | 確認すること |
| --- | --- |
| 記号一覧（対応） | 日本語記号と囲み文字・単位記号。`i`→`14 0`で㈱、`15 3`で㎡ |
| 記号一覧（幅1/2） | 丸・矢印・罫線・数学記号。`i`→`2 0`で○がそのまま表示される |
| 記号一覧（1列） | 設定を2にしても✓・−・⇐などは1列 |
| 文字幅の確認 | ASCII、日本語、幅１用、幅２用の右側の縦棒を比較する |
| 記号一覧（コード表記） | 絵文字・結合文字等がコード表記になる |
| 罫線の例 | ASCIIとUnicode罫線の枠を表示する |

「文字幅の確認」のASCIIと日本語の行に対し、既定では「幅１用」の行の右端が揃うのが正常です。「幅２用」の行が揃う端末は`--ambiguous-width 2`で起動します。記号が四角い代替字形になる場合は、幅設定とは別にフォントの字形対応を確認してください。

日本語環境以外はサポート・確認の対象にしません。文字コードはUTF-8、日本語は2列、ASCIIと半角カナは1列を前提とします。端末種類・文字幅設定まで同一に固定する必要はありません。

文字幅分類の参照: [Unicode 15.0 EastAsianWidth.txt](https://www.unicode.org/Public/15.0.0/ucd/EastAsianWidth.txt)、[UAX #11](https://www.unicode.org/reports/tr11/)。Unicodeの分類だけで全端末の動作が保証されるわけではないため、使う端末で上記の確認を行ってください。

## 11. 色・位置・軌跡・壁を重ねる

セルの値は盤面へ、移動体の位置はマーカーへ、境界は壁へ記録します。それぞれ独立した情報なので、表示のために元の盤面を書き換える必要はありません。

### 11.1 値ごとに決まった色を付ける

**コード PALETTE_B（Bに追加。DにはGRID_Dを使う）**

```cpp
Problem() {
    config.grid_defaults.palette['#'] = {15, 4};
    config.grid_defaults.palette['.'] = {7, -1};
}
```

`palette[値] = {文字色, 背景色}`です。この例は障害物セル`#`を白文字・青背景、空きセル`.`を灰色文字・既定背景にします。11節のセル間の壁とは別です。数値カテゴリなら `'#'`等の文字ではなく `palette[1]` のように整数を指定します。

| 色番号 | 基本色 | 明るい色 |
| --- | --- | --- |
| 0 / 8 | 黒 | 明るい黒（灰） |
| 1 / 9 | 赤 | 明るい赤 |
| 2 / 10 | 緑 | 明るい緑 |
| 3 / 11 | 黄 | 明るい黄 |
| 4 / 12 | 青 | 明るい青 |
| 5 / 13 | マゼンタ | 明るいマゼンタ |
| 6 / 14 | シアン | 明るいシアン |
| 7 / 15 | 白 | 明るい白 |

`-1`はその端末の既定色です。実際の色調は端末のテーマに依存します。設定した色の組は `ahcvis::Style` です。メンバーは `foreground`（文字色）と `background`（背景色）で、どちらも既定値は-1です。例えば `{15,4}` は `Style{15,4}` の省略形です。

**注意:** paletteは整数・文字・0/1の値に使います。キーはint64の範囲で、doubleの `1.0` を整数カテゴリ1として照合する機能ではありません。未登録の値は既定の色、または有効なヒートマップの色になります。

### 11.2 大きさを連続的な色で見る

最小設定は `heatmap=true` の1行です。既定では同名グリッドの全ケース・全フレームの有限値から範囲を決め、再生中の自動色変動を避けます。

**コード HEATMAP_B（Bに追加。DにはDECIMAL_Dを使う）**

```cpp
Problem() {
    config.grid_defaults.heatmap = true;
    config.grid_defaults.zero_center = true;
    config.grid_defaults.range = std::pair{-3.0, 3.0};
}
```

この例は色の範囲を-3〜3に固定しています。DECIMAL_Dの10.125と100はどちらも上端の色になりますが、表示する数値はそのままです。`range`の行を消すと自動範囲へ戻り、`zero_center=true`により-100〜100になります。さらにzero_centerの行も消すと、通常の最小値〜最大値である-1.5〜100になります。

| 指定項目 | 必須か | 意味 |
| --- | --- | --- |
| `heatmap` | 必須 | trueで有効化 |
| `zero_center` | 任意、false | 正負の比較に使う。自動範囲の下限・上限を対称化 |
| `range` | 任意、未指定 | `{下限,上限}`。有限値で $\text{下限} \leqq \text{上限}$。指定時はzero_centerより優先 |
| 色そのもの | 指定不要 | 共通側の7段階の配色。任意の連続配色を設定するAPIはない |

範囲外の値は色だけ端の色へ制限し、数値は変更しません。NaN・無限大は色範囲の集計対象外です。paletteも指定して一致した場合はpaletteを優先します。その後、変更セル強調とmarkerが表示を上書きすることがあります。

### 11.3 位置を重ねる

マーカーは盤面の値を変えずに、そのセルの表示へ重ねる文字です。座標は0始まりの行・列です。

**コード MARKER_D（Dに追加）**

```cpp
frame.grid(state.board);
frame.marker(static_cast<std::size_t>(state.row),
             static_cast<std::size_t>(state.col), "P", {15, 4});
```

| 引数 | 必須か | 省略時 |
| --- | --- | --- |
| 行・列 | 必須 | 盤面内の座標を渡す |
| 文字列 | 任意 | `"@"` |
| 色 | 任意 | 盤面側の色を引き継ぐ |
| グリッドID | 複数枚では明示推奨 | 省略すると最初のグリッド |

名前付きなら `frame.marker(terrain, row, col, "P", {15,4})` です。最小は `frame.marker(row,col)` ですが、そのフレームに動的盤面を渡すか、あらかじめ静的盤面を登録しておく必要があります。

MARKER_Dの`frame.grid(state.board)`は、MINIMALからこの例だけを試すための盤面登録です。7節などで盤面をすでに渡しているなら重ねて追加せず、markerの呼び出しだけを使います。

**注意:** signed整数の負の座標をsize_tへキャストしても有効にはなりません。配布コードの位置が盤面内であることを前提に渡します。文字列がセル幅を超えると切れます。markerの長さに合わせてセル幅が自動拡張されるわけではありません。

### 11.4 軌跡を残す

pathは座標の列に同じmarkerを置く補助関数です。点の間を線で補間する機能ではありません。移動経路を見せたい場合はユーザー側で訪問した座標列を保持します。

**コード PATH_C（Cに追加）**

```cpp
const auto terrain = rec.add_grid("terrain");
std::vector<std::pair<std::size_t, std::size_t>> trail;
```

**コード PATH_D（Dに追加）**

```cpp
const auto r = static_cast<std::size_t>(state.row);
const auto c = static_cast<std::size_t>(state.col);
trail.emplace_back(r, c);
if (trail.size() > 20) {
    trail.erase(trail.begin());
}
auto visible_trail = trail;
std::erase(visible_trail, std::pair{r, c});
frame.grid(terrain, state.board);
frame.marker(terrain, r, c, "P", {15, 4});
frame.path(terrain, visible_trail, ".", {6, -1});
```

必須はグリッドIDと `(row,col)` の座標列です。`path`の文字列は省略すると`.`、色は省略すると盤面側の色を使います。**pathにはグリッドIDを省略する形はありません。** この例のtrailは現在位置を含む直近20回の観測位置を保持し、初期位置も1回に数えます。20はユーザーが変更できます。

同じセルに複数のmarkerがあると、後から描いた文字で上書きせず`*`になります。この例では現在位置を`P`として見せるため、表示用のコピー`visible_trail`から現在位置と等しい座標を`std::erase`で全て除外します。以前に同じセルを訪れていても`P`と重なりません。元のtrailは保持するので、そこから移動した後は過去の軌跡として再び表示されます。

現在位置以外のセルに複数回の訪問が残っていれば、そのセルは`*`になります。`i`で各markerの文字列を確認できます。重複時の色は最初に追加したmarkerの指定を使います。

### 11.5 前フレームとの差分

`x`キーで、セルの値が前フレームと違う場所を強調します。数値・文字は元の値、構造体・tuple等はformatterの文字列全体を比較します（8.2節）。コード側の追加設定は不要です。初期フレームには比較対象がなく、markerの移動や壁の変化自体を検出する機能ではありません。markerが重なる場所ではその文字色が優先される場合があります。

### 11.6 壁配列の形

ここでいう壁はセル間の境界です。セル値が`#`だからといって、自動で境界の壁を推定するわけではありません。また、表示用の壁を渡してもSimの通行判定は変わりません。

高さH・幅Wの盤面に対し、次の2配列を用意します。

| 配列 | 形 | 各要素が表す境界 |
| --- | --- | --- |
| down | `(H-1) × W` | `down[r][c]`はセル`(r,c)`と`(r+1,c)`の間 |
| right | `H × (W-1)` | `right[r][c]`はセル`(r,c)`と`(r,c+1)`の間 |

値は整数0/1、または文字`'0'/'1'`です。1が壁ありです。外周は `WallGrid.outer` がtrueなら壁として表示します。既定はtrueです。

### 11.7 固定壁の完結した追加例

練習Simはセル間の壁配列を持たないため、この例では障害物セル`#`に接する境界へ壁を表示します。配列のサイズは地形から取得します。この変換は表示側で行うもので、Simの通行判定は元のままです。本番の入力に壁配列がある場合は、その配列をそのまま渡せるので、この生成ループは不要です。

**コード WALLS_C（Cに追加）**

```cpp
bool first = true;
ahcvis::WallGrid fixed_walls;
```

**コード WALLS_D（Dに追加）**

```cpp
const auto height = state.board.size();
const auto width = state.board[0].size();
if (first) {
    std::vector<std::string> down(height - 1, std::string(width, '0'));
    std::vector<std::string> right(height, std::string(width - 1, '0'));
    for (std::size_t r = 0; r < height; ++r) {
        for (std::size_t c = 0; c < width; ++c) {
            if (r + 1 < height && (state.board[r][c] == '#' || state.board[r + 1][c] == '#')) {
                down[r][c] = '1';
            }
            if (c + 1 < width && (state.board[r][c] == '#' || state.board[r][c + 1] == '#')) {
                right[r][c] = '1';
            }
        }
    }
    fixed_walls = ahcvis::WallGrid::from_down_right(down, right);
    fixed_walls.outer = true;
    rec.set_static_walls(fixed_walls);
    first = false;
}
frame.grid(state.board);
```

2.3節の入力では、セル $(1,1)$ の上下左右に壁が表示されます。最小の固定壁設定は `rec.set_static_walls(WallGrid::from_down_right(down,right))` です。最初のpushより前に1回だけ呼びます。名前付きなら `rec.set_static_walls(id, walls)`。外周を消したい場合は、渡す前に `walls.outer=false` とします。

### 11.8 毎フレーム変わる壁・固定壁との合成

次はWALLS_C/Dへ**さらに追加**する例です。WALLS_Dの後、pushより前に置きます。高さ・幅・fixed_wallsは上の例で定義済みです。奇数ステップだけセル $(0,0)$ の右に壁を追加します。

この追加壁だけは、切り替えと合成を確認するための**表示テスト**です。練習Simには開閉する壁はなく、移動できる境界にも線が出ます。例えば最初の右移動後には、今通過した境界に線が出ます。本番では、この偶奇判定を自分のSimが持つ動的な壁配列へ置き換えます。

**コード DYNAMIC_WALLS_D（WALLS_Dの直後に追加）**

```cpp
std::vector<std::string> extra_down(height - 1, std::string(width, '0'));
std::vector<std::string> extra_right(height, std::string(width - 1, '0'));
if (width > 1 && state.steps % 2 == 1) {
    extra_right[0][0] = '1';
}
auto extra = ahcvis::WallGrid::from_down_right(extra_down, extra_right);
extra.outer = false;
frame.walls(fixed_walls | extra);
```

`frame.walls(walls)`がそのフレームの壁、`fixed_walls | extra`が同じサイズの壁の和集合です。名前付きなら `frame.walls(id, walls)`です。

**注意:** 動的な壁を渡したフレームでは、固定壁へ自動で追加されず、動的な壁が表示用の壁全体を置き換えます。固定壁も残す場合は上のように `|` で明示的に合成します。動的壁を省略したフレームは固定壁へ戻り、前フレームの動的壁を引き継ぎません。外周もOR合成なので、合成後に外周を消すには両方のouterをfalseにします。

壁は盤面と同じH/Wが必要です。 $H=1$ ならdownは0行、 $W=1$ ならrightはH個の空の行となります。装飾罫線 `lines` と問題の壁は別で、`--no-grid-lines`を付けても壁は消えません。

## 12. 行・列サマリー

サマリーは、**そのフレームの行全体・列全体から計算した値**です。行ごとの箱の個数、列ごとの訪問回数、土量の偏り、壁を除いた平均などを、盤面と対応させて確認できます。行サマリーはグリッド領域の右端、列サマリーは下端に固定表示します。横・縦にスクロールしても、画面外のセルを含めた集計値です。

サマリーを使わないグリッドは設定不要です。scalarの登録も不要で、サマリーを追加しても`frame.grid(...)`の記録方法は変わりません。サマリーはグリッドに付属するため、scalar履歴やケース一覧の数値列には自動追加しません。ケース一覧で比較したい指標は6節のscalarとして登録してください。

### 12.1 数値グリッドの最小設定

設定するのは`GridOptions`の`row_summaries`（行）と`col_summaries`（列）です。片方だけでも構いません。各要素の`ahcvis::Summary::sum()`などが「何を集計するか」を表します。ラベルを省略すると`sum`などの英語名になります。

次は独立してコンパイルできる最小例です。固定の2行3列を1フレーム記録します。IN/OUTのパスは必要ですが、この教材ではファイル内容を読みません。本番では`board`を配布Simの盤面に置き換えます。

**コード SUMMARY_MINIMAL（独立したファイル全体）**

```cpp
#include "ahc_visualizer.hpp"

int main(int argc, char** argv) {
    ahcvis::AppConfig config;
    config.grid_defaults.row_summaries = {
        ahcvis::Summary::sum(), ahcvis::Summary::max("最大")
    };
    config.grid_defaults.col_summaries = {
        ahcvis::Summary::mean("平均", ahcvis::MetricFormat::fixed(1)),
        ahcvis::Summary::min("最小"), ahcvis::Summary::count("個数")
    };
    auto build = [](std::istream&, std::istream&, ahcvis::Recorder& rec) {
        const int board[2][3] = {{0, 2, 4}, {6, 8, 10}};
        auto frame = rec.frame();
        frame.grid(board);
        rec.push(std::move(frame));
        rec.finish(ahcvis::Evaluation::unknown());
    };
    return ahcvis::run(argc, argv, config, build);
}
```

行合計は6と24、列平均は3.0・5.0・7.0です。必須設定は、共通の最小起動コードに加えて集計したい方向への`Summary`の登録だけです。名前付きグリッドでは、次節のように自分で作った`GridOptions`を`rec.add_grid(名前, options)`へ渡します。設定は**グリッド登録前**に行ってください。登録後に元の`options`を書き換えても登録済みグリッドは変わりません。

### 12.2 集計の種類と値の取り出し方

| 作成関数 | 結果 | 型を指定しない場合の対象 |
| --- | --- | --- |
| `Summary::sum(label, format)` | 合計 | 数値、bool、値のある`optional<数値>` |
| `Summary::mean(label, format)` | 算術平均 | 同上。値のあるセル数で割る |
| `Summary::min(label, format)` | 最小 | 同上 |
| `Summary::max(label, format)` | 最大 | 同上 |
| `Summary::count(label, format)` | 有効なセル数 | 数値、文字、構造体、tupleなど。0やfalseも1個 |
| `Summary::count_if<T>(label, predicate, format)` | 条件がtrueのセル数 | `T`型のセルを渡す判定関数を指定 |

先頭5種類の`label`と`format`は省略可能です。書式は省略するとグリッドの`options.format`を引き継ぎます。`format`にはscalarと同じ`MetricFormat::integer()`・`fixed(桁数)`・`scientific(桁数)`を指定でき、桁数は0〜18です。既定のAuto書式は整数を整数のまま、小数を小数点以下3桁で表示します。書式指定が小数にだけ適用される点もscalarと同じです。

数値の一部だけを使う、構造体のメンバーを使う、といった場合は、先頭5種類にも`Summary::sum<T>(label, extractor, format)`の形を使えます。`sum`の部分を`mean`・`min`・`max`・`count`に置き換えても同じ引数です。この形では`T`・`label`・`extractor`が必要です。`label`を空文字列にすると既定名になります。

- `T`はセルの型です。ラムダは`const T&`を受け取り、数値・bool・`ahcvis::Value`、またはそれらを包む`std::optional`を返します。`std::nullopt`は集計から除外します。`mean`では分母からも除外します。
- 座標も使う場合は`(const T& cell, std::size_t row, std::size_t col)`を受け取れます。座標は表示の反転やスクロールに関係なく、元の配列の0始まりの添字です。
- `count<T>`は抽出した値が存在するセル数です。抽出結果が0やfalseでも数えます。条件がtrueの個数には`count_if<T>`を使い、その判定関数は**boolを返す**ようにしてください。
- `grid_as<U>`で保存型を変更すると、集計対象も保存後の値になります。型付き集計には保存型`U`を指定します。通常の`frame.grid`では元のセル型を指定すればよく、`long`・`float`・`bool`等の内部保存型への変換は共通側で扱います。

### 12.3 構造体：表示・合計・条件付き個数・平均

構造体では「セルに表示するもの」と「サマリーで集計するもの」を別々に指定します。`set_cell_formatter<Cell>`はセルの文字列を作る関数で、構造体の保存に必須です。`Summary`のラムダは集計用の数値を取り出します。色分けの設定は不要です。

この例は、訪問回数を表示・合計し、壁の個数を数え、壁以外のコスト平均と個数を出します。各項目は同じセルの別メンバーを参照できます。平均用と個数用で同じ除外規則を使うため、`walkable_cost`というラムダを一度定義して再利用しています。

**コード SUMMARY_TYPED（独立したファイル全体）**

```cpp
#include "ahc_visualizer.hpp"

struct Cell { int visits; double cost; bool wall; };

int main(int argc, char** argv) {
    ahcvis::AppConfig config;
    auto build = [](std::istream&, std::istream&, ahcvis::Recorder& rec) {
        using ahcvis::Summary;
        ahcvis::GridOptions options;
        options.set_cell_formatter<Cell>([](const Cell& cell) {
            return cell.wall ? "#" : std::to_string(cell.visits);
        });
        const auto walkable_cost = [](const Cell& cell) -> std::optional<double> {
            if (cell.wall) return {};
            return cell.cost;
        };
        options.row_summaries = {
            Summary::sum<Cell>("訪問合計", [](const Cell& cell) { return cell.visits; }),
            Summary::count_if<Cell>("壁の個数", [](const Cell& cell) { return cell.wall; })
        };
        options.col_summaries = {
            Summary::mean<Cell>("平均", walkable_cost, ahcvis::MetricFormat::fixed(2)),
            Summary::count<Cell>("対象数", walkable_cost)
        };
        const auto id = rec.add_grid("探索状態", options);
        const Cell board[2][2] = {{{2, 1.0, false}, {0, 99.0, true}},
                                {{3, 5.0, false}, {4, 7.0, false}}};
        auto frame = rec.frame();
        frame.grid(id, board);
        rec.push(std::move(frame));
        rec.finish(ahcvis::Evaluation::unknown());
    };
    return ahcvis::run(argc, argv, config, build);
}
```

列0の平均は3.00・対象数2、列1は7.00・対象数1です。tupleも同じ方法で、`T`にtupleの型を指定し、ラムダ内で`std::get<0>(cell)`等を返します。formatterを集計用に解析し直すことはありません。

### 12.4 長さの違う配列：空欄と0を区別する

`padded_rows` / `padded_columns`は、配列が存在しない部分を`std::optional<T>`の空値として記録します。既定の集計は空欄を除外します。0は有効な値なので、合計には0として、平均の分母・個数には1個として含まれます。

**コード SUMMARY_PADDING（独立したファイル全体）**

```cpp
#include "ahc_visualizer.hpp"

int main(int argc, char** argv) {
    ahcvis::AppConfig config;
    auto build = [](std::istream&, std::istream&, ahcvis::Recorder& rec) {
        auto options = ahcvis::padded_options<int>([](int value) {
            return std::to_string(value);
        });
        options.row_summaries = {ahcvis::Summary::count("個数"),
                                ahcvis::Summary::mean("平均")};
        options.col_summaries = {ahcvis::Summary::sum("合計")};
        const auto id = rec.add_grid("山ごとの値", options);
        const std::vector<std::vector<int>> stacks{{0, 5}, {}, {9}};
        auto frame = rec.frame();
        frame.grid(id, ahcvis::padded_rows(stacks, 3, 4));
        rec.push(std::move(frame));
        rec.finish(ahcvis::Evaluation::unknown());
    };
    return ahcvis::run(argc, argv, config, build);
}
```

各行の個数は2・0・1、平均は2.5・未設定・9です。`padded_options`は空欄のformatterも登録するため、この例で別途`set_cell_formatter`は不要です。生の構造体には12.3節のformatterが必要です。

`optional`の空欄は、型付き抽出・判定関数を呼ぶ前に除外します。したがって常にtrueを返す`count_if<std::optional<T>>`でも、padding部分は数えません。空欄も含めた固定長の長さを調べたい場合は、元の盤面の高さ・幅を使用します。

### 12.5 静的グリッド・文字の条件付き個数

文字盤面では、文字コードの暗黙の合計や平均は行いません。壁の個数なら`count_if<char>`で`'#'`との比較を指定します。`Summary::count()`は壁も空きセルも含めた全セルを数えます。`char32_t`のグリッドには`count_if<char32_t>`を使用します。

**コード SUMMARY_STATIC（独立したファイル全体）**

```cpp
#include "ahc_visualizer.hpp"

int main(int argc, char** argv) {
    ahcvis::AppConfig config;
    auto build = [](std::istream&, std::istream&, ahcvis::Recorder& rec) {
        ahcvis::GridOptions options;
        options.row_summaries = {ahcvis::Summary::count_if<char>(
            "壁", [](char cell) { return cell == '#'; })};
        options.col_summaries = options.row_summaries;
        options.row_summary_width = 8;
        options.summaries_in_cards = true;
        const auto id = rec.add_grid("地形", options);
        rec.set_static_grid(id, std::vector<std::string>{".#..", "..#."});
        for (std::size_t turn = 0; turn < 2; ++turn) {
            auto frame = rec.frame();
            frame.marker(id, turn, 0, "R");
            rec.push(std::move(frame));
        }
        rec.finish(ahcvis::Evaluation::unknown());
    };
    return ahcvis::run(argc, argv, config, build);
}
```

地形とサマリーは一度だけ保存します。各フレームではマーカーだけを変えます。マーカー・軌跡・壁線・formatterの表示内容は集計に影響せず、記録されたセルの値を使います。

### 12.6 表示設定・操作とA/B比較

| 設定・操作 | 既定値 / 動作 |
| --- | --- |
| `row_summaries` / `col_summaries` | 空。登録順に行サマリーは横へ、列サマリーは縦へ並ぶ |
| `row_summary_width` | 10表示列。右側の各項目のラベルと値の幅。1〜10000 |
| `summaries_in_cards` | false。trueなら`Tab`→`v`の末尾状態カードにも表示 |
| `cell_width` | 0＝自動。列サマリーの値も考慮してセル幅を決定（最大12表示列）。明示した幅・CLIの`--cell-width`を優先 |
| `cell_height`、`lines`、`coordinates` | セル設定と併用可。セルを複数行にしても行サマリーはそのセル行の先頭に1行だけ表示 |
| `reverse_rows` | 行サマリーも対応する行と一緒に反転。列サマリーは同じ列全体の値 |
| `z` | 詳細画面・カード一覧で表示/非表示。全グリッド共通。A/Bの両側を一緒に切り替える |
| `i`→`行 列`→Enter | セル詳細に、その行・列の全サマリーを追加。非表示中でも参照可。Escで閉じる |

列サマリーのラベルは左側に最大10表示列、値は対応するグリッド列の幅で表示します。日本語は全角2表示列として扱います。長いラベル・値は省略し、数値は必要に応じて末尾の小数0を省くか指数表記にします。それでも幅に収まらない数値は`~`です。計算上の桁あふれを示す`OVERFLOW`とは区別します。`i`の詳細は幅による短縮をせず、指定した数値書式を適用して表示します。項目が多い詳細では上下・PageUp/Downでスクロールできます。

サマリー領域と最低限の盤面が入らない場合は、端末を広げるか`z`で非表示にする案内を出します。設定を無視して集計を黙って隠すことはしません。狭い画面で多くの項目を確認する場合は、非表示にして`i`の詳細を使えます。

A/Bでは各側の盤面から独立して集計します。フレーム移動は共通で、短い側は末尾に止まります。`z`は再生を停止して表示を切り替えます。記録済みデータやフレーム位置は変わりません。

### 12.7 欠損値・計算精度・処理量

| 状態 | 扱い |
| --- | --- |
| 空の`optional`、未設定の`Value`、抽出結果のNaN | 集計から除外。平均の分母・countにも含めない |
| 有効な値が0個 | sum・count・count_ifは0。mean・min・maxは未設定の`-` |
| bool | sum・meanでは $\mathrm{false}=0$、 $\mathrm{true}=1$。countはfalseも数える |
| 正負の無限大 | 値として含める。sum・meanで両符号の無限大が混じるとNaN |
| 整数のみのsum | 正負を分けて広い桁数で累積し、最後に差し引く。途中の桁あふれで打ち切らない |
| sumの最終結果が保存範囲外 | 整数は`INT64_MIN`〜`UINT64_MAX`の範囲外、有限小数はdoubleの範囲外なら`OVERFLOW` |
| mean・浮動小数点を含むsum | doubleで計算。大きな値による中間計算のオーバーフローを避けるが、浮動小数点の丸め誤差はある |
| min・max | 表示の丸め前の値で比較し、64bit整数を保持 |

`count_if`は元セルからユーザーの判定関数が返したboolを数えます。数値セルがNaNでも、判定関数がtrueを返せば数えます。「NaNを含むセルの個数」などもこの方法で指定できます。ただし空の`optional`は判定関数に渡しません。

計算は`frame.grid` / `set_static_grid`でセルをコピーするときに一度行い、結果をフレームまたは静的グリッドと一緒に保持します。描画・パン・`i`・`z`では再集計しません。参照先の状態を後から変えても過去フレームの集計は変わりません。

集計1項目当たりの計算量は全セル数に比例し、結果の保存量は行集計なら行数、列集計なら列数に比例します。保存量は`--memory-mib`の概算予算に含まれます。サマリーなしでは結果用配列を確保しません。静的グリッドの集計は一度だけです。

`rec.record(...)`の遅延記録では、間引かれた観測は盤面コピーも集計も行いません。`rec.frame()`→`frame.grid(...)`→`rec.push(...)`の通常記録では、後から間引かれる観測も`frame.grid`の時点でコピー・集計します。大量フレームでは13.2節の遅延記録を使ってください。抽出・判定関数は短く、外部状態を書き換えない処理にすると理解しやすくなります。

### 12.8 動作を確認するサンプル

- `examples/grid_summaries/problem.cpp`: 生成した迷路と貪欲解の実際の移動。数値・構造体・未訪問を空欄にした盤面・静的文字盤面の4種類。`[` / `]`で切り替える。
- `examples/ahc026/problem.cpp`: 各山の箱の個数。横向きは行サマリー、縦向きは列サマリー。paddingを数えない例。
- `examples/ahc034/problem.cpp`: 各行・列の土量合計。正負の偏りと、最終状態の0への収束を確認できる。

```bash
python3 build.py grid_summaries ahc026 ahc034
./build/local/grid_summaries examples/grid_summaries/data/in examples/grid_summaries/data/out
./build/local/ahc026 examples/ahc026/data/in examples/ahc026/data/out examples/ahc026/data/out_b
```

最小設定だけ取り込む場合は12.1節、構造体の場合は12.3節で十分です。サンプル全体をコピーする必要はありません。

## 13. 保存間隔・コピー量・メモリ予算

最初は既定の全フレーム保存で動作を確認します。記録量が多い場合は、保存間隔、不変データの分離、整数の保存型を順に検討します。どの方法でも、採点に必要なシミュレーションは最後まで実行します。

### 13.1 最小の設定

起動時に`--save-every 10`を付けるだけで、元の観測番号0,10,20,...を保存対象にできます。初期・末尾・イベント・final指定状態も保持します。コードで既定値を設定するなら、次のようにします。

**コード SAMPLING_B（2節のBに追加）**

```cpp
Problem() {
    config.save_every = 3;
}
```

既定値は1です。PageUp/Downは保存フレームを数えて移動します。全ケースのシミュレーションと検証は閲覧前に実施し、間引いた状態へ戻るための再実行はしません。scalar時系列も保存された状態が対象です。

`frame()`→`push()`方式では、常に最新の1フレームを仮保持し、次の記録が来た時に不要なら置き換えます。そのため、最後かどうかをユーザーが指定しなくても末尾が残ります。ただし、コピー自体は毎回行います。一時的に、仮保持中と保存処理中の両方のフレーム領域が必要です。

### 13.2 コピー前に間引くrecord方式

大きい盤面では`rec.record(info, capture)`を使えます。`capture`は、保存対象の場合にだけ、その場で同期的に呼ばれる関数です。後から実行されないため、`[&]`で現在のSim状態を参照して安全にコピーできます。関数の引数は`FrameBuilder&`で、`frame.set`・`frame.grid`等は同じです。`push`は内部で行うので書きません。

この方式では**最後の通知にfinal=trueを指定**してください。最後を判別できないObserverでは13.1の方式を使います。途中で不正操作を検出してrejectした場合は、最後に保存できた状態までの部分履歴になります。エラー直前の状態も必ず見たい場合は、最新状態を仮保持する13.1の方式を使ってください。間引きによって最後の通知が未保存になったまま終了すると、誤った末尾を正常結果として表示せず、`last observation skipped`として検出します。

以下は、ジョブの割当を記録する独立した最小プログラムです。2節のプログラムとは別ファイルに保存します。入力は「作業者数N、ジョブ数T、T個の所要時間」、出力は「各ジョブを割り当てる作業者の0始まり番号」です。負荷は割り当てた所要時間の合計で、最大負荷を最小化します。実問題の配布Simの代役として小さい割当処理を含めています。

入力例は`3 4 3 4 2 5`、OUT_Aは`0 0 0 0`、OUT_Bは`0 1 2 2`です。最終最大負荷はAが14、Bが7になります。

**コード LAZY_MINIMAL（独立したファイル全体）**

```cpp
#include "ahc_visualizer.hpp"
struct Problem {
    ahcvis::AppConfig config;
    ahcvis::StaticMetricId workers = config.static_metric("作業者数");
    ahcvis::MetricId completed = config.metric("割当済");
    Problem() {
        config.save_every = 3;
        config.score_options.larger_is_better = false;
    }
    void operator()(std::istream& in, std::istream& out, ahcvis::Recorder& rec) const {
        int n = 0, t = 0;
        if (!(in >> n >> t) || n < 1 || n > 100 || t < 0 || t > 10000)
            rec.reject("invalid N/T");
        std::vector<int> jobs(static_cast<std::size_t>(t));
        for (auto& duration : jobs)
            if (!(in >> duration) || duration < 1 || duration > 10000)
                rec.reject("invalid duration");
        rec.set_static(workers, n);
        std::vector<int> loads(static_cast<std::size_t>(n));
        const auto load_grid = rec.add_grid("作業者ごとの合計負荷");
        for (int step = 0; step <= t; ++step) {
            if (step) {
                int worker = 0;
                if (!(out >> worker) || worker < 0 || worker >= n)
                    rec.reject("invalid worker");
                loads[static_cast<std::size_t>(worker)] += jobs[static_cast<std::size_t>(step - 1)];
            }
            rec.record({step, step ? "割当後" : "初期", "", step == t}, [&](auto& frame) {
                frame.grid(load_grid, ahcvis::GridView::row(loads));
                frame.set(completed, step);
                frame.score(*std::max_element(loads.begin(), loads.end()));
            });
        }
        std::string extra;
        if (out >> extra) rec.reject("extra output");
        rec.finish(ahcvis::Evaluation::valid(*std::max_element(loads.begin(), loads.end())));
    }
};
int main(int argc, char** argv) {
    Problem problem;
    return ahcvis::run(argc, argv, problem.config, std::ref(problem));
}
```

ここでは保存番号 $0,1,2$ がそれぞれ問題の $\mathrm{step}=0,3,4$ に対応します。`./viewer in.txt out_a.txt out_b.txt`で比較できます。scalarだけにする場合は、load_gridの登録と`frame.grid`の2行を取り除けば動きます。

`rec.observation_count()`は、pushまたはrecordで通知済みの観測回数です。間引きがある場合、ループの長さや元の連番には`frame_count()`ではなくこちらを使います。`frame_count()`は仮保持中の末尾を含む保存数です。記録する前の追加計算も省きたい場合、その計算をcapture内へ移します。Simの状態更新・採点・入力検証はcaptureの外で行ってください。

### 13.3 保存する整数型を小さくする

大きな盤面を多数保存する場合、`int`の0〜255だけの盤面をuint8_tとして保存すると、セルの保存領域を減らせます。配布Sim側の型は変える必要がありません。

以下の配列は、0と255を含む値がそのまま保存されることを確認する固定テストデータです。練習Simの地形や位置とは対応せず、フレームを進めても値は変わりません。本番では自分の整数行列を渡します。

**コード COMPACT_D（Dに追加）**

```cpp
const std::vector<std::vector<int>> sample_values{{0, 1, 2}, {100, 200, 255}};
frame.grid_as<std::uint8_t>(sample_values);
```

名前付きの場合は `frame.grid_as<std::uint8_t>(id, board)`、フラット配列は `frame.grid_as<std::uint16_t>(id, view)` の形です。保存型だけを指定し、サイズは配列から取得します。

| 指定する保存型の例 | 入力セルが満たす範囲 |
| --- | --- |
| `std::uint8_t` | 0〜255 |
| `std::int8_t` | -128〜127 |
| `std::uint16_t` | 0〜65,535 |
| `std::int16_t` | -32,768〜32,767 |

最小設定は `grid_as<保存型>(整数行列)` です。符号を含むすべての値が範囲内か検査し、範囲外なら生成エラーにします。文字盤面は数値へ変換したくない限り普通の `grid` を使います。浮動小数の丸め・量子化用の機能ではありません。

静的グリッド用の `set_static_grid_as` はありません。静的な小さい型の配列を用意して、通常の関数へ渡します。

**コード COMPACT_STATIC_C（Cに追加。Dは追加不要）**

```cpp
const std::vector<std::vector<std::uint8_t>> sample_values{{0, 1, 2}, {100, 200, 255}};
rec.set_static_grid(sample_values);
```

boolを保存型に指定する場合は0/1だけが有効です。char・char32_tも含め、保存先の型の範囲を超える値は切り詰めずにエラーにします。

**注意:** 同じグリッドでは全フレームで同じ保存型を使います。静的な配列を手動で狭い型へ変換する場合、その変換前の範囲確認はユーザー側の責務です。明示キャストで既に切り詰めた値から、共通側が元の値を復元することはできません。

### 13.4 メモリと記録量

全候補のシミュレーションは閲覧前に完了させます。既定では全フレームを保存し、save_every指定時は13節の規則で保存します。予算は全ケース共通で、盤面・scalar・marker・履歴管理等の概算（静的scalarはケースごとに1回、動的scalarはフレームごと）を対象とし、OSから見たプロセス全体の厳密な上限ではありません。配布Simの作業領域、入力・出力の保持、描画、allocator等には別途メモリが必要です。

構造体のセルに動的な所有領域がある場合は、8.4節の見積もりも設定します。型付きformatterの文字列は描画時に作るため、全セルの表示文字列を履歴へ重複保存することはありません。

大きい入力では、まず `--case` で1件を選び、不変データは静的グリッドへ、整数盤面は必要に応じて `grid_as` へ変更します。全期間の軌跡を毎フレームコピーすると履歴量が増えるため、11.4のように表示する長さを決める方法もあります。

actionを同じフレームで再設定しても、古い文字列の分を重複計上しません。文字列はsizeだけでなく保持容量も見積もります。

予算を超えると診断付きで停止します。指定していない保存間隔への自動変更や、古いケースの破棄、ディスク退避は行いません。保存量を減らす場合は13節のsave_everyを明示します。再読み込み時は前回と新規分を同時に保持するため、一時的に追加予算が必要です。

## 14. アプリ設定・起動・非対話確認

### 14.1 ソース側の既定値

何も変更しなければ既定値で動きます。Bで変更する例です。すべてを指定する必要はなく、変更したい行だけ残します。

**コード APP_B（Bに追加）**

```cpp
Problem() {
    config.page_step = 20;
    config.fps = 5;
    config.ambiguous_width = 1; // 曖昧幅の記号。端末が2列なら2にする。
    config.width = 100;
    config.height = 30;
    config.memory_mib = 512;
}
```

| 設定 | 既定値 | 許容する設定・効果 |
| --- | ---: | --- |
| `save_every` | 1 | 1以上。保存間隔。詳細は13節 |
| `page_step` | 10 | 1以上。PageUp/PageDownの保存フレーム移動数 |
| `fps` | 10 | 1〜1,000。再生速度の初期値 |
| `ambiguous_width` | 1 | 1または2。対応する曖昧幅記号の表示列数。10.6節参照 |
| `width` | 0 | 0で端末から取得。明示時1〜10,000列の描画上限 |
| `height` | 0 | 0で端末から取得。明示時1〜10,000行の描画上限 |
| `memory_mib` | 2,048 | 1以上。全ケース合計の履歴等の保存予算、MiB単位 |
| `grid_defaults` | 10節参照 | ID省略・options省略時のグリッド設定 |
| `score_options.larger_is_better` | true | 5.1節参照。得点ソートの既定方向とA/B勝者判定 |
| `score_options.format` | Auto、3桁 | 5.1節参照。正式・暫定・一覧・カード・dumpの得点書式 |

動的scalarは `config.metric`、静的scalarは `config.static_metric` で追加し、生の `config.metrics` / `config.static_metrics` 配列を編集する必要はありません。設定は `ahcvis::run` を呼ぶ前に確定し、履歴の構築中には変更しないでください。

**画面サイズの注意:** 指定値は端末ウィンドウ自体を広げません。実端末が小さければそのサイズに制限されます。通常の対話表示では自動改行を避けるため右端1列を空けるので、幅100指定の描画領域は最大99列です。幅0の自動取得ができない場合の代替値は100、同様に高さは30です。実用上の最低サイズは41列×12行です。

### 14.2 コマンドラインから上書きする

基本形は `viewer IN OUT_A [OUT_B] [options]`。ソースの再コンパイルなしで、次を指定できます。

| 引数 | 指定する値・省略時 |
| --- | --- |
| `--case NAME` | ファイル名が完全一致する1候補だけを読み込む。省略は全候補 |
| `--save-every N` | 1以上。config.save_everyより優先 |
| `--page-step N` | 1以上。config.page_stepより優先 |
| `--fps N` | 1〜1,000。config.fpsより優先 |
| `--ambiguous-width 1/2` | config.ambiguous_widthより優先。既定1 |
| `--width N` / `--height N` | 1〜10,000。0で自動へ戻す指定はできず、自動なら引数を省略する |
| `--memory-mib N` | 1以上。config.memory_mibより優先 |
| `--cell-width N` / `--cell-height N` | 1〜10,000。全グリッドの個別設定より優先 |
| `--grid-lines` / `--no-grid-lines` | 全グリッドの装飾罫線を強制指定 |
| `--dump` | 非対話モード。省略は対話表示 |
| `--help` | 引数の説明を表示して終了。IN/OUTなしでも使用可能 |
| `--` | オプション指定の終わり。以降はパスとして扱う |

例:

```bash
./viewer templates/data/in templates/data/out --case 0001.txt --page-step 30 --fps 20
./viewer templates/data/in templates/data/out --cell-width 4 --cell-height 2 --no-grid-lines
./viewer templates/data/in templates/data/out --width 100 --height 30 --memory-mib 512
```

名前が`--`で始まるパスは、`./viewer --dump -- --input.txt --output.txt`のように、オプションの後に`--`を置いてから指定します。`--case`に空文字は指定できません。

セル関係の引数はグリッドを追加したプログラムで効果を確認します。MINIMALのscalarだけの表示では盤面の設定を変えても盤面は現れません。

優先順位は、CLIの指定、コードの設定、省略時の既定値です。ただし10.2の個別GridOptionsは「共通設定の差分」ではなく、登録時に渡した設定全体である点に注意してください。

### 14.3 --dumpで接続を確認する

```bash
./viewer in.txt out.txt --dump
```

通常と同じ履歴作成処理を実行し、ケースごとの概要行と最初に開く画面を標準出力へ出します。端末の初期化やキー待ちはしません。概要行は次の順のタブ区切りです。

```text
CASE  名前  VALID/INVALID/UNKNOWN  FINAL/WINDOW END/PARTIAL  正式得点  フレーム数  診断
```

上の説明の空白部分は実際にはタブです。`--dump`は全履歴をCSV/JSONへ書き出す機能ではありません。`--width` / `--height`指定時の非対話画面は指定サイズを使い、対話時の「右端1列を空ける」処理とは表示幅が1列違う場合があります。

`ahcvis::load_cases`というC++側の履歴作成入口もありますが、引数・戻り値に内部の `detail` 型を使うテスト補助です。通常の接続は `run`、バッチ確認は`--dump`で完結します。内部の履歴を検査する具体例は `tests/recording.cpp` にあります。

### 14.4 終了コード

| コード | 意味 |
| ---: | --- |
| 0 | 正常終了。UNKNOWN FINALを含むこともある |
| 1 | 不正解答またはケースの生成エラーを含む |
| 2 | 引数、候補、その他の処理エラー |
| 3 | 保存予算超過・メモリ不足 |
| 4 | 対話端末を初期化できない |
| 130 | 対話実行または`--dump`の中断 |

終了コード0だけで、全ケースの正式採点まで接続できたと判断しないでください。`--dump`のVALIDと正式得点も確認します。最終条件違反と操作途中の失敗は、INVALIDという妥当性に加えてFINAL/PARTIALで区別します。

## 15. 記録したデータを各画面で使う

各画面・キー操作は共通側に用意されています。画面専用のコールバックは不要です。

| やりたいこと | 接続コードで用意するもの | 操作と表示 |
| --- | --- | --- |
| ケースを比較する | 同じProblemで読めるIN/OUTのファイル群 | `Tab`で一覧。静的値と保存末尾の動的値を表示 |
| 一覧の列を絞る | `metric` / `static_metric`の`show_in_list` | 非表示項目も`m`と履歴では確認可能 |
| 全scalarの推移を見る | 各フレームの`set`、必要なら`score` | `t`で全項目の表。変化する動的列だけ最小・最大を強調 |
| 問題のターンで移動する | `frame.info`の`turn` | `T`で保存済みturnへ。履歴では必要な場合にTurn列を表示 |
| 注目箇所へ移動する | `frame.info`の空でない`event` | `e`と`{` / `}`。イベントは間引いても残る |
| 2つのsolverを比較する | 追加コードなし。同じINへ2つのOUTを指定 | A/Bのフレームと同名グリッドの選択・スクロールが常に連動 |
| 同じ時点の別盤面を見る | 複数のグリッド | 単独OUTで`c`、`b`で側を変え、`[` / `]`で選択 |
| solverの新しい出力を読む | 次の呼び出しへ状態を持ち越さないProblem | ファイル更新後に`r`、候補の増減も反映するなら`R` |

有限ケースは最終フレーム、Windowedは保存区間の先頭で開きます。A/Bは**保存フレーム番号**で同期し、短い側は末尾に止まります。同じ保存番号でも問題上のturnが一致するとは限らないので、比較用の観測単位を揃えてください。通常は`--save-every 1`が確認しやすくなります。

左右で同じ用途のグリッドには同じ名前を付けます。登録順が異なっても、`[` / `]`で同名の盤面が選ばれ、`w a s d`で両側が一緒にスクロールします。`x`の差分強調は各OUTの前フレームを基準にします。グリッドを使わない場合も、詳細画面の動的・静的scalarのページ送りは両側に反映されます。

scalar履歴に追加の設定は不要です。静的値も各行へ表示しますが、極値の色は付きません。動的値でも $\mathrm{min}=\mathrm{max}$ なら強調しません。

A/Bで`t`を押すと、共通のFrame列の右にAとBの値が並びます。左右キーで両側の表示列が一緒に切り替わります。片側だけに操作説明があってもInfo列の位置は左右で同じです。Turn列は記録がある場合に表示しますが、両側の全保存フレームでTurnがFrameと一致するときは省きます。間引きや複数段階の記録で番号がずれると両側に表示します。

`=`で両方に記録がある最後の行を選べます。`b`で対象のOUTを選び、`m`でその行の値と操作説明を確認できます。片側が先に終了した後の行では、その側の各欄は`-`になります。

ファイルの照合規則、全キー、一覧のソート、再読み込みの状態保持は[OPERATIONS.md](OPERATIONS.md)を参照してください。使い方を一通り試すには[操作体験サンプル](../examples/masters2025_qual_tour/README.md)が適しています。


## 16. 必須設定と公開APIの索引

### 16.1 機能別の必須項目・省略できるもの

コードを追加した後、設定の不足をこの表で確認できます。コード番号は本文中の見出しです。

| 機能 | 最小限でユーザーが渡すもの | 省略できるもの | 対応コード |
| --- | --- | --- | --- |
| 動的scalar | 登録ID、各フレームの値 | ラベル、書式、一覧表示指定。未記録のフレームは未定義 | METRICS、OPTIONAL |
| 静的scalar | 登録ID、最初のpush前の値 | ラベル、書式、一覧表示指定。未記録のケースは未定義 | STATIC_METRICS |
| 一覧表示の選択 | 非表示にしたい項目の第3引数をfalseに | 指定しなければ全項目を表示 | LIST_METRICS |
| 正式評価 | validの得点、invalidの理由、またはunknown | invalidの得点、書式・大小設定 | MINIMAL、SCORE、INVALID、UNKNOWN |
| 暫定評価 | その時点の値 | 機能全体を省略可 | SCORE_D |
| 問題上の時点・イベント | 必要な`FrameInfo`の項目だけ | turnは未設定、phase/eventは空、finalはfalse | METADATA_D |
| 操作説明 | 文字列 | 機能全体を省略可 | SCORE_D、FRAME_NUMBER_D |
| 動的盤面1枚 | 長方形のセル配列を毎フレーム | 名前、H/W登録、見た目 | GRID_D。補助集計の例はNUMERIC_C/Dをセットで使用 |
| 構造体・tuple・pair | コピー可能な要素、型付きformatter、盤面 | 比較演算子、数値配列への変換 | COMPOSITE_C/D、TUPLE_C/D |
| 構造体の数値色分け | 型付きの色用数値取得関数とheatmap/palette | 色分け自体を省略可 | COMPOSITE_COLOR_C |
| 独自構造体の動的領域 | 所有メンバーの追加バイト数 | 固定長のみなら見積もり関数は不要 | OWNED_C/D |
| 名前付き盤面 | 一意の名前、IDに対応する配列 | 個別options | NAMED |
| 静的盤面 | 初回の配列 | 各フレームの盤面コピー | STATIC、COMPACT_STATIC |
| 複数盤面 | 初回に全ID、毎回の全動的盤面 | 静的盤面の再記録 | MULTI |
| 1行配列 | 連続配列 | 高さ・幅の別指定 | ROW_C/Dをセットで使用。既存配列があれば集計は不要 |
| フラット配列 | 配列、要素型、H、W | 中間の2次元配列 | FLAT_C/Dをセットで使用。既存配列があれば集計は不要 |
| 固定長C配列 | コンパイル時に縦横が決まる配列 | vectorへの変換、サイズの別登録 | RAW_ARRAY_MINIMAL |
| 可変長の山・列 | 各配列、固定のH/W、要素のformatter | 配置方向の既定値、空欄の手動処理 | PADDING_MINIMAL |
| 座標変換・上下反転 | H/W、必要ならbaseやreverse_rows | baseは0、上下反転はfalse | COORDINATE_MINIMAL |
| 保存型縮小 | 整数配列、保存先の整数型 | 元のSimの型変更 | COMPACT |
| セル幅・高さ | 変更したい項目だけ | 通常は全項目省略可 | GRID_OPTIONS |
| 座標・罫線 | 変更したいbool項目 | true/falseの既定値 | GRID_OPTIONS |
| 個別グリッド設定 | 名前とoptions | 共通設定を継承しないならコピー不要 | INDIVIDUAL |
| 独自セル書式 | 文字列を返す関数、セル型の前提 | 単行なら高さ、幅10でよければ幅 | FORMATTER |
| カテゴリ色 | 値とStyleの対応 | 未登録カテゴリ | PALETTE |
| ヒートマップ | heatmap=true | range、zero_center | HEATMAP |
| マーカー | 対象盤面、行、列 | 文字、色。1枚ならID | MARKER、STATIC |
| 軌跡 | ID、座標列 | 文字、色 | PATH |
| 固定壁 | down/right、初回登録 | outer=trueの指定、1枚ならID | WALLS |
| 動的壁 | そのフレームの壁全体 | 固定壁を使うフレームは省略可 | DYNAMIC_WALLS |
| 途中不正 | 失敗位置で理由付きreject | 不正時の独自UI | REJECT |
| 表示区間 | Windowedの指定、区間の記録方針 | 共通の逆シミュレーション | WINDOW |
| 中断協調 | 長い計算中のcheck_cancel | 通常の短い記録処理での追加呼び出し | CANCEL |
| 保存間隔 | 変更する場合だけsave_every | 既定1。初期・末尾・イベント等の保存は共通側 | SAMPLING_B |
| コピー前の間引き | FrameInfoとcapture。末尾はfinal=true | capture内のpushは不要 | LAZY_MINIMAL |
| 日本語・記号 | UTF-8文字列、1文字1セルならchar32_t | 通常の日本語を有効化する設定は不要。曖昧幅だけ端末に合わせる | JAPANESE_D、AMBIGUOUS_B |
| 一覧・再生・詳細 | ケースと保存済みデータ | 専用コールバック・画面実装 | 15節、追加コード不要 |
| scalar履歴 | フレームのscalar、必要なら暫定得点とFrameInfo | 表・極値計算の実装 | 15節、追加コード不要 |
| A/B比較 | 同じProblemで読める2つのOUT | 比較画面・連動処理の実装 | 15節、追加コード不要 |
| 再読み込み | ケースごとに作り直す補助状態 | 専用コールバック | 15節、追加コード不要 |
| 行・列サマリー | 対象方向への集計定義。構造体は抽出関数 | scalar定義、サマリーの手動更新 | 12節 |
| 実行設定 | 変更したい値だけ | AppConfigの既定値で開始可 | APP |

サンプルでの見え方は [FEATURES.md](FEATURES.md)、各問題の接続量と相違は [EXAMPLES.md](EXAMPLES.md)、入力・解答の生成方法は [SAMPLE_DATA.md](SAMPLE_DATA.md) にあります。

### 16.2 公開APIの呼び方索引

ここでの `board` は2次元配列またはGridView、`id`は対応するID、`value`は数値またはboolです。引数名は説明のための名前で、固定の変数名ではありません。

| 呼び出し | 戻り値 / 用途 |
| --- | --- |
| `config.metric(label={}, format={}, show_in_list=true)` | MetricId。動的scalarを1個登録 |
| `config.static_metric(label={}, format={}, show_in_list=true)` | StaticMetricId。静的scalarを1個登録 |
| `rec.set_static(static_id,value)` | ケースの固定値を最初のpush前に記録 |
| `rec.add_grid(name)` / `rec.add_grid(name, options)` | GridId。共通または個別の設定で登録 |
| `rec.frame()` | 新しいFrameBuilder |
| `frame.set(id,value)` | scalarを記録 |
| `frame.score(value)` | 暫定スコア |
| `frame.action(text)` | 操作説明 |
| `frame.grid(board)` / `frame.grid(id,board)` | 動的グリッドと設定した行列集計を保存 |
| `Summary::sum/mean/min/max/count(label={},format={})` | 既定の集計定義。12節 |
| `Summary::sum/mean/min/max/count<T>(label,extractor,format={})` | 型付き抽出関数を使う集計定義。12節 |
| `Summary::count_if<T>(label,predicate,format={})` | bool判定関数で個数を集計。12節 |
| `options.set_cell_formatter<T>(fn)` | 構造体等の表示関数を登録。const T&、またはconst T&とrow/colを受け文字列を返す |
| `options.set_cell_color_value<T>(fn)` | const T&から色に使う数値・bool・Valueを取得。任意 |
| `options.set_cell_extra_bytes<T>(fn)` | const T&からsizeof(T)以外の所有領域のバイト数を取得 |
| `dynamic_bytes(value)` | 標準string/vector/array/tuple/pair/optionalの追加領域を概算 |
| `frame.grid_as<T>(board)` / `frame.grid_as<T>(id,board)` | 指定整数型へ検査付きコピー |
| `rec.set_static_grid(board)` / `rec.set_static_grid(id,board)` | 静的グリッドを初回にコピー |
| `frame.marker(row,col,text="@",style={})` / IDを先頭に追加 | markerを追加 |
| `frame.path(id,positions,text=".",style={})` | 座標列へmarkerを追加 |
| `rec.set_static_walls(walls)` / IDを先頭に追加 | 固定壁を初回にコピー |
| `frame.walls(walls)` / IDを先頭に追加 | このフレームの壁をコピー |
| `rec.push(std::move(frame))` | フレームを履歴へ追加。1フレームにつき1回 |
| `rec.frame_count()` | 仮保持末尾を含む保存済みフレーム数、size_t |
| `rec.observation_count()` | 通知済みの元の観測数、size_t |
| `frame.info(FrameInfo)` | ターン・段階・イベント・finalを設定 |
| `rec.record(FrameInfo,capture)` | 保存対象の場合だけcapture(FrameBuilder&)を即時実行しpush |
| `padded_rows(rows,H,W,align=Begin)` | 行を固定サイズへ詰めたoptionalセルの所有配列 |
| `padded_columns(columns,H,W,align=End,bottom_first=true)` | 列を固定サイズへ詰めたoptionalセルの所有配列 |
| `padded_options<T>(formatter)` | `optional<T>`用formatter等を設定したGridOptions |
| `Coordinates{H,W,base=0}.xy(x,y)` / `.row_col(r,c)` | 検査した0始まりのCellPosition |
| `frame.marker(id,CellPosition,text="@",style={})` | 変換済み座標にマーカー |
| `rec.timeline(TimelineKind::Finite/Windowed)` | 初回push前に時系列の種類を設定 |
| `rec.finish(Evaluation)` | ケースの正式評価を設定し、記録を閉じる |
| `rec.reject(message)` | 不正解答としてケースを途中終了。戻らない |
| `rec.check_cancel()` | 中断要求があれば共通側へ制御を戻す |
| `GridView::row(values)` / `GridView::from(values,H,W)` | 元配列を借りる一時的なビュー |
| `WallGrid::from_down_right(down,right)` | 形と0/1を検査した壁データ |
| `walls1 \| walls2` | 同じサイズの壁をOR合成。新しいWallGrid |
| `Evaluation::valid(score)` | 正常評価。数値を直接受け取る |
| `Evaluation::invalid(message,score={})` | 不正評価。第2引数はValue、任意 |
| `Evaluation::unknown()` | 評価未接続 |
| `value_of(value)` | 数値・boolからValueへ変換。既にValueでも可 |
| `read_all(stream)` | 残りの内容をstd::stringとして読み込む |
| `run(argc,argv,config,build)` | アプリを実行し、終了コードを返す |

`run`のbuildは `(std::istream&, std::istream&, ahcvis::Recorder&)` で呼べるものです。MINIMALでは `Problem::operator()` がその条件を満たします。`std::ref(problem)`以外に同じ引数を受け取るラムダも渡せますが、通常は示した形を維持すれば十分です。

## 17. 困ったときとコード例の検証

### 17.1 つまずいたときの確認順

| 症状 | 確認すること |
| --- | --- |
| 状態が1つも表示されない | `rec.push`を実行したか。配布パーサで初期通知より前に失敗していないか |
| 初期状態だけない | 配布側のループ前にObserverを呼んでいるか |
| `missing dynamic grid` | 登録した全動的盤面を毎フレーム渡しているか |
| `grid shape/type changed` | 同じIDでサイズ・保存型を途中変更していないか |
| `composite grid requires set_cell_formatter` | グリッド登録前に`set_cell_formatter<T>`を設定したか。数値用formatterでは代用できない |
| `cell formatter type does not match` | 登録したTと配列の要素型が一致するか。数値用の設定と混ぜていないか |
| `cell callback types differ` | formatter・色・メモリの設定で同じTを使っているか |
| 構造体の一部の変化が強調されない | 変化した項目をformatterに含めているか。文字列に丸めた後も変わるか |
| `cannot overwrite static grid` | 静的盤面へさらにframe.gridしていないか |
| `marker outside grid` | row/colを逆にしていないか。負の値をsize_tへ変換していないか |
| 現在位置が常に`*`になる | pathにも現在位置を含めていないか。markerは上書きでなく重複表示。11.4節を確認 |
| `wall/grid shape mismatch` | downとrightの向き・寸法が11節の形か |
| 追加した壁で元の壁が消える | 動的壁を固定壁と明示的にOR合成したか |
| 設定した色や幅を引き継がない | 個別GridOptionsを新規作成していないか。CLI上書きがないか |
| formatterが例外になる・値がおかしい | 受け取るValueの型、参照キャプチャの寿命、セル幅・高さを確認 |
| 小数桁が変わらない | 渡した値が整数型ではないか。`score_options.format`は全得点欄に適用。型と書式の関係は5.1節を確認 |
| 次ケースの数値が前ケースの続きになる | ユーザー側の補助状態をProblemのメンバーやstaticに残していないか |
| 元の採点器と違う | 正式な採点入口まで呼んだか。観測が状態・乱数を変更していないか |
| `last observation skipped` | record方式で最後の通知にfinal=trueを付けたか。末尾が分からなければ13.1節の通常記録を使う |
| `T`で指定したturnへ移動できない | FrameInfoのturnを記録したか。その時点が間引かれていないか |
| A/Bで同じturnにならない | 同期基準は保存番号。観測の単位とイベントの保存点が異ならないか。15節を参照 |
| 記号を使うと列がずれる | 10.6節の幅確認パネルで端末の曖昧幅を調べ、ambiguous_widthを合わせる |
| サマリーだけの案内が出て盤面が見えない | 端末を広げるかzでサマリーを隠す。集計値はiの詳細でも確認可能 |
| 保存予算を超える | 13節の保存間隔・静的グリッド・保存型を検討する。再読み込み中は前回と新規分を同時に保持する |

最初はMINIMAL相当のscalar1個で、初期状態・1手目・最後・不正操作を確認します。その後で盤面、必要な統計、色を加えます。共通ヘッダを変更せず、配布コードへの通知と接続コードの編集に集中できます。

### 17.2 掲載コードの検証

この文書のC++ブロックをそのまま抽出して、指定した位置へ追加・置き換え、独立したプログラムとしてコンパイル・実行するスクリプトを同梱しています。

```bash
python3 tests/check_customize.py
python3 tests/check_customize.py --compiler clang++ --build build/customize_clang
```

掲載する70個のC++ブロックは、46通りの組み合わせと8個の完全なプログラムとして検査します。組み合わせは`check_customize.py`、独立したコードは`python3 tests/check_workbench_docs.py`でコンパイル・実行します。実施環境と結果は[TESTING.md](TESTING.md)を参照してください。

訪問回数のテストでは、初期位置・再訪時の加算・保存済みフレームの独立性・ケースごとの初期化を検査します。軌跡のテストでは、現在位置の除外と表示する長さの上限を検査します。grid_featuresのテストは、列ごとの集計と各マスの訪問回数の一致、キー操作、セル詳細の表示を対象にします。

この検証はPython 3.9以降とC++20コンパイラを使います。生成したソースも指定のbuild配下に残るため、断片を組み合わせた完全なコードを確認できます。MINIMAL・各機能の正常表示に加え、意図したPARTIAL、Windowed、グリッド名、座標、formatter等を検査します。本体の通常利用にはPythonは不要です。
