# ToyGen 宣言索引

[機能別の説明](README.md)

`tools/Scripts/manual_index.py` で更新します。型名はファイル内の宣言を探す手掛かりです。自由関数やメンバー、条件付き宣言の詳細はヘッダーを開いてください。
統合は入口、直接はその include 先、個別はその他のヘッダーです。内部用の型も含みます。


## ToyGen

| 宣言元 | 型名の手掛かり | 読み込み |
|---|---|---|
| [`ToyGen/Canvas2D.h`](../../../ToyGen/include/ToyGen/Canvas2D.h) | `GridCell`, `Grid2D`, `Rectangle`, `CellGrid2D`, `Canvas2D`, `KeyRepeat` | 個別 |
| [`ToyGen/Gradient.h`](../../../ToyGen/include/ToyGen/Gradient.h) | `Gradient` | 直接 |
| [`ToyGen/Scene3D.h`](../../../ToyGen/include/ToyGen/Scene3D.h) | — | 個別 |
| [`ToyGen/ToyGen.h`](../../../ToyGen/include/ToyGen/ToyGen.h) | `Clock`, `Substeps`, `FixedStepper`, `PlatformTop`, `Landing`, `Appearance`, `VisualSource`, `ObjectVisual`, `SceneStyle`, `PointLight`, `OrbitView`, `OrbitCamera`, `Label`, `HudText`, `Point`, `PointCompute`, `ComputeStorage`, `ComputeProgram`, `PointCloud`, `Lines`, `Trail`, `PixelColor`, `PixelArt`, `App` | 統合 |
