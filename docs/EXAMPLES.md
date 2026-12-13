# サンプルの選び方と接続コードの読み方

各サンプルは目的を絞っています。**操作を覚えるならtour、接続を学ぶならmasters2025_qual、特定のAPIを取り込むなら機能別サンプル**から始めてください。共通ヘッダを編集する必要はありません。

## 最初に選ぶ例

| 目的 | ファイル | 読む範囲 |
| --- | --- | --- |
| 環境と全操作を確認 | [操作体験](../examples/masters2025_qual_tour/README.md) | READMEの手順。実装は読まなくてよい |
| 最小のscalar接続 | [templates/scalars.cpp](../templates/scalars.cpp) | 表示項目登録、コールバック、finish、main |
| 最小のグリッド接続 | [templates/grid.cpp](../templates/grid.cpp) | 上記とgrid・marker |
| 実際の配布libへ接続 | [masters2025_qual/problem.cpp](../examples/masters2025_qual/problem.cpp) | 入力・出力パーサ、観測、正式評価 |
| 大量の記録を間引く | [ahc026/problem.cpp](../examples/ahc026/problem.cpp) | `rec.record`、イベント、最後の通知 |

テンプレート2つは同梱の練習用`templates/lib.hpp`へ接続した、動く出発点です。最小必須設定をさらに絞った完全なコードは[CUSTOMIZE.md](CUSTOMIZE.md)の2節にあります。

## 実問題の接続例

フォルダ名は`examples/`配下です。各例には入力3件と実際に求解したOUTがあります。AHC026には同じ入力に対するA/Bの2解答があります。

| フォルダ | 表現する状態 | 取り込むときの着眼点 |
| --- | --- | --- |
| [masters2024_qual](../examples/masters2024_qual/problem.cpp) | 数値盤面、壁、2人の位置、隣接差 | 操作ごとの通知で盤面と位置を同じ時点に揃える |
| [masters2024_final](../examples/masters2024_final/problem.cpp) | 座標・速度・訪問数をscalarだけで表示 | Sim内部の衝突分岐を観測し、外側の最終判定まで採点する |
| [masters2025_qual](../examples/masters2025_qual/problem.cpp) | char32_t盤面、位置、収集数 | 配布パーサと採点関数へ短いコールバックを渡す標準形 |
| [masters2025_final](../examples/masters2025_final/problem.cpp) | 時間・収集数・8個の端点座標 | 連続座標を無理に盤面へ変換せずscalarで扱う |
| [masters2026_qual](../examples/masters2026_qual/problem.cpp) | 周期運動、被覆盤面、複数ロボット、状態表 | 全周期を採点した後、共通時刻0〜1000のWindowed履歴を作る |
| [masters2026_final](../examples/masters2026_final/problem.cpp) | 複数キャンバスと固定目標画像 | 登録済みの全動的グリッドを毎回記録し、最後の条件違反も評価する |
| [ahc026](../examples/ahc026/problem.cpp) | 可変長の箱の山、縦横配置、箱数 | padding、行列サマリー、lazy記録、20個搬出イベント、A/B |
| [ahc034](../examples/ahc034/problem.cpp) | 正負の土量、積載量、コスト | 0中心のヒートマップと行・列の土量合計 |
| [ahc050](../examples/ahc050/problem.cpp) | 文字盤面と生存確率分布 | 盤面ごとの設定、確率・期待値の小数書式 |

各例のTurnは、初期状態を0とした操作数です。Masters2026予選ではロボット別の解析順でなく、各ロボットを同時に動かした共通時刻です。`T`やscalar履歴で問題上の時点を確認でき、保存間隔を変えてもTurnは元の時点を保持します。

入力パラメータは静的scalarです。Masters2026予選の`robots`と`patrolled`もケースの固定値で、`patrolled`はその時刻までの訪問数ではなく**周期全体の被覆数**です。時刻ごとに変わるロボット位置とは分けて表示します。

### 配布コードとの接続とファイルの役割

Masters 6例には次のファイルがあります。

| ファイル | 役割 |
| --- | --- |
| `problem.cpp` | ユーザーが編集する接続コード。表示項目と記録内容を定義 |
| `lib.original.hpp` | 配布ツールのC++変換版。採点結果の比較基準 |
| `lib.hpp` | 観測通知を持つ採点コード。状態更新・入力検証・正式採点を担当 |
| `observer.patch` | 観測入口と通知位置を確認するための差分資料 |
| `baseline.cpp` | 基準採点器・空Observer・表示記録ありの3構成で採点結果を比較 |
| `generate.cpp` / `solve.cpp` | データ生成とサンプル解法。viewer実行時には使用しない |
| `data/in` / `data/out` | 生成した入力と解答 |

観測位置は問題ごとに選びます。初期通知、各操作後、早期returnがある分岐、採点関数の外側にある最終条件を確認してください。配布Simの状態を観測側から変更しないことが原則です。

AHC026/034/050の`lib.hpp`は学習用の参照モデルです。公式C++配布物ではありません。AHC034/050の同梱6解答は公式Rust採点器の得点とも照合済みで、AHC026は生成側PythonとC++モデルで独立照合します。生成元・制限・再現手順は[SAMPLE_DATA.md](SAMPLE_DATA.md)にまとめています。

Masters2024決勝のサンプル解法はローカルSimの真の現在位置・速度を使います。対話コンテストにそのまま提出できるsolverではなく、慣性・障害物・衝突を含む状態表示の教材です。

## 機能別の6サンプル

| フォルダ | データ | 学べること |
| --- | --- | --- |
| [grid_features](../examples/grid_features/problem.cpp) | 障害物迷路3件と貪欲な全域探索 | 固定地形、訪問回数、軌跡、動的壁、GridView、色、複数行セル |
| [composite_cells](../examples/composite_cells/problem.cpp) | 同じ迷路と解答 | 構造体、tuple、vectorを持つセル、静的pair、型付きformatter |
| [grid_summaries](../examples/grid_summaries/problem.cpp) | 同じ迷路と解答 | 数値・構造体・optional・静的文字盤面の集計、上下反転、カード |
| [japanese](../examples/japanese/problem.cpp) | 同じ迷路に日本語のケース名 | char32_t、UTF-8のformatter・ラベル・マーカー、記号と幅の確認 |
| [scalar_features](../examples/scalar_features/problem.cpp) | 8台へ80・144・208ジョブを貪欲割当 | 静的7・動的43項目、一覧の列選択、書式、ページ、履歴 |
| [case_gallery](../examples/case_gallery/problem.cpp) | 意図的に分類を作った40ケース | 一覧・カード、検索、並べ替え、Windowed、不正、生成エラー |

`grid_features`は入力を練習Simで一度だけ解析し、最初の観測で地形・壁・入力統計を保存します。補助の訪問カウンタはケース内のローカル変数で、A/Bや再読み込み時に作り直されます。

`scalar_features`の整数限界・NaN・Infは数値書式の確認用です。ジョブ割当の指標とは区別して扱います。`case_gallery`は問題上のTurnを付けず、Infoに人工ケースの種別を示します。履歴ではTurn列だけが省かれます。意図的な不正・生成エラーがあるので、全件起動の終了コードは1です。

各例の操作と期待値は[FEATURES.md](FEATURES.md)、日本語専用の確認は[JAPANESE.md](JAPANESE.md)を参照してください。

## メンバー向けの全操作サンプル

`masters2025_qual_tour`は操作体験用で、カスタマイズAPIを網羅する教材ではありません。岩のあるC問題から始まる $12\text{入力} \times 2\text{解答}$ と、3枚の盤面・10項目のscalarを使い、単独/A-B表示、フレーム・ターン・イベント、scalar履歴、盤面・サマリー、一覧・絞り込み、日本語、再読み込みとエラー処理を試せます。

`masters2025_qual`と同じ採点コードを使い、生成用の貪欲法は`masters2025_qual/greedy.hpp`を共有します。接続方法を学ぶときは小さい`masters2025_qual/problem.cpp`を参照し、操作は[tourの手順](../examples/masters2025_qual_tour/README.md)に沿って確認してください。

## 自分の接続へ取り込む順序

まずパーサ・採点入口とscalar1個を接続し、正式得点と初期・末尾を確認します。次に必要な盤面、位置、統計を追加します。グリッド設定・formatter・集計は、機能例から必要な部分だけをコピーしてください。

静的値は最初のpush前、全グリッドの登録も最初のpush前、動的盤面は毎フレーム、評価は最後、という順序を守ります。最後の通知を判別できなければ通常の`frame`→`push`を使い、判別できてコピー量が大きい場合だけ`record`を検討します。

操作や一覧をユーザー側で作る必要はありません。グリッドの枚数・scalarの数に応じて共通側が表示します。[CUSTOMIZE.md](CUSTOMIZE.md)の16節に、機能ごとに必要な設定とAPIの索引があります。
