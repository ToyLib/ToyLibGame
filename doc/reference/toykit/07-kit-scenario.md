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
