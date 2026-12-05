# 公開 API

`ToyGen/ToyGen.h` をインクルードします。座標・色は `Vector2` / `Vector3`、色の各成分は 0〜1 です。

| API | 用途 |
|---|---|
| `App::InitGame` / `ProcessInput` / `UpdateGame` | シーン初期化、入力、秒単位のフレーム更新をオーバーライドする |
| `AddObject` / `AddSphere` | シーンに Actor を追加する。球体の標準半径は 1。戻り値に位置・回転・倍率を設定できる |
| `SetSceneStyle` / `AddPointLight` | 背景、環境光、ブルームと点光源を指定する |
| `AddLines` / `AddTriangles` | 2 頂点で線分、3 頂点で三角形を描く。線分の不透明度は第 3 引数で指定できる（既定値は 1） |
| `Lines::SetPosition` / `SetVisible` | `AddLines` で作った線分群のワールド位置と表示を変える。頂点は位置からの相対座標 |
| `Lines::SetEndpoints` | 線分の頂点を差し替える。空または奇数個の頂点を渡すと線分が消える。既存の頂点を差し替える際は GPU の完了を待つ |
| `Lines::SetPolyline` | ローカル座標の点列を順につなぐ。2 点未満なら表示を消し、3 点以上で `closed = true` を指定すると閉じる。更新時の GPU 転送は描画側が扱う |
| `AddOrbitCamera` | カメラを有効にする。入力時に `Navigate`、更新時に `Aim` を呼ぶ |
| `Pressed` / `KeyDown` / `MousePressed` | 押したフレーム、押下中（押した瞬間を含む）、マウスボタンを押したフレームをそれぞれ判定する |
| `ReadMove2D` | WASD と矢印キーをまとめて読み取る。右が +X、上が +Y。同じ方向のキーは重複せず、反対方向は相殺する。斜め入力もベクトルの長さは 1 |
| `Pointer` / `Project` | マウス位置と投影点を、HUD と同じ仮想座標で返す。変換できない場合は空になる |
| `AddLabel` / `AddHudText` | 3D ラベルと画面固定のテキストを追加する。それぞれ `Place` と `SetText` で更新する |
| `MakeSphere` / `MakeRing` | 描画可能な球体と環状の頂点配列を生成する。球体は複数の Actor で共有できる |
| `MakeFlatMesh` | 三角形ごとの面法線を持つ頂点配列を作る。入力は表側から反時計回りになる 3 頂点の繰り返し。描画用インデックスは ToyGen が調整する |
| `MakeBox` | 指定した全幅・全高・奥行きの直方体を、ローカル原点を中心に生成する。寸法には有限の正値を指定する |
| `AddVisualObject` / `AttachObjectVisual` | Actor を新規作成／既存 Actor を使い、外観と操作用の `ObjectVisual` を取得する |
| `AttachVisual` | Actor に外観を追加する。戻り値は `Model`、`Texture`、`Procedural`、`None` |
| `SetAssetRoot` | 相対アセットパスの基準を指定する。空文字なら実行ディレクトリを基準にする |
| `Clock` | `Advance` で経過秒を進める。倍率変更、一時停止、初期化が可能 |
| `FixedStepper` | 一定のステップ幅と 1 回の上限回数を指定し、`Advance` で今回進める回数を得る。1 ステップ未満の時間は持ち越し、上限を超える整数ステップは破棄する。`Reset` で持ち越しを消す |
| `PlanSubsteps` | フレーム時間を上限以下の等しい小ステップに分け、回数と 1 ステップの秒数を返す。回数の上限を超える時間は繰り越さず破棄する |
| `PlatformTop` / `FindLanding` | XZ 平面に平行な矩形の足場を表す。下降する点が足場上面を横切る最初の位置と足場のインデックスを返す |
| `SpheresOverlap` | 各球の中心と半径から重なりを判定する。接する球も含む |
| `SweepSpheres` | 直線移動する2球の最初の接触時刻を、区間の始点を 0、終点を 1 とした割合で返す |

`Appearance::unlitStyle` は `lit = false` の手続き形状とテクスチャに適用します。不透明度は 0〜1、深度書き込みと背面カリングは個別に指定できます。既定値は不透明度 1、深度書き込みあり、両面描画です。

モデルを読み込めなければ、パスを出力して手続き形状と任意のテクスチャを使います。テクスチャを読み込めなければ指定色を使います。`None` はモデルも手続き形状も用意できない場合です。

`MakeFlatMesh` は縮退面をスキップし、入力の頂点数が 3 の倍数でない場合や有効な面がない場合に空を返します。従来の `ToyGen/Scene3D.h` からも呼び出せます。旧版でカリング補正のために渡していた第 2 引数は不要です。

`FixedStepper::Advance` は入力時間やステップ幅が有限の正値でない場合、または上限回数が 0 の場合に 0 を返します。

`PlanSubsteps` は入力時間やステップ時間の上限が有限の正値でない場合、または回数の上限が 0 の場合に 0 ステップを返します。`PlatformTop::ContainsXZ` は Y を使わず、矩形の端を含みます。`FindLanding` は交差時点の XZ 座標を判定し、重なる同じ高さの足場からは引数の並び順で最初の足場を選びます。`SpheresOverlap` には有限の非負半径を指定します。

`SweepSpheres` は各球に有限の座標と非負の有限半径を指定します。開始時点で接触していれば 0、区間内に接触がなければ空を返します。半径 0 は点として扱います。

`ObjectVisual` は `Source()` で採用した外観を返す。`SetPosition` と `SetRotation` は Actor を、`SetVisible` は追加した描画コンポーネントを操作する。作成できなかった場合は `Source()` が `None` になり、操作は何も行わない。ハンドルは Actor と描画コンポーネントの存続期間内で使う。
