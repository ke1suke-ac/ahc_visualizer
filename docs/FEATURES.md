# 機能別サンプルの確認手順

特定の表示機能を試すためのガイドです。全操作を順に体験したい場合は[メンバー向け操作体験](../examples/masters2025_qual_tour/README.md)、キーの詳細は[OPERATIONS.md](OPERATIONS.md)を使ってください。各サンプルの選び方と取り込むコードは[EXAMPLES.md](EXAMPLES.md)にあります。

ルートのREADMEがあるフォルダで、例えば次のように起動します。

```bash
python3 build.py grid_features composite_cells grid_summaries scalar_features case_gallery japanese ahc026
./build/local/grid_features examples/grid_features/data/in examples/grid_features/data/out
./build/local/scalar_features examples/scalar_features/data/in examples/scalar_features/data/out
./build/local/case_gallery examples/case_gallery/data/in examples/case_gallery/data/out
```

WindowsではPythonのコマンド名を環境に合わせ、実行ファイルに`.exe`を付けます。まず100列×30行程度で試し、各節で小さな画面も確認します。行・列・フレーム番号は0始まりです。

## 最初の5分

1. `grid_features` を開く。`0000.txt` の279番で停止し、`ratio=1.0000` になっていることを確認する。
2. `Home`、`Space` の順に押す。ロボットの移動と軌跡を見て、もう一度 `Space` で止める。`]` で訪問回数・符号付き値・1行配列・文字盤面に切り替える。
3. `scalar_features` を開く。静的7項目と動的43項目が別々の欄で複数行に並ぶ。画面を60列×16行へ縮め、`J` / `K` で固定値、`j` / `k` で動的値のページを切り替える。`m` で丸める前の整数や長いラベルを見る。
4. `case_gallery` を開き `Tab`。40件の一覧から `v` で末尾状態のカードへ切り替え、`/` に `partial` と入力してEnter。不正操作の直前まで残った状態を開く。
5. 詳細画面の `?` でヘルプ、`q` で終了する。`case_gallery` は意図的なエラーを含むため終了コード1で正常。

## フレームと再生

| 機能 | サンプルと操作 | 期待する表示・動作 |
| --- | --- | --- |
| 有限ケースの初期位置 | grid_featuresを起動 | `Frame 279/279`、停止状態 |
| 周期・無限問題の表示区間 | Masters2026予選、またはgalleryの`03_window.txt` | `WINDOW END`、初回は0番。正式得点は周期解析または問題側の評価値 |
| 前後1フレーム | 左右、または`h` / `l` | 1ずつ移動し、上下限で止まる |
| 先頭・末尾 | `Home` / `End` | 0番 / 最後の保存済み番号 |
| フレーム指定 | `g` → `17` → Enter | 17番へ。存在しない大きい番号は末尾へ |
| 標準Page幅 | grid_featuresでHome → PageDown | 10番へ。PageUpで0番へ |
| コードでPage幅指定 | scalar_featuresで同操作 | `config.page_step=7` により7番へ |
| CLIでPage幅上書き | scalar_featuresを`--page-step 13`で起動 | 13番へ。コード設定よりCLIを優先 |
| 再生・停止 | `Space` | 再生中にフレームが進む。末尾で押すと0番から再生 |
| 速度 | `+` / `-`、または`--fps 20` | fps表示が変わる |
| ケースの再訪 | `g`で移動 → `n` → `p` | 元のケースの記憶したフレームに戻る。移動は一覧のソート順・絞り込みに従う |
| 正式・暫定スコア | grid_features、AHC034など | `Final score`とフレームごとの`provisional`を別表示 |
| 操作の説明 | Masters2025予選・2026決勝 | Move/Carry/Roll、Paint/Copy/Clearと引数などが変わる |

保存済みの履歴を表示しているため、戻る操作でSimを逆実行しません。最初の閲覧までに全候補の履歴を計算します。起動時の`loaded`表示でも確認できます。

## グリッドとセル

`grid_features` の5つのグリッドを `[` / `]` で切り替えます。map・visits-frontier・signed-offsetは入力と同じ縦横、column-visitsは1行×入力の列数です。char32だけは文字表示を確認する固定の2行×4列です。

| 機能 | 確認場所・操作 | ソースで使う機能 |
| --- | --- | --- |
| 静的盤面とカテゴリ色 | `map`。地形は固定、ロボットだけ動く | `set_static_grid`、`palette` |
| 軌跡・複数マーカー | `map`のHome、`i` → `0 0` → Enter | `frame.path`、`frame.marker`。現在位置は軌跡から除外。開始位置ではRobotとStartが重なり、盤面上は`*` |
| 動的整数盤面 | `visits-frontier` | 訪問回数を毎フレーム保存 |
| 1次元データの2次元表示 | 同上 | `GridView::from(values,H,W)` |
| 保存型の縮小 | 同上 | uint32のカウンタを`grid_as<uint16_t>`で検査付き保存 |
| 固定・動的な壁と合成 | map、visits-frontier | `set_static_walls`、`frame.walls`、`WallGrid::from_down_right`、`operator\|` |
| 壁の意味 | visits-frontierを再生 | 未訪問／訪問済み領域の境界が動く。探索状況の注釈であり、新しい通行制約ではない |
| 固定範囲ヒートマップ | visits-frontier | `range={0,8}`。8を超える訪問回数は色だけ上限へ、数値は保持 |
| 符号付きヒートマップ | signed-offset、またはAHC034 | `heatmap`、`zero_center`。正・負で色が変わる |
| 自動範囲の共通化 | signed-offsetをケース間で切り替え | 同名盤面の全ケース・全フレームから範囲を決める |
| セル幅・高さと複数行書式 | signed-offset | 6列×2行。上段は値、下段は行・列。`formatter`を指定 |
| 1行配列 | column-visits | `GridView::row`。元の盤面の列ごとの訪問回数。初期位置を含む全訪問を行方向に合計 |
| char32_t | char32、`i` → `0 2` | 通常の日本語はそのまま表示。矢印→や四角■もそのまま表示し、曖昧幅を設定できる |
| 変更セル強調 | visits-frontierを少し進めて`x` | 前フレームと変わったセルを強調。もう一度で解除 |
| 画面からはみ出る盤面 | `n`で大きいケース、`w a s d` | 盤面内をスクロール |
| セル値の詳細 | `i` → 行と列 → Enter | 元の値・formatterの結果・同じセルの各マーカーを確認 |
| 固定目標と複数動的盤面 | Masters2026決勝で`[` / `]` | targetとlayer群を切り替えて結果を比較 |
| 罫線と問題の壁 | `--no-grid-lines`でvisits-frontierを表示 | 装飾罫線は消えるが、問題側が渡した壁は残る |

column-visitsは列ごとの集計なので、表示上の行は常に0です。元のrow/col/stepはscalar欄で確認し、座標値そのものをグリッドのセル値にはしません。signed-offsetは各セルと現在位置の差を`行差 + 0.5 × 列差`で表した表示用の数値場で、距離・得点ではありません。char32はシミュレーションとは無関係の固定文字配列です。

mapの軌跡は現在位置を含む直近24回の観測位置です。現在位置と同じ座標を表示用の軌跡から全て除くので、開始位置以外ではRobotが軌跡と重なりません。RobotとStartはセル幅を超えるため盤面上では一部だけ表示され、`i`で全文を確認できます。

盤面を省略する場合はscalar_featuresまたはMasters2024決勝・2025決勝を参照してください。汎用の自由座標描画機能はありません。

## 構造体・tuple・pairのセル

`composite_cells`はgrid_featuresと同じ3盤面を使います。`0000.txt`を開くと279番から始まり、`[` / `]`で次の4グリッドを切り替えられます。

| グリッド | 要素と確認内容 |
| --- | --- |
| cells | 構造体Cell。地形、訪問回数、最後の訪問時点を保存。2行表示と訪問回数のヒートマップ。Pがあるセルはiで数値を確認 |
| column-tuples | tupleの1行配列。各列の訪問回数と、訪問済みセルの個数。列が元盤面に対応し、表示上の行は常に0 |
| recent-visits | vectorを持つVisitLog。各セルへの直近4回の訪問時点を保存。追加メモリの見積もりも指定 |
| static-pairs | charとstringのpair。地形とopen/blockedを初回だけ保存。標準型の追加メモリは自動見積もり |

Homeで初期状態に戻り、cellsの`i`へ`0 0`と入力すると`n=1`・`last=0`・`color value: 1`を確認できます。recent-visitsの同じ位置は`0`です。フレームを進めて戻しても、過去の訪問回数・リストは変更されません。`x`ではformatterの文字列が変わったセルを強調します。非表示のメンバーだけの変化を検出する機能ではありません。

通常の記録関数はframe.grid / set_static_gridのままです。型付きformatter、色に使う値、追加メモリの設定は[CUSTOMIZE.md](CUSTOMIZE.md)の8節を参照してください。

## 行・列サマリー

```bash
python3 build.py grid_summaries ahc026 ahc034
./build/local/grid_summaries examples/grid_summaries/data/in examples/grid_summaries/data/out
```

| 確認内容 | 操作と期待結果 |
| --- | --- |
| 数値の集計 | 最初の盤面の右側に訪問合計と訪問済セル数、下側に合計と最大。0000の最終状態では0行目の訪問合計28、訪問済22、0列目の合計12 |
| 画面外も含む集計 | `d`で横移動しても、同じ行の訪問合計は変わらない。縦移動でも同じ列の合計は変わらない |
| 構造体 | `]`。訪問合計・壁の数と、壁を分母から除く列平均。追加の盤面変換は不要 |
| 空欄・反転 | もう一度`]`。未訪問は空欄、初期訪問は0ターン。0行目は下。個数は空欄を数えない |
| 静的地形 | もう一度`]`。壁の個数はフレームを移動しても変わらない |
| 省略しない値 | `i`→`0 0`→Enter。セルと行・列の全集計。`z`で非表示にしても参照可能 |
| カード | 単独OUTで起動し`Tab`→`v`。訪問回数グリッドは設定でサマリー表示を許可。他のグリッドは既定で非表示 |
| A/B | AHC026をOUT2個で起動。`z`で両側を切替。フレーム操作は常時同期 |
| 狭い画面 | 集計と盤面の場所が確保できないと案内を表示。`z`で隠すと盤面の表示領域が戻る |
| 実問題 | AHC026で山ごとの箱数、AHC034で行列の土量。最終土量はすべて0 |

個々のサマリーをscalar履歴やケース一覧の数値列には追加しません。設定の完全な例は[CUSTOMIZE.md](CUSTOMIZE.md)の12節にあります。

## scalar

| 機能 | scalar_featuresでの確認 |
| --- | --- |
| 固定幅と自動折り返し | ラベル10列＋空白1列＋値10列。画面を広げると横の項目数が増える |
| 複数行・ページ | 動的43項目。60列×16行では4ページになり、`j` / `k`で移動 |
| 静的scalar | jobs、machines、min_job、max_job、sum_jobs、lowerbound、mean_job。入力から1回だけ算出し、Home/Endでも変わらない |
| 静的scalarのページ | 60列×16行では2ページ。`J` / `K`で移動し、動的scalarのページとフレーム位置は変わらない |
| 一覧に出す項目 | jobs・machines・completed・total・8台の負荷だけを表とカードに表示。残りは登録時の第3引数falseで省略 |
| 非表示の項目を調べる | 詳細と`m`ではmin_jobや数値境界の項目も表示 |
| 静的scalarでソート | 一覧の`s`に`p1 desc`、Home。jobsが208の0002.txtが先頭。`m`で静的番号を確認 |
| ラベル省略時の既定値 | `v11`。`config.metric()`の戻り値を普通に記録する |
| 長いラベル・整数 | `m`で`worker_0_long_load_label`と整数全桁を見る |
| int64の最大・最小、uint64の最大 | `9223372036854775807`、`-9223372036854775808`、`18446744073709551615`を詳細表示 |
| double・桁数 | util群は小数点以下4桁、scientificは指数表記5桁 |
| bool | busy群、v11がtrue/falseで変わる |
| 未設定 | undefinedは`-`、初期フレームのutil群も`-` |
| NaN・正負の無限大 | fmt_NaN、fmt_+Inf、fmt_-Inf。未設定とNaNは詳細表示で区別できる |
| 詳細の折り返し・スクロール | `m`の画面で上下/j/kは1行、PageDown/PageUpは画面単位、Home/Endは先頭・末尾 |
| 詳細からヘルプへの往復 | `m`でスクロール → `?` → Esc。元の詳細とスクロール位置へ戻り、もう一度Escで元画面へ |
| ページ末尾の操作 | 狭い画面で`j`を末尾以降も繰り返した後、`k`で直前のページへ戻れる |
| scalarのみのケース比較 | `Tab` → `v`。各ケース末尾のscalarをカードで表示 |

これらの極端な数値は書式確認用で、ジョブ割当の統計ではありません。実際の統計はcompleted、total、loads、counts、busy、util群です。型ごとの保存精度と値によるソートは共通テストでも検査しています。

## 全scalar履歴の色を確認する

`scalar_features`を起動し、`t`でscore・動的43項目・静的7項目の表を開きます。問題上のターンと操作説明を記録するためTurn・Info列も表示されます。左右キーで後半の列へ移動すると、uint64最大値、負数、未定義、NaN、無限大も確認できます。静的scalar・定数・有効値1個だけの列・未定義だけの列は強調なしです。変化する動的scalarと暫定スコアでは最小を青、最大を黄で示します。選択行の通常の背景色は残ります。幅を狭くして列切替、上下で行選択、mで長いラベルと値の詳細、Enterで移動を確認してください。

A/Bの履歴では、左端のFrameが1列で、左右キーを押すと同じ見出しが両側に並ぶことを確認します。`ahc026`を`--save-every 10`で起動すると、FrameとTurnが異なるため、両側にTurnとInfoが表示されます。`=`で両方に記録がある最後の行を選び、`m`で詳細を開いて`b`で同じ行のAとBを見比べます。Escで表に戻り、Enterで両方の盤面が選択行へ移ることを確認します。

A/Bの同期は保存番号を基準にします。両solverで保存点が異なる場合、同じ番号でもRawやTurnは異なります。`--save-every 1`で操作数を比較する例も試せます。短い側の末尾に達しても、長い側は操作対象にかかわらず移動できます。

## ケース一覧と状態

| 機能 | case_galleryでの操作と期待結果 |
| --- | --- |
| 同名だけを候補化 | 起動時`matched=40 input-only=1 output-only=1`。片側のファイルは候補外 |
| 辞書順 | 初期は`00_grid.txt`。番号部分を数値として扱わず、`1.txt` → `10.txt` → `2.txt`の順 |
| 一覧とカード | `Tab`、`v`で切り替え。カードは保存末尾の状態 |
| ケース選択とページ | 上下 / `j k`、PageUp / PageDown。Home / Endで端の候補 |
| 選択ケースを開く | Enterは末尾。Tab / Escはそのケースで記憶しているフレーム |
| 名前検索と解除 | `/` → `partial` → Enter。解除は`/` → 空のままEnter |
| 0件の検索 | 存在しない文字列を検索すると`No cases match` |
| 名前・得点・scalarでソート | `s` → `score desc`、`name asc`、`3 desc`、静的値の`p1 desc`など。番号は各種類の登録順で1始まり（非表示でも番号は変わらない） |
| 元の値でソート | 大きい整数や表示上の丸めに依存しない。scalar_featuresも利用可能 |
| 正常・不正・生成エラーの絞り込み | `f`で全40 → 正常24 → 不正8 → 生成エラー4 → 全40 |
| 一覧のscalar列ページ | 80列幅の数値表で`o` → ratio、`u` → seed/amount。stepは詳細専用 |
| 一覧のscalar詳細 | `m`は選択ケースの固定値と末尾の動的値を表示。表・カードから省略したstepも確認できる |
| 比較対象の名前 | `00_grid`から一覧カードに入り、`02_other`を検索すると`No grid named board` |
| 比較グリッドの変更 | カードの`[` / `]`で選択ケースの盤面名を選ぶ。grid_featuresでは5枚を比較可能 |
| 選択カードのスクロール | grid_featuresの大きいケースで`W A S D` |
| scalarカード | `01_scalar`を検索。盤面がなくても末尾の値を表示 |
| 正常有限 | `00_grid`、`VALID FINAL`、60/60 |
| Windowed | `03_window`、初回0/60、Enterで開くと60/60 |
| 固定1フレーム | `04_static`、0/0。再生しても進まない |
| 操作途中の不正 | `05_partial`、`INVALID PARTIAL`、11/11。12手目の直前まで保存 |
| 最終条件違反 | `06_invalid`、`INVALID FINAL`。最後まで記録後に不正判定 |
| 得点未接続 | `07_unknown`、`UNKNOWN FINAL`、正式得点`-` |
| 記録APIエラー | `08_error`、`UNKNOWN PARTIAL`、7/7、`grid shape/type changed`。生成エラーフィルタで抽出可能 |
| 日本語と空白を含む名前 | `日本語 空白.txt`を読み込める。UI上でも日本語を表示 |

生成エラーの例は、誤った使い方を診断するために途中で盤面形状を変えています。実際の問題では同じグリッドの形状・保存型を途中で変えないでください。

## 比較・履歴・再読み込み

AHC026の入力3件に対して、異なる2つの貪欲法のOUTを同梱しています。

```bash
python3 build.py ahc026
./build/local/ahc026 examples/ahc026/data/in examples/ahc026/data/out examples/ahc026/data/out_b --save-every 10
```

端末を160列×40行程度へ広げると見やすくなります。最終状態は全箱が搬出された空の盤面なので、Homeで初期状態に戻して確認します。

| 機能 | 操作と期待結果 |
| --- | --- |
| A/B初期表示 | 0000.txtは正式スコアA=8886、B=9161。Rawの末尾はA=367、B=343 |
| 同期操作 | Homeで両側の先頭、lで両側の次フレーム。bで操作対象を変えても同期は続く |
| ジャンプ | gで番号指定、Tで操作対象側のturnを指定。履歴・イベント一覧からの移動も両側へ反映 |
| グリッド比較 | `[` / `]`で同名グリッドを選び、`s`・`d`で両側をスクロール。`b`で操作側を変え、`w`・`a`で両側が元の位置に戻ることを確認 |
| 同じOUTの2面 | OUT_Bを省略して起動しc。同じフレームの異なるグリッドや範囲を表示できる。`Y`でグリッドとスクロールの連動を切り替え |
| イベント | Home、}で最初の20個搬出イベントへ。eで一覧から移動 |
| scalar履歴 | `t`でFrame列を共有したA/B表。左右キーで両側の列を同時に切り替え。`=`で最後の共通行、`m`で行詳細、`b`で詳細の対象を切り替え。静的値・一定値は強調なし |
| 時点の識別 | Frame・Raw・Turn・phaseは同じ行。mで全体を確認。保存番号と操作数の違いに注意 |
| 保存間隔 | --save-every 10でAの0000は47保存フレーム。末尾は操作367の状態 |
| 不規則配列 | 各山は1行の可変長配列。右側の空きは空白で、数値0と区別。2回]で縦の山表示。縦表示は200行の下詰めなので、sの長押しで下側へ移動 |
| A/B一覧 | Tab、s、diff desc、Enterで差の大きい順。0002が先頭になる。u/oでscalar列 |
| 再読み込み | OUTを別の合法解へ更新してr。全候補を取り直すときはR |
| 読み込み失敗 | 試験用コピーで対象OUTを一時的に移動してr。PREVIOUS resultsと前回の表示が残る |
| 狭い端末 | 60列へ縮めると盤面は選択側のみ表示。`t`の履歴はA/Bを並べたまま、1ページの列数が減る |

配列・上下反転・1始まり座標はCUSTOMIZE.mdのPADDING_MINIMAL/COORDINATE_MINIMALでも個別に試せます。これらは機能説明用の固定データで、IN/OUTの内容は使いません。実問題の接続例はAHC026を使います。

`tests/workbench.cpp`が保存間隔・末尾・イベント・座標・壁・配列・比較・履歴を検査し、`tests/workbench_pty.py`がA/Bのキー操作、成功/失敗する再読み込み、フォルダへのケース追加、狭い画面、端末復元を実際のPTYで確認します。

`tests/check_sampling.py`は5問題16ケースについて、保存間隔10/1000000でも、残した盤面・scalar・操作説明・正式評価が間隔1の対応する状態と一致することを検査します。`tests/check_ab_samples.py`はAHC026のA/B計6解答を3種類の保存間隔で照合します。

## 起動引数・端末・異常時

以下は先ほどの起動コマンドの末尾へ付けます。コマンド全体の例はREADMEも参照してください。

| 機能 | 確認方法 |
| --- | --- |
| ファイル引数 | IN/OUTをそれぞれ`data/in/0000.txt` / `data/out/0000.txt`にして1件だけ開く |
| 候補を指定 | `--case 0001.txt`。galleryは`--case 00_grid.txt` |
| 日本語パス | galleryで`--case "日本語 空白.txt"` |
| 手動画面サイズ | `--width 80 --height 24`。自動取得とは別にレイアウトを固定 |
| セル幅・高さの上書き | grid_featuresに`--cell-width 8 --cell-height 2` |
| 装飾罫線 | `--grid-lines` / `--no-grid-lines` |
| 非対話表示 | `--dump`。全履歴を構築し、概要と初期画面を標準出力へ。ターミナルがなくても使える |
| 予算超過 | AHC034に`--memory-mib 1 --dump`。保存予算超過で終了コード3。部分的な成功扱いにしない |
| 引数ヘルプ | `viewer --help` |
| アプリ内ヘルプ | `?`、Escで戻る。プロンプト入力中のEscは入力を取り消す |
| 最小画面サイズ | 40列×12行へ縮めると拡大を案内。通常は41列以上が必要 |
| リサイズ | 起動後に端末を拡大・縮小し、盤面とscalarの再配置を確認 |
| 終了と復元 | `q`、Ctrl+C。終了後の入力エコーとカーソルが正常なことを確認 |
| 不正な引数・パス | 存在しないパスや`--page-step 0`で説明付きエラー、終了コード2 |

色・罫線・キー長押し・日本語パスは、実際に使うWindows/Ubuntuの端末でも確認してください。キー操作の自動テストはLinux PTYを対象にします。Windows向けGCC/Clangの確認範囲はコンパイル・リンクです。実端末での確認手順と検証範囲は[TESTING.md](TESTING.md)を参照してください。

## 日本語と記号

`japanese`には日本語名の3ケースと8グリッドがあります。通常の地形・訪問回数に加え、固定記号一覧、1列/2列の幅確認、未対応文字のコード表記、罫線を切り替えられます。[JAPANESE.md](JAPANESE.md)の手順で端末の幅に設定を合わせてください。

## 接続と操作を確認できたら

新しい問題へ取り込む場合は、必要な機能の設定・記録部分だけを使います。表示機能を体験するための人工的な値やエラーは、自分の接続コードには不要です。最小構成とコード例は[CUSTOMIZE.md](CUSTOMIZE.md)、自動検証は[TESTING.md](TESTING.md)を参照してください。
