#pragma once

#include "Engine/Core/Application.h"
#include "Engine/Core/Actor.h"
#include "Engine/Runtime/InputSystem.h"
#include "Environment/WeatherManager.h"
#include "Environment/SceneEnvironment.h"
#include "KitCore/PauseMenu.h"

#include <optional>
#include <unordered_map>
#include <string>
#include <vector>
#include <utility>
#include <functional>

namespace toy { class UnlitMeshComponent; }

namespace toy::kit {

struct SceneDesc;

class Prefab;

//============================================================
// SceneContext
//  - Scene が Application にアクセスするための最低限の情報
//============================================================
struct SceneContext
{
    toy::Application* app   = nullptr;
};

// ワールド座標の XZ 矩形。Y は使用しない。
struct PlayArea
{
    Vector3 min;
    Vector3 max;
};

struct GroundDesc
{
    std::string model;
    Vector3 position = Vector3::Zero;
    Quaternion rotation = Quaternion::Identity;
    float scale = 1.0f;
};

//============================================================
// IScene
//  - ゲームの 1 状態（タイトル / ステージ / ムービー等）の基底
//  - Actor の生成と寿命管理を一元化する
//============================================================
class IScene
{
public:
    virtual ~IScene() = default;

    // シーン開始時に呼ばれる
    void Init(const SceneContext& ctx);

    // シーン終了時に呼ばれる
    // 生成した Actor はここで全て破棄される
    void Unload();
    WeatherManager& GetWeatherManager() { return mWeather; }

    // 入力処理（必要な Scene のみ override）
    virtual void ProcessInput(const InputState&) {}

    // 更新処理（必要な Scene のみ override）
    void Tick(float deltaTime)
    {
        if (mEnvironment) mEnvironment->Update(deltaTime);
        Update(deltaTime);
    }
    virtual void Update(float deltaTime) {}

    //========================================================
    // ポーズメニュー（GameFlow::EnablePauseMenu() したゲームのみ）
    //========================================================
    // この Scene でポーズメニューを開けるか（タイトル / ムービー等は false にする）
    virtual bool AllowsPause() const { return true; }

    // 配置を公開するシーンだけ Viewer を開ける。
    virtual const SceneDesc* GetSceneDesc() const { return nullptr; }

    // この Scene の間だけ出す項目（「再開」の次に並ぶ）
    virtual std::vector<PauseMenuItem> GetPauseMenuItems() { return {}; }
    
    
    // 保存後は通常のシーン遷移で物理・スポーン枠も再構築する。
    virtual std::unique_ptr<IScene> CreateEditorReload() const { return {}; }
    void ReloadFromEditor(std::unique_ptr<IScene> next) { RequestChange(std::move(next)); }

    struct PreviewTarget
    {
        std::function<Vector3()> get;
        std::function<void(const Vector3&)> set;
    };
    const PreviewTarget* FindPreviewTarget(const Vector3& position) const
    {
        auto it = mPreviewTargets.find(&position);
        return it == mPreviewTargets.end() ? nullptr : &it->second;
    }

    using RequestChangeFn = std::function<void(std::unique_ptr<IScene>)>;

    void SetRequestChange(RequestChangeFn fn) { mRequestChange = std::move(fn); }

    

protected:
    // Scene の所有する、配置配列と同じ寿命の Actor / Prefab だけを登録する。
    template<class T>
    void BindPreview(const Vector3& position, T* object)
    {
        mPreviewTargets[&position] = {
            [object] { return object->GetPosition(); },
            [object](const Vector3& p) { object->SetPosition(p); }
        };
    }

    // 空と天候演出を作る。2回目以降は同じ空の天候を切り替える。
    bool LoadEnvironment(const std::string& file);
    void SetSkyWeather(WeatherType weather);

    //========================================================
    // Scene 管理下の Actor を生成する
    //  - Application::CreateActor() をラップ
    //  - 生成した Actor は自動的に Scene に登録される
    //========================================================
    template<class T, class... Args>
    T* CreateActor(Args&&... args)
    {
        T* actor = mApp->CreateActor<T>(std::forward<Args>(args)...);
        mActors.push_back(actor);
        return actor;
    }

    // 地面を描画し、メッシュのポリゴンで物理ワールドの地形を置き換える。
    // 登録した地形はシーン終了時に解除する。
    // 地形ポリゴンから求めた XZ の外接矩形を返す。
    std::optional<PlayArea> PlaceGround(const GroundDesc& desc);

    // スポーン時に ConstrainToPlayArea() で指定した Actor に適用する。
    void SetPlayArea(std::optional<PlayArea> area) { mPlayArea = area; }
    void ConstrainToPlayArea(Prefab& prefab) const;

    // 地形と PlayArea の設定後に点線を生成し、視点の基準位置で表示を更新する。
    void CreatePlayAreaBoundary(const Vector3& color);
    void UpdatePlayAreaBoundary(const Vector3& observerPosition);

    void RequestChange(std::unique_ptr<IScene> next)
    {
        if (mRequestChange) mRequestChange(std::move(next));
    }
    
    // シーン構築の4フェーズ（この順で呼ばれる。IScene::Init() → InitScene() が呼び出す）。
    // 必要なものだけ override すればよい（既定は何もしない）。
    //   DefineEnvironment : ポストエフェクト/時刻/BGM等、見た目・雰囲気の設定
    //   DefineWorld       : 地形・StaticObject の配置など、動かない世界の構築
    //   SpawnCharacters   : Player/NPC（Agent<TPrefab>）のスポーン
    //   DefineUI          : UI Actor の構築
    // 「いつ・なぜスポーンするか」（時間経過・シナリオ進行等の条件）は各Scene固有の
    // C++コードとして書く（汎用的なスポーン条件フレームワークは今のところ用意しない）。
    virtual void DefineEnvironment() {}
    virtual void DefineWorld() {}
    virtual void SpawnCharacters() {}
    virtual void DefineUI() {}

    virtual void UnloadScene() {}

    
    // toy::Actor::GetApp() と同様に非 const で返す
    // （Prefab の生成など、非 const な Application API を呼ぶ場面があるため）
    toy::Application* GetApp() { return mApp; }

private:
    WeatherManager mWeather;
    std::unique_ptr<SceneEnvironment> mEnvironment;
    class SkyWeatherActor;
    SkyWeatherActor* mSkyWeather = nullptr;
    toy::Application* mApp = nullptr;
    bool mHasGround = false;
    std::optional<PlayArea> mPlayArea;

    struct PlayAreaBoundarySection
    {
        UnlitMeshComponent* mesh;
        Vector3 start;
        Vector3 end;
    };
    std::vector<PlayAreaBoundarySection> mPlayAreaBoundary;
    // Scene が生成した Actor 一覧
    std::vector<Actor*> mActors;

    // シーン開始時に4フェーズを順番に呼ぶ（Init() から呼ばれる。派生Sceneは
    // このメソッド自体ではなく、上記の4フェーズを override する）
    void InitScene();

    // Scene 終了時の一括破棄
    void DestroyAllActors();
    
    std::unordered_map<const Vector3*, PreviewTarget> mPreviewTargets;
    RequestChangeFn mRequestChange;
};

} // namespace toy::kit
