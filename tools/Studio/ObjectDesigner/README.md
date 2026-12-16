# Object Designer で小物を作って配置する

[制作ガイド](../../../doc/toykit/README.md) · [Studio の準備](../../../doc/toykit/character-workflow.md) · [地形と配置](../../../doc/toykit/field.md)

ランチャーの **ToyLib Studio → Object Designer** を開きます。Character Designer と同じくゲームとは独立したツールです。ここでは OniTaiji のモデルを使い、上に乗れるレンガを作ります。

## レンガを作る

1. **Game** で OniTaiji を選びます。`Game/<ゲーム名>/Studio/` があるゲームが候補です。1 件なら自動で開きます。
2. **New → Studio/Objects/brick.glb** を選び、ID に `StepBlock` と入力します。ID は英字で始め、半角英数字とアンダースコアを使います。サブフォルダをまたいで同じ ID を付けないでください。
3. **Scale** を 4 にします。**Frame mesh** でモデルを画面に収め、ドラッグで視点を回転し、ホイールで拡大・縮小します。**Grid** で床と原点の軸を表示できます。
4. **Box collider** の **Wall**、**Ground**、**Ceiling** をオンにします。**Show box** で水色の枠を表示し、側面、上面、下面を確認します。すべてオフなら薄い枠は目安で、ゲームに当たり判定は付きません。
5. **Save** で `Studio/Objects/StepBlock.json` を保存します。

## ゲームに配置する

1. 同じ作業ディレクトリからゲームを起動し、**F10 → Layout → Refresh Assets** を押します。
2. **+ Static → Object/StepBlock** を選択し、位置と向きを調整します。モデルのファイル名を直接選ぶと、表示専用のメッシュが置かれます。既存の煉瓦と同じ設定で配置する場合は [Object/Brick](../../../Game/OniTaiji/Studio/Objects/Brick.json) を選びます。
3. **Save JSON + restart** で反映し、横から押しても通り抜けず、ジャンプで上に乗れることを確認します。既存の定義を更新した場合は **Reload** で再生成します。未保存の配置があれば先に保存してください。

Layout の `staticObjects` に保存される例です。

```json
{
  "staticObjects": [
    { "type": "Object/StepBlock", "position": [3, 0, 2], "yaw": 90 }
  ]
}
```

配置の yaw は定義の回転に加わります。配置側で scale を指定した個体はその値を使い、省略した個体は定義の Scale に従います。

## 調整できる項目

| 項目 | 操作 |
|---|---|
| Model | Studio/Objects、Studio/Models、ToyKit/Models 以下のメッシュを選択。モデルだけを変更すると他の設定は残ります |
| Rotation / Mesh offset | 回転は XYZ の度数。オフセットでモデルと箱をまとめて原点からずらします |
| Toon / Shadow | トゥーン描画と影の描画を切り替えます |
| Box offset / Box scale | モデルのローカル座標で箱の中心と各軸の倍率を調整。Fit to mesh でモデルの外接箱に戻します |
| Outline | Factor が 1 なら輪郭なし。Cycle (sec) が 0 なら開始色を固定し、正なら開始色から終了色まで繰り返し変化します。[OniTaiji のロゴ](../../../Game/OniTaiji/Studio/Objects/Logo.json) は緑から赤まで 1 秒で変化します |
| Spatial sound | Studio/SE または ToyKit/SE の WAV を試聴し、音量とループを指定。ゲームでは配置地点から再生します |
| Gravity | ゲーム内で重力を適用し、箱の底を地面に合わせます。Designer では原点でプレビューします |
| Particles | [Particle Designer](../ParticleDesigner/README.md) の定義を + Particle で追加します。Offset はモデル倍率に依存しないワールド単位です。Scale で粒の大きさを調整し、Remove で解除します |

[Object/Campfire](../../../Game/OniTaiji/Studio/Objects/Campfire.json) は薪のモデルに炎の画像とループ再生する燃焼音を組み合わせています。周囲を照らす固定光源は Field の Environment で管理しています。焚き火を動かしたときは光源の位置も調整してください。

**Object** で既存の定義を開き、**Save As...** で別 ID に複製できます。上書き前にはバックアップを作ります。外部で変更された場合は Reload で読み直すか、Save As... で編集内容を別名で残します。ツールを終了する前に保存してください。
