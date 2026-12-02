# ToyLib API リファレンス

ToyLib は C++20 のゲームライブラリです。このリファレンスでは、ゲームの起動、Actor と Component の構成、描画、物理、音声、UI など、ToyLib の API を機能ごとに扱います。

ゲーム側では通常、統合ヘッダ [`ToyLib.h`](../../ToyLib/include/ToyLib.h) をインクルードします。主な名前空間は `toy` です。下の表から各章に対応するヘッダを参照できます。章名から、主な API の説明と C++ の使用例を参照できます。

## 章立て

| 章 | 内容 | ヘッダ |
|---|---|---|
| [1. Engine Core](01-engine-core.md) | アプリケーションの起動、Actor、Component | [Engine/Core](../../ToyLib/include/Engine/Core) |
| [2. Engine Runtime](02-engine-runtime.md) | 入力、アニメーション再生、昼夜サイクル、単一起動 | [Engine/Runtime](../../ToyLib/include/Engine/Runtime) |
| [3. Asset](03-asset.md) | アセット管理、メッシュ、マテリアル、テクスチャ、アニメーション、音源、フォント | [Asset](../../ToyLib/include/Asset) |
| [4. Camera](04-camera.md) | カメラ管理、追従・旋回・定点カメラ | [Camera](../../ToyLib/include/Camera) |
| [5. Graphics](05-graphics.md) | メッシュ、スプライト、ビルボード、パーティクル、ライトなどの描画コンポーネント | [Graphics](../../ToyLib/include/Graphics) |
| [6. Render](06-render.md) | レンダラー、描画キュー、描画先、ライティング、ポストエフェクト、OpenGL・Vulkan バックエンド | [Render](../../ToyLib/include/Render) |
| [7. Environment](07-environment.md) | 空、天候、積雪 | [Environment](../../ToyLib/include/Environment) |
| [8. Movement](08-movement.md) | 方向移動、FPS 移動、追従、慣性、周回 | [Movement](../../ToyLib/include/Movement) |
| [9. Physics](09-physics.md) | 衝突判定、重力、センサー、物理ワールド | [Physics](../../ToyLib/include/Physics) |
| [10. Audio](10-audio.md) | 効果音と BGM の再生、サウンドミキサー | [Audio](../../ToyLib/include/Audio) |
| [11. UI](11-ui.md) | 画面管理、レイアウト、メッセージ、選択肢、確認ダイアログ | [UI](../../ToyLib/include/UI) |
| [12. Engine Debug](12-engine-debug.md) | デバッグ描画、統計、オーバーレイ | [Engine/Debug](../../ToyLib/include/Engine/Debug) |
| [13. Utils](13-utils.md) | 数学、イージング、視錐台、JSON、文字列操作 | [Utils](../../ToyLib/include/Utils) |

## 関連資料

- [既存の API リファレンス](../../toylib_api_reference.md)には主要クラスの解説と ToyKit のシーン管理を掲載しています。
- [ToyKit API リファレンス](toykit/README.md)では、シーン、Prefab、Behavior、Signal を扱います。
