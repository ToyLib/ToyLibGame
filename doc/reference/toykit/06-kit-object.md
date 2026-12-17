# 第6章 KitObject

[ToyKit API リファレンス目次](README.md)

Object Designer と SceneCapture Editor の配置物、C++ から配置するエフェクトを扱います。名前空間は `toy::kit` です。

| 作りたいもの | 使用する型と関数 | 所有者 |
|---|---|---|
| Object Designer で定義した配置物 | `ObjectData`、`PlaceObject` | シーンが配置先の Actor を管理 |
| 鏡、水面、HUD 用のカメラ | `SceneCaptureData`、`AttachCapture` | シーンが配置先の Actor を管理 |
| パーティクルやライトを持つ演出 | `EffectActorDesc`、`CreateActor<EffectActor>` | シーンが Actor を管理 |
| コードから生成し、表示や当たり判定を切り替える配置物 | [KitPrefab](02-kit-prefab.md) の `StaticObjectDesc`、`MakeStaticObject` | 呼び出し側が `unique_ptr<StaticObject>` を保持 |

## Object Designer の定義を配置する

[ObjectData.h](../../../ToyKit/include/KitObject/ObjectData.h) の `ObjectData` は、モデル、描画設定、当たり判定、音、パーティクルを保持します。`ReadObject` と `SaveObject` で読み書きし、`ObjectJson` で保存内容を確認できます。

通常は [Object Designer](../../../tools/Studio/ObjectDesigner/README.md) で保存した定義を **Layout → Refresh Assets → + Static** から `Object/<ID>` として選びます。`IScene::RefreshStudioObjects` が配置処理を登録するので、個別の生成関数は不要です。

[ObjectPlacement.h](../../../ToyKit/include/KitObject/ObjectPlacement.h) の `PlaceObject(actor, data, item)` は、生成したばかりの Actor にコンポーネントを追加します。位置は `ScenePlacement`、倍率は配置側の指定があればその値、なければ定義の値を使います。回転はモデルの補正と配置時の回転を合成します。プレビューと配置処理は `ApplyObjectMesh` と `ObjectData::Bounds` を共有します。

## SceneCapture を配置する

1. ランチャーの **SceneCapture Editor** で対象ゲームを選び、New または既存の定義を開きます。ID は英字で始め、英数字と単独のアンダースコアを使います。
2. **Capture** で Mirror、Water、Fixed を選びます。HUD 専用なら World surface の Enabled を外します。Apply preview で変更を反映します。Preview output で World（板ポリゴン）、Sprite（左上の小窓）、Both（両方）を即時に切り替えられます。World と Both では撮影カメラから独立した板を画面内に収めます。視点を動かした後は Fit surface で板全体に戻せます。表示の切り替えは保存されません。Update Hz が 0 の場合は毎フレーム更新します。
3. **Environment** で時刻・天候・霧を調整します。手動で光源を調整するには Sky を None または Space にします。Reset environment で晴天の正午に戻ります。環境とプレビュー用のカメラ位置は保存されません。
4. Save で `Studio/Captures/<ID>.json` に保存します。別名で保存するには ID を変更して Save As を選びます。
5. ゲームの Scene Editor で **Layout → + Static → Capture/<ID>** を選び、位置・Yaw・Scale を設定します。鏡は垂直、水面は水平、Fixed の視線はローカルの −Z 方向です。Water の反射対象は空です。
6. HUD にも出す場合は配置の **Capture ID** にシーン内で一意の名前を付け、Layout を保存してシーンを再起動します。**HUD → Image → Source → SceneCapture** からその名前を選び、位置とサイズを決めて保存します。参照先のないシーンでは画像は非表示になります。

同じ定義を複数配置するときは、それぞれ別の Capture ID を付けます。ワールド表示だけなら空欄でも構いません。個別に操作する場合は `IScene::CaptureActor(id)` で配置先を取得できます。

### キャラクターの視点を使う

**Fixed → Attachment → Player view** を押すと、板ポリゴンを無効にし、対象の上方 3 単位から前方を撮影します。ToyLib の Actor は +Z が前方、Fixed は −Z が視線なので、Y 軸に 180 度の回転を加えています。鬼退治の雪原では `PlayerCamera` にこの設定を使います。

| Mount | 動作 |
|---|---|
| World | Layout の位置と向きを保持 |
| Follow Actor | 対象 Actor の位置・向きに追従 |
| Follow Bone | 対象のスキニング用ボーンを基準に追従。標準 Hero の頭部は `skull` |
| Look At | Layout の位置から対象に向ける。Aim offset はワールド軸で注視点に加算 |

Follow position と Follow rotation を外した軸の基準は配置時の位置・向きです。Position offset は基準の向きで回転します。Follow scale は対象 Actor の倍率をオフセットとカメラの倍率に乗算します。Hide target はこのカメラの描画時だけ対象 Actor の描画コンポーネントを除外します。別 Actor の装備には適用されません。ボーンや対象を取得できない間は直近の有効な姿勢を保持します。

- **SceneCapture Editor** では Hero が仮の追従対象です。初期モーションと Reset Hero 後のモーションは Idle（standSS）です。Preview Hero で Animation を選択し、WASD を有効にしてメイン画面で移動・右ドラッグで旋回できます。追従オフセットやボーンの変更は即時に反映されます。撮影解像度などは Apply preview で反映します。
- **Scene Layout** の Attachment target は既定で Player です。NPC、仲間、通常の Static Object に一意な Target ID を付けると、このリストから選択できます。独自の配置処理では `BindPreview(item.position, actor)` などで対象を登録します。レイアウト保存後にシーンを再起動してください。
- **HUD** の Source には撮影側の Capture ID を指定します。対象側の Target ID は撮影対象を決めるために使います。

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
