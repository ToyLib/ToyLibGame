# ToyGen

ToyLib を基盤に、AI コーディングでゲームやシミュレーションを組み立てる C++20 ライブラリです。公開 API の入口は `ToyGen/ToyGen.h` です。

## 最小例

このクラスを既存の `ToyGame/RegiterGame.cpp` の起動テーブルに登録します。シーン初期化は `InitGame`、入力は `ProcessInput`、毎フレームの更新は `UpdateGame` に書きます。

```cpp
#include "ToyGen/ToyGen.h"

class SphereDemo final : public toygen::App
{
protected:
    const char* GetGameWindowTitle() const override { return "Sphere Demo"; }

    void InitGame() override
    {
        const Vector3 cyan{0.30f, 0.72f, 0.92f};
        SetSceneStyle({});
        AddSphere(Vector3::Zero, 1.0f, {.color = cyan});
        AddPointLight(Vector3{3.0f, 4.0f, 5.0f});
        AddLabel(Vector3{0.0f, 1.4f, 0.0f}, "Sphere", cyan);
        mCamera = AddOrbitCamera();
    }

    void ProcessInput(const toy::InputState& input) override
    {
        mCamera->Navigate(input);
    }

    void UpdateGame(float) override
    {
        mCamera->Aim(Vector3::Zero);
    }

private:
    std::optional<toygen::OrbitCamera> mCamera;
};
```

## SOLAR SYSTEM を起動する

リポジトリの [OS 別ビルド手順](../README.md#ビルド) に従って依存関係を準備し、ルートから CMake で `PrepareRun` をビルドします。macOS の例です。

```sh
cmake -S . -B build
cmake --build build --target PrepareRun
```

実行ディレクトリの `ToyGame/Settings/System/Launch_Settings.json` に `{"game":"SolarSystem"}` を指定し、そのディレクトリから `GameApp` を起動します。OpenGL または Vulkan は同じディレクトリの `ToyGame/Settings/System/Application_Settings.json` の `renderer_backend` に `GL` または `VK` を指定します。

| 操作 | 入力 |
|---|---|
| カメラ回転・ズーム | 左ドラッグ・ホイール |
| 惑星選択・フォーカス | 1〜8 または右クリック・F |
| 一時停止／再開・速度変更 | Space・-／= |
| 軌道・名前の表示切替 | O・L |
| 初期状態へ戻す | R |

外観を差し替える場合は、実行ディレクトリの `ToyGame/Settings/System/SolarSystem_Appearance.json` を作ります。パスは実行ディレクトリからの相対パス、または絶対パスです。

```json
{
  "Earth": {"texture": "Assets/Textures/earth.png"},
  "Saturn": {"model": "Assets/Models/saturn.gltf"},
  "Sun": {"texture": "Assets/Textures/sun.png"}
}
```

モデルは表示半径が 1 の球体に合わせた原点・縮尺を想定します。土星をモデルに差し替えた場合は、モデルに含まれるリングを使います。

詳しくは [公開 API](docs/SPEC.md)、[構成](docs/ARCHITECTURE.md)、[設計判断](docs/DECISIONS.md) を参照してください。
