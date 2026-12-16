# 第6章 KitObject

[ToyKit API リファレンス目次](README.md)

Object Designer の配置物と、C++ から配置するエフェクトを扱います。名前空間は `toy::kit` です。

| 作りたいもの | 使用する型と関数 | 所有者 |
|---|---|---|
| Object Designer で定義した配置物 | `ObjectData`、`PlaceObject` | シーンが配置先の Actor を管理 |
| パーティクルやライトを持つ演出 | `EffectActorDesc`、`CreateActor<EffectActor>` | シーンが Actor を管理 |
| コードから生成し、表示や当たり判定を切り替える配置物 | [KitPrefab](02-kit-prefab.md) の `StaticObjectDesc`、`MakeStaticObject` | 呼び出し側が `unique_ptr<StaticObject>` を保持 |

## Object Designer の定義を配置する

[ObjectData.h](../../../ToyKit/include/KitObject/ObjectData.h) の `ObjectData` は、モデル、描画設定、当たり判定、音、パーティクルを保持します。`ReadObject` と `SaveObject` で読み書きし、`ObjectJson` で保存内容を確認できます。

通常は [Object Designer](../../../tools/Studio/ObjectDesigner/README.md) で保存した定義を **Layout → Refresh Assets → + Static** から `Object/<ID>` として選びます。`IScene::RefreshStudioObjects` が配置処理を登録するので、個別の生成関数は不要です。

[ObjectPlacement.h](../../../ToyKit/include/KitObject/ObjectPlacement.h) の `PlaceObject(actor, data, item)` は、生成したばかりの Actor にコンポーネントを追加します。位置は `ScenePlacement`、倍率は配置側の指定があればその値、なければ定義の値を使います。回転はモデルの補正と配置時の回転を合成します。プレビューと配置処理は `ApplyObjectMesh` と `ObjectData::Bounds` を共有します。

## エフェクトを配置する

[EffectActor.h](../../../ToyKit/include/KitObject/EffectActor.h) の `EffectActor` は `toy::Actor` の派生クラスです。ワールド座標に単独で配置するか、`StaticObject` に取り付けます。取り付けた場合は親のローカル座標をワールド座標に変換して追従し、親が破棄されると自身も終了します。[焚き火の配置例](../../toykit/field.md) を参照してください。

## 以前の C++ コードからの移行

| 旧 API | 現在の API |
|---|---|
| `KitPrefab/StudioObject.h`、`StudioObject` | `KitObject/ObjectData.h`、`ObjectData` |
| `data.ApplyMesh(mesh)` | `KitObject/ObjectPlacement.h` の `ApplyObjectMesh(mesh, data)` |
| `data.Place(actor, item)` | `KitObject/ObjectPlacement.h` の `PlaceObject(actor, data, item)` |
| `KitPrefab/EffectObject.h`、`EffectObject`、`EffectObjectDesc` | `KitObject/EffectActor.h`、`EffectActor`、`EffectActorDesc` |

既存の `ToyKit.Object.1` ファイルとレイアウトの `Object/<ID>` はそのまま使えます。
