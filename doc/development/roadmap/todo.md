# ToDo

保留中の改善項目。着手するときに状況を確認し直し、終わった項目は削除する。

## Vulkan: テクスチャ転送のたびに GPU を待つ処理をなくす

状態: 保留（影響範囲が大きいため。2026-12-07 記録）

### 現象

`ToyLib/src/Render/VK/VKTextureGPU.cpp` の `EndOneShot` は、テクスチャを 1 枚転送するたびに `vkQueueWaitIdle` で GPU の処理完了を待つ。内容が変わる文字（`TextSpriteComponent`、`TextBillboardComponent`）はテクスチャを作り直すため、更新のたびに CPU が止まる。

### 計測値

macOS、Apple M4 Pro、短い文字列 10 個を毎フレーム更新。描画の少ない画面で、`CreateTextTexture` の所要時間を測った。

| バックエンド | 更新 1 回あたり |
|---|---|
| Vulkan | 約 0.48 ms |
| OpenGL | 約 0.05 ms |

時間の内訳（画像の生成、メモリ確保、待ち）は分けて測っていない。待ちが主因というのは、コードからの推定。

### 直し方の候補

転送ごとに待つのをやめ、フレームの描画命令にまとめて記録する。ステージングバッファは、GPU が使い終わるまで保持してから破棄する。

### 影響範囲

文字に限らず、Vulkan のテクスチャ作成全般（画像の読み込み、生成テクスチャ）に関わる。フレーム外で作る場合の扱いも必要。

### 当面の回避策（ゲーム側）

- 表示する値が変わったときだけ文字列を組み立てて更新する
- タイマーなどは更新回数を減らす
- 固定の見出しと変わる数値を分ける

## CoolClock の狼と猫が読み込めない

状態は保留。macOS の Vulkan と OpenGL で CoolClock 起動時に wolf.glb と cat.glb の cgltf parse error 6 を確認した。

Game/CoolClock/GameApp.cpp の Model は Mount::Assets に固定され、ToyKit/Models/Animals/... も作品内の Assets から検索する。共通モデルだけ Mount::ToyKit と Models/Animals/... を分けて渡し、時計本体のモデルと両方の動物が表示されることを両バックエンドで確認する。
