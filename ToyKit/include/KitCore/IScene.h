#pragma once

#include "Engine/Core/Application.h"
#include "Engine/Core/Actor.h"
#include "Engine/Runtime/InputSystem.h"
#include "Environment/WeatherManager.h"
#include "Environment/SceneEnvironment.h"
#include "KitCore/PauseMenu.h"

#include "KitCore/SceneDesc.h"
#include <map>
#include <span>
#include <optional>
#include <unordered_map>
#include <string>
#include <vector>
#include <utility>
#include <functional>
#include <type_traits>

namespace toy { class UnlitMeshComponent; }

namespace toy::kit {

class Prefab;
namespace character { struct CharacterEntry; }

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

//============================================================
// IScene
//  - ゲームの 1 状態（タイトル / ステージ / ムービー等）の基底
//  - Actor の生成と寿命管理を一元化する
//============================================================
class IScene
{
public:
    virtual ~IScene() = default;

    // 空なら自動読込を行わず、コード設定や従来の明示パスを使う。
    virtual const char* GetSceneID() const { return ""; }
    SceneEnvironment* GetEnvironment() const { return mEnvironment.get(); }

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
        UpdateParticles(deltaTime);
        Update(deltaTime);
    }
    virtual void Update(float deltaTime) {}

    //========================================================
    // ポーズメニュー（GameFlow::EnablePauseMenu() したゲームのみ）
    //========================================================
    // この Scene でポーズメニューを開けるか（タイトル / ムービー等は false にする）
    virtual bool AllowsPause() const { return true; }

    // JSON がない場合は、初めてエディタを開く時点の環境を使う。
    SceneEnvironment& EnsureEditorEnvironment();
    // 標準パスの配置は DefineWorld の直後に読み込む。
    const SceneDesc* GetSceneDesc() const { return mLayout ? &*mLayout : nullptr; }
    using PlacementFactory = std::function<void(const ScenePlacement&)>;
    using EnemyFactory = std::function<void(const SpawnerDesc&)>;
    const auto& Particles() const { return mParticleFactories; }
    toy::Actor* PlayParticle(const std::string& type, const Vector3& position, float scale = 1);
    const auto& StaticObjects() const { return mStaticFactories; }
    const auto& NPCs() const { return mNPCFactories; }
    const auto& Enemies() const { return mEnemyFactories; }

    bool CanRefreshCharacters() const { return bool(mRegisterCharacter); }
    void RefreshCharacters();
    void RefreshStudioObjects();
    const auto& CharacterNames() const { return mCharacterNames; }

    // この Scene の間だけ出す項目（「再開」の次に並ぶ）
    virtual std::vector<PauseMenuItem> GetPauseMenuItems() { return {}; }
    
    
    // 保存後は通常のシーン遷移で物理・スポーン枠も再構築する。
    using ReloadFactory = std::function<std::unique_ptr<IScene>()>;
    void SetEditorReloadFactory(ReloadFactory factory) { mReload = std::move(factory); }
    bool CanEditorReload() const { return bool(mReload); }
    std::unique_ptr<IScene> CreateEditorReload() const
    {
        auto next = mReload ? mReload() : nullptr;
        if (next && !next->mReload) next->mReload = mReload;
        return next;
    }
    void ReloadFromEditor(std::unique_ptr<IScene> next) { RequestChange(std::move(next)); }

    struct PreviewTransform
    {
        Vector3 position;
        Quaternion rotation;
        float scale;
    };
    struct PreviewTarget
    {
        std::function<PreviewTransform()> get;
        std::function<void(const PreviewTransform&)> set;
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
            [object] { return PreviewTransform{object->GetPosition(), object->GetRotation(), object->GetScale()}; },
            [object](const PreviewTransform& t) {
                object->SetPosition(t.position);
                object->SetRotation(t.rotation);
                object->SetScale(t.scale);
            }
        };
    }

    // 登録した生成処理を実行時の配置と F10 の追加候補で共有する。
    // 手動の登録を終えた後で呼ぶ。再スキャン時にも同じ登録処理を使う。
    using CharacterRegistrar = std::function<void(const std::string&, const character::CharacterEntry&)>;
    void RegisterCharactersFromAssets(CharacterRegistrar registrar)
    {
        mRegisterCharacter = std::move(registrar);
        RefreshCharacters();
    }

    void RegisterStaticObject(std::string type, PlacementFactory fn) { mStaticFactories.emplace(std::move(type), std::move(fn)); }
    void RegisterNPC(std::string type, PlacementFactory fn) { mNPCFactories.emplace(std::move(type), std::move(fn)); }
    void RegisterEnemy(std::string type, EnemyFactory fn) { mEnemyFactories.emplace(std::move(type), std::move(fn)); }

    template<class Scene>
    bool LoadLayout(const std::string& file = {})
    {
        if (!ReadLayout(file)) return false;
        if (!mReload) mReload = [] { return std::make_unique<Scene>(); };
        return true;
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

    template<class Scene>
    void RequestChange(std::unique_ptr<Scene> next)
    {
        RequestChange(PrepareScene(std::move(next)));
    }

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
    // 地形と静的オブジェクトの構築後、キャラクター生成前に境界線などを設定する。
    virtual void OnLayoutLoaded() {}
    virtual void SpawnCharacters() {}
    virtual void DefineUI() {}

    virtual void UnloadScene() {}

    
    // toy::Actor::GetApp() と同様に非 const で返す
    // （Prefab の生成など、非 const な Application API を呼ぶ場面があるため）
    toy::Application* GetApp() { return mApp; }

private:
    friend class GameFlow;
    // unique_ptr<IScene> へ変換する前に、初期シーンと遷移先の具体型を記録する。
    template<class Scene>
    static std::unique_ptr<IScene> PrepareScene(std::unique_ptr<Scene> next)
    {
        if constexpr (!std::is_same_v<Scene, IScene> && std::is_default_constructible_v<Scene>)
        {
            if (next && !next->mReload)
                next->mReload = [] { return std::make_unique<Scene>(); };
        }
        return next;
    }

    std::optional<PlayArea> PlaceGrounds(std::span<const GroundDesc> grounds);
    bool ReadLayout(const std::string& file);
    std::optional<SceneDesc> mLayout;
    std::map<std::string, PlacementFactory> mStaticFactories, mNPCFactories, mParticleFactories;
    std::vector<std::string> mStudioObjects;
    std::map<std::string, EnemyFactory> mEnemyFactories;
    CharacterRegistrar mRegisterCharacter;
    std::map<std::string, std::string> mCharacterNames; // 自動登録した ID のみ
    ReloadFactory mReload;
    bool mLayoutRequested = false;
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
    struct TimedParticle { std::unique_ptr<Actor> actor; float remaining; };
    std::vector<TimedParticle> mTimedParticles;
    void UpdateParticles(float deltaTime);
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
