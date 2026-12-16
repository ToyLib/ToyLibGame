# ToyKitでゲームを作るときの基本形（全体アーキテクチャ）

ToyKitでの「ゲームを作る」流れの全体像をまとめる。個々のクラスの使い方は
[prefab.md](prefab.md)、各クラスの役割は
[prefab-signal.md](../reference/toykit/prefab-signal.md) を参照。

---

## 1. 全体の流れ

[Character Designer](character-workflow.md) でキャラクターの定義を作り、Layout に NPC・仲間・敵のスポナーを配置します。プレイヤーはゲーム側で生成します。

## 2. Scene の初期化と更新

[IScene::InitScene](../../ToyKit/src/KitCore/IScene.cpp) には、ゲーム側で必要に応じて実装する主な処理が4つあります。

1. `DefineEnvironment()` で時刻や BGM などを設定します。
2. `DefineWorld()` で地形や静止物を配置します。Layout があれば続いて `OnLayoutLoaded()` が呼ばれます。
3. `SpawnCharacters()` でプレイヤーを生成し、`SetPlayer(std::move(player))` で Agent を渡します。続いて ToyKit が `RefreshCharacters()` を呼び、Layout の NPC、仲間、敵のスポナーを順に配置します。
4. `DefineUI()` で UI を生成します。

[SceneCharacters](../../ToyKit/src/KitCore/SceneCharacters.cpp) が所有する Agent は、プレイヤー、ゲーム側の `Update()`、NPC、仲間、敵の順で更新します。退出時は NPC・仲間・敵を先に破棄し、プレイヤーを破棄してから `UnloadScene()` を呼びます。ゲームが所有を続ける場合は `SetCharacterPlayer(player->GetBody())` で参照だけを渡します。

Scene Editor で `RefreshCharacters()` を呼ぶと、Studio のキャラクター定義から自動登録した項目を読み直します。手動登録した生成関数と配置済みの個体は維持されます。

## 3. 身体と行動の組み合わせ

`CharacterData` は保存する定義、`CharacterDesc` は身体の生成設定、`Character` は実行時の身体です。人間も動物も同じ `Character` を使います。

`Agent<Character>` が身体と任意の `IBehavior` を所有します。身体の型にかかわらず、行動は `Prefab&` を介して操作できます。追跡などに必要なセンサーは身体側で有効にします。異なる身体を持つ Agent を共通に扱うときは [IAgent](../reference/toykit/03-kit-behavior.md) を使います。

## 4. Scene 間の遷移

Scene遷移は `IScene::RequestChange(std::unique_ptr<IScene>)` を、各Sceneの `ProcessInput()`/`Update()`
の中で条件を見て呼ぶ、という素直なC++コードのまま扱う（例: `FieldScene`でポーズメニューの「雪原へ移動」→
確認ダイアログで「はい」を選んだら`SnowScene`へ、`StoryScene`でメッセージ後の選択肢で「次へ進む」を
選んだら`FieldScene`へ）。UI のコールバックの中から `RequestChange()` を呼んでよい。汎用的な遷移テーブル/ステート
マシンは用意していない。ゆくゆくスクリプト化する可能性はあるが、今のところは「C++で書く」を
基本形としている。

---

## 5. まとめ: 「ゲームを作る」とは

上記の基本形（Scene 4フェーズ + Agent/IBehavior + 手書きの遷移条件）が土台としてできあがっている。
ここから先、具体的なゲームを作る作業は主に:

1. 新しいキャラが要れば、既存Behaviorの使い回し or 新規Behaviorを書く（[prefab.md](prefab.md) のチェックリスト参照）
2. 新しいSceneが要れば、4フェーズを埋める
3. Scene遷移・スポーン条件をゲームの仕様に合わせて書き足す

の3つを積み重ねていくことになる。土台側（Prefab/Agent/IBehavior/ISceneの4フェーズ）に新しい
概念を足すのは、既存の型で表現できない・2件目以降の本当の利用者が出てきたときだけでよい。
