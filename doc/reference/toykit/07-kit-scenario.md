# KitScenario でセリフとナレーションを再生する

会話の例は [MasterTalk.json](../../../Game/OniTaiji/Assets/Studio/Scenarios/MasterTalk.json)、ナレーションの例は [Story.json](../../../Game/OniTaiji/Assets/Studio/Scenarios/Story.json) を参照してください。

```json
{
  "eventID": "MasterTalk",
  "start": "arrival",
  "nodes": [
    { "id": "arrival", "text": "雪が降り始めた。", "next": "offer" },
    {
      "id": "offer",
      "speaker": "師匠",
      "text": "支度はよいか？",
      "choices": [
        { "text": "行く", "signal": "GoSnow" },
        { "text": "あとで" }
      ]
    }
  ]
}
```

- `eventID` はゲーム内で一意の空でない文字列です。ファイル名を変更してもトリガーとの対応は維持されます。
- `start` は最初のノードの ID です。各ノードに一意の `id` と本文 `text` を指定します。
- `speaker` は表示する名前です。省略すると本文だけを表示します。本文中の改行は `\n` で指定できます。
- `next` は次のノードの ID です。既に読んだノードにも戻れます。
- `signal` は終了時にシーンへ渡す文字列です。`next` と同時には指定できません。どちらも省略すると空文字列で終了します。
- `choices` がある場合は最後のページで選択肢が表示されます。各選択肢に `text` を付け、分岐先や終了通知は選択肢ごとに指定します。

## シーンからの利用

シーンのメンバーに `toy::kit::ScenarioPlayer` を持たせます。再生前に `MessageBoxActor` に `ChoiceListActor` を接続します。会話中にゲームを止める場合は両方の `pauseGame` を有効にしてください。

```cpp
// mScenarios はシーンが所有する toy::kit::ScenarioCatalog
mScenarios.Load(GetApp()->GetAssetManager()->GetAssetsPath());
auto* trigger = master.CreateEventTrigger({.eventID = "MasterTalk"});
trigger->OnTriggered().Connect([this](const auto& event)
{
    mScenario.Play(*mDialogue, mScenarios.Get(event.eventID), [this](const std::string& signal)
    {
        if (signal == "GoSnow") RequestChange("Snow");
    });
});
```

`ScenarioCatalog::Load` は `Studio/Scenarios/` 以下の JSON をサブフォルダも含めて読み込みます。形式が不正なファイルはログに記録して除外し、重複した ID は無効にします。`Get` は未登録または無効な ID に対して例外を投げます。Field ではシーンを読み直すと変更が反映されます。

`LoadScenario` は読み込み失敗時や未定義の分岐先がある場合に例外を投げます。エラー処理と会話開始の例は [FieldScene.cpp](../../../Game/OniTaiji/Scenes/FieldScene.cpp) にあります。再生中はプレイヤーとボックスを保持し、同じプレイヤーで別の会話を開始しないでください。

## セリフに合わせて環境を切り替える

```json
{
  "id": "dusk",
  "text": "日が暮れてきた。",
  "environment": { "id": "Night" },
  "next": "evening"
}
```

`ScenarioPlayer::Play` の第5引数にシーンの `EnvironmentHandler()` を渡します。カメラ指定が不要な場合は第4引数を `{}` にします。各ノードのカメラ指示と本文表示の前に、再生中のシーンの [環境プリセット](../../toykit/field.md#シーンごとの環境プリセット) を即時に適用します。未指定なら維持、`Default` なら標準環境に切り替わります。読み込みに失敗した場合はログを出し、会話を継続します。

## セリフに合わせてカメラを切り替える

[Prologue.json](../../../Game/OniTaiji/Assets/Studio/Scenarios/Prologue.json) の会話ノードには、任意で `camera` を追加できます。

```json
{
  "id": "dumplings",
  "speaker": "桃太郎",
  "text": "ばあさまのきびだんごです。",
  "camera": {
    "position": "HeroCloseUp",
    "lookAt": { "actor": "Toby", "marker": "Camera" },
    "duration": 0.65
  },
  "next": "share"
}
```

- `position` はシーンの `Layout.json` にある Marker の ID です。向きは注視先から決まります。
- `lookAt.actor` は演者の ID です。表示する話者名とは独立しており、別の人物の反応も映せます。
- `lookAt.marker` はその演者のキャラクター定義にある地点の ID です。指定した ID が見つからない場合は直前の構図を維持します。
- `lookAt.offset` は注視点に加えるワールド座標の差分です。省略時は Marker 指定があればゼロ、なければ従来どおり演者の原点から `[0, 1.4, 0]` です。
- `duration` は移動秒数です。省略または 0 なら即座に切り替えます。移動中に次の指定が来ると、その時点の構図から新しい移動を始めます。
- `camera` のないノードは直前の演出を継続します。Marker や演者が見つからない場合はログを出し、会話は続きます。

シーン側では `DialogueShot::Begin` の後、`ScenarioPlayer::Play` の第4引数に次のコールバックを渡します。シーンとショットは会話終了まで保持してください。

```cpp
mShot->CameraHandler(*this, {{"Toby", mHero}, {"Master", mMaster}})
```

演者は `TargetHandle` で登録します。移動の開始時に注視点を決め、カメラ到着後は演者の位置に追従します。終了時に `DialogueShot::Return` を呼ぶと会話開始前の視点に戻ります。

### キャラクターの固定 Marker

[桃太郎の定義](../../../Game/OniTaiji/Assets/Studio/Characters/Toby.json) では、次のように顔の中心を指定しています。

```json
{
  "markers": [
    { "id": "Camera", "position": [0, 2.3, 0] }
  ]
}
```

OniTaiji では会話用の注視点に `Camera` という名前を推奨します。予約名ではないため、シナリオの `lookAt.marker` で明示的に指定します。

ID はキャラクターごとに一意にします。座標は Actor の原点を基準にし、メッシュの縮尺を適用した後の単位で指定します。たとえばモデル倍率 0.1 の桃太郎にも高さ 2.3 を直接設定できます。配置時の Actor の倍率・回転・移動は反映されます。ボーンの動きには追従しません。

`FindMarkerWorldPosition("Camera")` はワールド座標を返します。該当する地点がない場合は `std::nullopt` を返します。
