# 公開 API

`ToyGen/ToyGen.h` をインクルードします。座標・色は `Vector2` / `Vector3`、色の各成分は 0〜1 です。

| API | 用途 |
|---|---|
| `App::InitGame` / `ProcessInput` / `UpdateGame` | シーン初期化、入力、秒単位のフレーム更新をオーバーライドする |
| `AddObject` / `AddSphere` | シーンに Actor を追加する。球体の標準半径は 1。戻り値に位置・回転・倍率を設定できる |
| `SetSceneStyle` / `AddPointLight` | 背景、環境光、ブルームと点光源を指定する |
| `AddLines` / `AddTriangles` | 2 頂点で線分、3 頂点で三角形を描く |
| `AddOrbitCamera` | カメラを有効にする。入力時に `Navigate`、更新時に `Aim` を呼ぶ |
| `Pressed` / `KeyDown` / `MousePressed` | 押したフレーム、押下中（押した瞬間を含む）、マウスボタンを押したフレームをそれぞれ判定する |
| `Pointer` / `Project` | マウス位置と投影点を、HUD と同じ仮想座標で返す。変換できない場合は空になる |
| `AddLabel` / `AddHudText` | 3D ラベルと画面固定のテキストを追加する。それぞれ `Place` と `SetText` で更新する |
| `MakeSphere` / `MakeRing` | 描画可能な球体と環状の頂点配列を生成する。球体は複数の Actor で共有できる |
| `MakeFlatMesh` | `ToyGen/Scene3D.h` から、三角形ごとの面法線を持つ頂点配列を作る |
| `AddVisualObject` / `AttachObjectVisual` | Actor を新規作成／既存 Actor を使い、外観と操作用の `ObjectVisual` を取得する |
| `AttachVisual` | Actor に外観を追加する。戻り値は `Model`、`Texture`、`Procedural`、`None` |
| `SetAssetRoot` | 相対アセットパスの基準を指定する。空文字なら実行ディレクトリを基準にする |
| `Clock` | `Advance` で経過秒を進める。倍率変更、一時停止、初期化が可能 |

モデルを読み込めなければ、パスを出力して手続き形状と任意のテクスチャを使います。テクスチャを読み込めなければ指定色を使います。`None` はモデルも手続き形状も用意できない場合です。

`ObjectVisual` は `Source()` で採用した外観を返す。`SetPosition` と `SetRotation` は Actor を、`SetVisible` は追加した描画コンポーネントを操作する。作成できなかった場合は `Source()` が `None` になり、操作は何も行わない。ハンドルは Actor と描画コンポーネントの存続期間内で使う。
