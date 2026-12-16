# ToyKit でゲームを作る

[ドキュメント総合目次](../README.md)

[環境構築](../setup/README.md) ・ [ToyKit 標準アセット](standard-assets.md)

3D ゲームから始める場合は [Studio 対応のゲームを生成する](starter.md) を参照してください。

最初の作品は、合図に合わせてキーを押す **Signal Tap** です。画像やモデルの準備は不要です。まず遊べるところまで作り、次に制限時間や勝敗の条件を変えてみましょう。

## 1. 操作とゴールを決める

プレイヤーが見るもの、できる操作、その結果を決めます。今回は Space キーだけで、開始から再挑戦まで遊べるようにします。

| 画面 | 操作とルール | 次の状態 |
|---|---|---|
| 青 | 合図を待つ。ここで押すとお手つき | 2 秒後に黄、早押しなら赤 |
| 黄 | 0.6 秒以内に Space を押す | 成功なら緑、時間切れなら赤 |
| 緑・赤 | Space をもう一度押す | 青に戻って再挑戦 |

青と黄はひと続きのプレイなので、同じシーンで時間を計ります。結果画面は独立したシーンにして、勝敗だけを渡します。

## 2. プレイと結果のシーンを作る

リポジトリ直下に `Game/SignalTap/` を作ります。以下の **2 つのコードを順に同じ Entry.h に** 書きます。まずはゲームのルールです。

```cpp
#pragma once
#include "ToyKit.h"
#include "Render/IRenderer.h"

namespace signaltap {

class ResultScene final : public toy::kit::IScene
{
public:
    explicit ResultScene(bool won) : mWon(won) {}

    void DefineEnvironment() override
    {
        GetApp()->GetRenderer()->SetClearColor(
            mWon ? Vector3{0.05f, 0.8f, 0.2f} : Vector3{0.9f, 0.05f, 0.05f});
    }

    void ProcessInput(const toy::InputState& input) override;

private:
    bool mWon;
};

class PlayScene final : public toy::kit::IScene
{
public:
    void DefineEnvironment() override
    {
        GetApp()->GetRenderer()->SetClearColor(Vector3{0.05f, 0.15f, 0.8f});
    }

    void ProcessInput(const toy::InputState& input) override
    {
        if (input.Keyboard.GetKeyState(SDL_SCANCODE_SPACE) == toy::EPressed)
            Finish(mReady);
    }

    void Update(float dt) override
    {
        if (mFinished) return;
        mRemaining -= dt;
        if (mRemaining > 0.0f) return;

        if (mReady) {
            Finish(false);
            return;
        }
        mReady = true;
        mRemaining = 0.6f;
        GetApp()->GetRenderer()->SetClearColor(Vector3{1.0f, 0.8f, 0.05f});
    }

private:
    void Finish(bool won)
    {
        if (mFinished) return;
        mFinished = true;
        RequestChange(std::make_unique<ResultScene>(won));
    }

    float mRemaining = 2.0f;
    bool mReady = false;
    bool mFinished = false;
};

inline void ResultScene::ProcessInput(const toy::InputState& input)
{
    if (input.Keyboard.GetKeyState(SDL_SCANCODE_SPACE) == toy::EPressed)
        RequestChange(std::make_unique<PlayScene>());
}

} // namespace signaltap
```

`EPressed` は押した瞬間だけを拾います。成功したときに押し続けても、結果画面を飛ばさずに済みます。`RequestChange()` はシーンの切り替えを予約するので、判定後は `mFinished` でタイマーを止めます。

## 3. 起動と毎フレームの処理をつなぐ

同じ `Game/SignalTap/Entry.h` の末尾に追記します。アプリが入力と経過時間を `GameFlow` に渡し、フローが現在のシーンを動かします。

```cpp
namespace signaltap {

class App final : public toy::Application
{
    std::unique_ptr<toy::kit::GameFlow> mFlow;

    const char* GetGameWindowTitle() const override { return "Signal Tap"; }

    void InitGame() override
    {
        mFlow = std::make_unique<toy::kit::GameFlow>(this);
        mFlow->SetInitialScene(std::make_unique<PlayScene>());
    }

    void ProcessInput(const toy::InputState& input) override
    {
        mFlow->ProcessInput(input);
    }

    void UpdateGame(float dt) override { mFlow->Update(dt); }
    void ShutdownGame() override { if (mFlow) mFlow->Shutdown(); }
};

} // namespace signaltap

namespace game_entry::SignalTap {
using Application = signaltap::App;
inline constexpr char DisplayName[] = "Signal Tap";
}
```

フォルダ名と `game_entry::` の後ろが起動 ID です。自分の作品名に変えるときは、この 2 か所を揃えます。

## 4. 遊んで確かめる

[環境構築](../setup/README.md) と同じ手順でリポジトリのルートから `PrepareRun` を再ビルドします。実行ファイルのあるディレクトリで次のコマンドを実行するか、起動画面で **Signal Tap** を選びます。

| OS | コマンド |
|---|---|
| Windows（PowerShell） | `.\GameApp.exe --game SignalTap` |
| macOS・Linux | `./GameApp --game SignalTap` |

1. フェードが終わり、青の間に Space を押すと赤になることを確認します。
2. 結果画面で Space を押して再挑戦し、黄に変わった直後に押すと緑になることを確認します。
3. もう一度始めて何も押さずに待ち、黄から赤に変われば時間切れの処理も動いています。

## 5. 自分のルールに変える

- **難易度を変える** — 黄色の時間を `0.6f` から `1.0f` に変え、遊びやすさを比べます。合図を予測しにくくするには、開始時に青の時間を 1〜3 秒の範囲でランダムに決めます。
- **連勝を記録する** — 再挑戦のたびに `PlayScene` は新しくなります。連勝数はアプリに持たせるか、次のシーンのコンストラクタに渡します。
- **操作を画面で伝える** — [UI ガイド](ui.md) を使って「待って」「押して」「成功」「再挑戦」を表示すると、色だけに頼らず遊べます。

## 3D ゲームに広げる

プレイヤーを動かしてゴールを目指すなら、まず [フィールドの作り方](field.md) に沿って地面と移動範囲を決めます。次に [Prefab](prefab.md) でキャラクターを組み立て、成功条件を「時間内にゴールへ入る」に差し替えます。

新しいゲームに操作キャラクター、NPC、敵を登場させるには [キャラクターの制作と配置](character-workflow.md) を参照してください。Character Designer で登場人物を作り、F10 の Scene Editor で景色、音楽、配置を調整して、昼と夜のシーンに分けます。

シーンが増えたら [全体構成](architecture.md) と [Actor の寿命管理](actor-lifecycle.md) を確認してください。

## 参考情報

[ToyKit API](../reference/toykit/README.md) · [設計ガイドライン](../development/design/toykit.md) · [ポストエフェクト](post-effects.md)
