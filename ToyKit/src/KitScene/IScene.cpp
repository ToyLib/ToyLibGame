#include "PlaceRegistered.h"
#include "KitScene/SceneDiagnostics.h"
#include "Camera/FixedCameraComponent.h"
#include "Camera/CameraManager.h"
#include "KitStudio/StudioPaths.h"
#include "KitScene/IScene.h"
#include "KitCore/GameFlow.h"
#include "KitScenario/DialogueController.h"
#include "KitUI/HUD/HudWidgets.h"
#include "Graphics/Sprite/TextSpriteComponent.h"
#include "UI/MessageBoxActor.h"
#include "UI/UIStack.h"
#include "KitEditor/LightingEditor.h"

#include "Asset/AssetManager.h"
#include "Asset/Geometry/Mesh.h"
#include "Asset/Geometry/VertexArray.h"
#include "Graphics/Mesh/MeshComponent.h"
#include "Graphics/Sprite/NineSliceSpriteComponent.h"
#include "Graphics/Mesh/UnlitMeshComponent.h"
#include "KitPrefab/Prefab.h"
#include "KitObject/ObjectPlacement.h"
#include "Physics/PhysWorld.h"
#include "Physics/ColliderComponent.h"
#include "Physics/BoundingVolumeComponent.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace toy::kit {

namespace {
void PlaceParticle(Actor& actor, ParticleDefinition definition, Vector3 position, float scale)
{
    actor.SetActorID(definition.id);
    actor.SetPosition(position);
    actor.SetScale(scale);
    definition.desc.useActorScale = true;
    definition.Attach(actor);
}
}

toy::Actor* IScene::PlayParticle(const std::string& type, const Vector3& position, float scale)
{
    auto definition = LoadParticle(*mApp, type);
    if (definition.id.empty())
    {
        return nullptr;
    }
    const float life = definition.desc.componentLife;
    Actor* actor;
    if (life > 0)
    {
        mTimedParticles.push_back({std::make_unique<Actor>(mApp), life});
        actor = mTimedParticles.back().actor.get();
    }
    else
    {
        actor = CreateActor<Actor>();
    }
    PlaceParticle(*actor, std::move(definition), position, scale);
    return actor;
}

void IScene::UpdateParticles(float deltaTime)
{
    std::erase_if(mTimedParticles, [deltaTime](TimedParticle& p) {
        p.actor->Update(deltaTime);
        p.remaining -= deltaTime;
        return p.remaining <= 0;
    });
}

void IScene::RefreshStudioObjects()
{
    mParticleFactories.clear();
    for (const auto& id : ParticleIds(*mApp))
    {
        mParticleFactories.emplace(id, [this](const ScenePlacement& item) {
            auto definition = LoadParticle(*mApp, item.type);
            if (definition.id.empty())
            {
                return;
            }
            // Layout targets must remain valid even after a one-shot has finished.
            auto* actor = CreateActor<Actor>();
            PlaceParticle(*actor, std::move(definition), item.position, item.scale.value_or(1));
            BindPreview(item.position, actor);
        });
    }
    for (const auto& path : mStudioObjects)
    {
        mStaticFactories.erase(path);
    }
    mStudioObjects.clear();
    const StudioPaths paths(StudioPaths::Base(*mApp->GetAssetManager()).string());
    if (!paths.Enabled())
    {
        return;
    }
    for (const auto& file : paths.Files(StudioPaths::Objects, {".json"}))
    {
        try
        {
            auto object = ReadObject(mApp->GetAssetManager()->ResolvePath(file));
            const auto type = "Object/" + object.id;
            if (mStaticFactories.contains(type))
            {
                continue;
            }
            RegisterStaticObject(type, [this, object](const ScenePlacement& item) {
                auto* actor = CreateActor<toy::Actor>();
                PlaceObject(*actor, object, item);
                BindPreview(item.position, actor);
            });
            mStudioObjects.push_back(type);
        }
        catch (const std::exception& e) { SDL_Log("%s: %s", file.c_str(), e.what()); }
    }
    for (const auto& path : paths.Meshes(StudioPaths::Objects))
    {
        // 相対パスを配置 ID に使う。独自動作を登録済みならそちらを優先する。
        if (mStaticFactories.contains(path))
        {
            continue;
        }
        RegisterStaticObject(path, [this](const ScenePlacement& item) {
            auto mesh = mApp->GetAssetManager()->GetMesh(item.type);
            if (!mesh)
            {
                return;
            }
            auto* actor = CreateActor<toy::Actor>();
            actor->SetPosition(item.position);
            actor->SetRotation(item.rotation);
            actor->SetScale(item.scale.value_or(1.f));
            actor->CreateComponent<toy::MeshComponent>()->SetMesh(mesh);
            BindPreview(item.position, actor);
        });
        mStudioObjects.push_back(path);
    }
}

class IScene::SkyWeatherActor : public Actor
{
public:
    explicit SkyWeatherActor(Application* app, WeatherManager& weather)
        : Actor(app), mWeather(weather)
    {
        mWeather.SetWeatherDome(CreateComponent<WeatherDomeComponent>());
        mWeather.SetWeatherOverlay(CreateComponent<WeatherOverlayComponent>());
    }

    void UpdateActor(float deltaTime) override { mWeather.Update(deltaTime); }

private:
    WeatherManager& mWeather;
};

IScene::IScene() = default;

IScene::~IScene()
{
    ReleaseEnvironment();
}

void IScene::ReleaseEnvironment()
{
    if (!mEnvironment)
    {
        return;
    }
    if (mApp->GetNameBoardDistance() == &mEnvironment->Settings().nameBoard)
    {
        mApp->SetNameBoardDistance(nullptr);
        if (mLightingEditor)
        {
            mApp->SetEditorShortcut({});
        }
    }
    if (mLightingEditor)
    {
        mLightingEditor->SetEnabled(false);
    }
    mLightingEditor.reset();
    mEnvironment.reset();
}

void IScene::BindEnvironment()
{
    mApp->SetNameBoardDistance(&mEnvironment->Settings().nameBoard);
    if (!mApp->IsDeveloperMode())
    {
        return;
    }
    mLightingEditor = std::make_unique<LightingEditor>(*mApp);
    mLightingEditor->SetEnvironment(mEnvironment.get());
    mApp->SetEditorShortcut([this] {
        mLightingEditor->SetEnabled(!mLightingEditor->IsEnabled());
    });
}

bool IScene::LoadEnvironment(const std::string& file)
{
    const auto path = (mApp->GetAssetManager()->ResolvePath(file)).string();
    if (mEnvironment)
    {
        return mEnvironment->Path() == path && mEnvironment->Reload();
    }
    auto env = std::make_unique<SceneEnvironment>(*mApp, mWeather, path, GetSceneID());
    if (!mSkyWeather.Resolve())
    {
        mSkyWeather = CreateActor<SkyWeatherActor>(mWeather)->GetHandle();
    }
    if (!env->Reload())
    {
        SDL_Log("Failed to load environment %s", env->Path().c_str());
        return false;
    }
    mEnvironment = std::move(env);
    BindEnvironment();
    return true;
}

SceneEnvironment& IScene::EnsureEnvironment()
{
    if (mEnvironment)
    {
        return *mEnvironment;
    }
    if (!mSkyWeather.Resolve())
    {
        mSkyWeather = CreateActor<SkyWeatherActor>(mWeather)->GetHandle();
        mWeather.SetLayers(false, false);
    }
    mEnvironment = std::make_unique<SceneEnvironment>(*mApp, mWeather, "", GetSceneID());
    BindEnvironment();
    return *mEnvironment;
}

void IScene::SetSkyWeather(WeatherType weather)
{
    if (!mSkyWeather.Resolve())
    {
        mSkyWeather = CreateActor<SkyWeatherActor>(mWeather)->GetHandle();
    }
    mWeather.ChangeWeather(weather);
}

//============================================================
// Init
//============================================================
void IScene::Init(const SceneContext& ctx)
{
    mApp = ctx.app;
    InitScene();
}

void IScene::BindPreview(const Vector3& position, Actor* actor)
{
    mPreviewTargets[&position] = {actor->GetHandle(), {}};
}

void IScene::BindPreview(const Vector3& position, Prefab* prefab)
{
    mPreviewTargets[&position] = {{}, prefab->GetTargetHandle()};
}

IScene::PreviewTransform IScene::PreviewTarget::get() const
{
    if (auto* a = actor.Resolve())
    {
        return {a->GetPosition(), a->GetRotation(), a->GetScale()};
    }
    if (auto* p = prefab.Resolve())
    {
        return {p->GetPosition(), p->GetRotation(), p->GetScale()};
    }
    return {};
}

void IScene::PreviewTarget::set(const PreviewTransform& t) const
{
    auto apply = [&](auto& object) {
        object.SetPosition(t.position);
        object.SetRotation(t.rotation);
        object.SetScale(t.scale);
    };
    if (auto* a = actor.Resolve())
    {
        apply(*a);
        a->ComputeWorldTransform();
    }
    else if (auto* p = prefab.Resolve())
    {
        apply(*p);
    }
}

bool IScene::UseFixedCamera(const Vector3& eye, const Vector3& target)
{
    if ((eye - target).IsZero()) return false;
    if (!mFixedCamera) mFixedCamera = CreateActor<Actor>()->CreateComponent<FixedCameraComponent>();
    if (auto* player = dynamic_cast<Character*>(mCharacters.Player())) player->SetAutoCamera(false);
    mFixedCamera->LookAt(eye, target);
    mApp->GetCameraManager()->SetActiveCamera(mFixedCamera);
    return true;
}

bool IScene::UseFixedCamera(const std::string& eyeID, const std::string& targetID)
{
    const auto* eye = FindMarker(eyeID);
    const auto* target = FindMarker(targetID);
    return eye && target && UseFixedCamera(eye->position, target->position);
}

bool IScene::SnapToTerrain(Vector3& position, float offset) const
{
    GroundHit hit;
    if (!mApp->GetPhysWorld()->GetGroundHitAt(position, hit)) return false;
    position.y = hit.y + offset;
    return true;
}

Vector3 IScene::TerrainPoint(float x, float z, float offset) const
{
    Vector3 point(x, offset, z);
    SnapToTerrain(point, offset);
    return point;
}

bool IScene::SnapToTop(Vector3& position, const Vector3* source) const
{
    auto* target = source ? FindPreviewTarget(*source) : nullptr;
    auto* actor = target ? target->actor.Resolve() : nullptr;
    GroundHit hit;
    if (!mApp->GetPhysWorld()->GetNearestGroundHitAtXZ(position, hit, actor))
    {
        return false;
    }
    position.y = hit.y;
    // 中心が原点の箱も底面で接地させる。キャラクターの原点は足元。
    if (actor && mLayout)
    {
        for (const auto& item : mLayout->staticObjects)
        {
            if (&item.position != source)
            {
                continue;
            }
            if (auto* collider = actor->GetComponent<ColliderComponent>())
            {
                actor->ComputeWorldTransform();
                position.y += actor->GetPosition().y - collider->GetBoundingVolume()->GetWorldAABB().min.y;
            }
            break;
        }
    }
    return true;
}

bool IScene::ReadLayout(const std::string& dir)
{
    const auto path = mApp->GetAssetManager()->ResolvePath(dir) / "Layout.json";
    std::error_code ec;
    if (!std::filesystem::exists(path, ec) && !ec)
    {
        // 初回保存まではファイルを作らない。
        mLayout.emplace();
        mLayout->sourcePath = path.string();
        mLayout->sourceJson = "{}";
        mLayout->newLayout = true;
        return true;
    }
    mLayoutPath = path.string();
    mLayout = LoadSceneDesc(mLayoutPath, &mLayoutError);
    if (!mLayout)
    {
        return false;
    }
    if (!mLayout->grounds.empty())
    {
        mTerrainArea = PlaceGrounds(mLayout->grounds);
        SetPlayArea(mTerrainArea);
    }
    if (mLayout->playArea) SetPlayArea(mLayout->playArea);
    if (!mLayout->staticObjects.empty() || !mLayout->particles.empty())
    {
        RefreshStudioObjects();
    }
    // 固定位置の床を先に構築し、自動配置の小物は配列順に積み上げる。
    for (bool onTop : {false, true})
    {
        for (auto& item : mLayout->staticObjects)
        {
            if (item.onTop != onTop)
            {
                continue;
            }
            if (onTop)
            {
                SnapToTop(item.position);
            }
            detail::PlaceRegistered(std::span(&item, 1), mStaticFactories);
            auto* target = FindPreviewTarget(item.position);
            auto* actor = target ? target->actor.Resolve() : nullptr;
            if (!actor)
            {
                continue;
            }
            actor->ComputeWorldTransform();
            if (onTop && SnapToTop(item.position, &item.position))
            {
                auto transform = target->get();
                transform.position = item.position;
                target->set(transform);
            }
        }
    }
    auto resolve = [this](ScenePlacement& item) {
        if (item.onTop)
        {
            SnapToTop(item.position);
        }
    };
    if (mLayout->player)
    {
        resolve(*mLayout->player);
    }
    for (auto& item : mLayout->npcs)
    {
        resolve(item);
    }
    for (auto& item : mLayout->companions)
    {
        resolve(item);
    }
    for (auto& item : mLayout->particles)
    {
        resolve(item);
    }
    detail::PlaceRegistered(mLayout->particles, mParticleFactories);
    return true;
}

//============================================================
// InitScene
//  4フェーズをこの順で呼ぶ。派生Sceneは各フェーズだけを override する。
//============================================================
//=============================================================================
// シーンの初期化
//  環境とワールドを準備し、明示的なレイアウト指定がなければシーン ID から読み込む。
//  ゲーム側のキャラクター登録を済ませてから配置データを適用し、最後に UI を構築する。
//=============================================================================
void IScene::InitScene()
{
    const auto dir = SceneDirectory(GetSceneID(), StudioPaths::Base(*mApp->GetAssetManager()).string());
    if (!dir.empty())
    {
        const auto file = dir + "Environment.json";
        std::error_code ec;
        if (std::filesystem::exists(mApp->GetAssetManager()->ResolvePath(file), ec))
        {
            LoadEnvironment(file);
        }
    }
    DefineEnvironment();
    DefineWorld();
    if (!dir.empty())
    {
        ReadLayout(dir);
    }
    RefreshCharacters();
    SceneDiagnostics report{*mApp->GetAssetManager()};
    InspectLayout(report, nullptr);
    mLayoutBlocked = report.layoutBlocked;
    for (const auto& issue : report.issues) SDL_Log("[Scene] %s", issue.c_str());
    if (mLayout)
    {
        OnLayoutLoaded();
    }
    SpawnCharacters();
    FollowBoundaryPlayer();
    if (mLayout)
    {
        mCharacters.PlaceLayout(*mLayout);
    }
    mHud.SetWidgetFactory([this] { return CreateActor<Actor>(); });
    DefineUI();
    BindTalks();
    ReloadHud();
    UpdateHud();
}

const char* IScene::PlayerIssue(const std::string& id) const
{
    const auto it = Players().find(id);
    if (it == Players().end()) return "missing Player definition";
    if (mPlayerRequiresCombat && !it->second.hasCombat) return "Player requires combat";
    return nullptr;
}

Character* IScene::SpawnLayoutPlayer(const std::string& fallback, const PlayerSpawnDesc& desc)
{
    if (mCharacters.Player()) return nullptr;
    mLayoutPlayerDefault = fallback;
    mPlayerRequiresCombat = desc.requiresCombat;
    const auto* item = mLayout && mLayout->player ? &*mLayout->player : nullptr;
    const auto& id = item && !item->type.empty() ? item->type : fallback;
    if (const auto* issue = PlayerIssue(id))
    {
        SDL_Log("Scene %s [%s]: %s", GetSceneID(), id.c_str(), issue);
        return nullptr;
    }
    auto data = character::LoadForRole(*mApp, Players().at(id).path, character::CharacterRole::Player);
    if (!data) return nullptr;
    // カタログ走査後に定義が編集された場合も生成前に確認する。
    if (desc.requiresCombat && !data->hasCombat)
    {
        SDL_Log("Scene %s [%s]: Player requires combat", GetSceneID(), id.c_str());
        return nullptr;
    }
    const auto placement = item ? AgentPlacement{item->position, item->rotation, item->scale}
                                : desc.fallbackPlacement;
    auto player = character::CreatePlayer(*data, mApp, placement, desc.behavior);
    if (!player) return nullptr;
    auto* body = &player->GetBody();
    return mCharacters.OwnPlayer(std::move(player), true) ? body : nullptr;
}

void IScene::ProcessPlayerInput(const InputState& input, bool interactPressed)
{
    if (!mApp) return;
    if (auto* ui = mApp->GetUIStack(); ui && ui->IsGamePaused()) return;
    // 決定したフレームの入力をジャンプなどへ重ねて渡さない。
    if (interactPressed && mInteractions.TryInteract(mCharacters.Player())) return;
    mCharacters.ProcessPlayerInput(input);
}

void IScene::RegisterNPCInteraction(std::string type, InteractionDesc desc)
{
    mNPCInteractions.insert_or_assign(std::move(type), [this, desc = std::move(desc)](Prefab& npc) {
        RegisterInteraction(npc, desc);
    });
}

void IScene::RegisterNPCTalk(std::string type, NPCTalkDesc desc)
{
    if (desc.npcRole.empty()) desc.npcRole = type;
    mNPCInteractions.insert_or_assign(std::move(type), [this, desc = std::move(desc)](Prefab& npc) {
        RegisterTalk(npc, desc);
    });
}

void IScene::RegisterTalk(Prefab& target, NPCTalkDesc desc)
{
    if (desc.scenario.empty() || desc.playerRole.empty() || desc.npcRole.empty() || desc.playerRole == desc.npcRole)
    {
        SDL_Log("Scene %s: talk requires a scenario and two distinct roles", GetSceneID());
        return;
    }
    mPendingTalks.emplace_back(target.GetTargetHandle(), std::move(desc));
}

// NPC 配置後に DefineUI が作った会話枠を一度だけ解決する。
void IScene::BindTalks()
{
    for (auto& [target, desc] : mPendingTalks)
    {
        auto* body = target.Resolve();
        if (!body) continue;
        DialogueController* dialogue = nullptr;
        for (const auto& [id, controller] : mDialogues)
        {
            if (!desc.dialogue.empty() && desc.dialogue != id) continue;
            if (dialogue) { dialogue = nullptr; break; }
            dialogue = controller.get();
        }
        if (!dialogue)
        {
            SDL_Log("Scene %s [%s]: missing or ambiguous dialogue '%s'", GetSceneID(),
                    desc.scenario.c_str(), desc.dialogue.c_str());
            continue;
        }
        if (!dialogue->Supports(desc.scenario)) continue;
        RegisterInteraction(*body, {
            .radius = desc.radius,
            .prompt = std::move(desc.prompt),
            .available = [dialogue, condition = std::move(desc.available)] {
                return !dialogue->IsPlaying() && (!condition || condition());
            },
            .onInteract = [this, dialogue, npc = target, talk = std::move(desc)] {
                if (auto* player = mCharacters.Player())
                    dialogue->Play(talk.scenario, {talk.playerRole, player->GetTargetHandle()},
                                   {talk.npcRole, npc}, talk.onEnd);
            }
        });
    }
    mPendingTalks.clear();
}

std::shared_ptr<TextFont> IScene::StandardFont(int size) const
{
    return mApp->GetAssetManager()->GetFont(StandardUI::FontPath, size);
}

std::string IScene::ButtonLabel(GameButton button) const
{
    const auto* input = mApp->GetInputSystem();
    return input ? input->ButtonLabel(button) : std::string{};
}

bool IScene::ShowResult(const ResultDesc& desc)
{
    if (!mFlow || mResultMenu || (!desc.retry && desc.titleScene.empty()) ||
        (desc.retry && mRegisteredID.empty()) ||
        (!desc.titleScene.empty() && !mFlow->HasScene(desc.titleScene)))
        return false;

    std::vector<std::string> labels;
    if (desc.retry)
    {
        const auto key = ButtonLabel(GameButton::A);
        labels.push_back(desc.retryText + (key.empty() ? "" : "   " + key));
    }
    if (!desc.titleScene.empty()) labels.push_back(desc.titleText);

    // 入力から直接開いて Tick が止まる場合にも結果を反映する。
    mHud.UpdateValues();
    auto list = desc.list;
    list.heading = desc.title;
    list.pauseGame = true;
    list.allowCancel = false;
    mResultMenu = CreateActor<ChoiceListActor>(list);
    mResultMenu->Open(labels, [this, retry = desc.retry, title = desc.titleScene](int index) {
        if (retry && index == 0) RequestRestart();
        else RequestChange(title);
    });
    return true;
}

void IScene::CreateInteractionHint(std::string id)
{
    Hud().ShowTextWhen(std::move(id), [this](TextSpriteComponent& text) {
        const auto* interaction = CurrentInteraction();
        if (!interaction || interaction->prompt.empty()) return false;
        text.SetText(interaction->prompt);
        return true;
    });
}

TextSpriteComponent* IScene::CreateInteractionHint(std::string id, UIRect fallback, std::shared_ptr<TextFont> font)
{
    auto* owner = CreateActor<Actor>();
    return CreateHudText(*owner, Hud(), std::move(id), fallback, std::move(font), [this, owner] {
        const auto* interaction = CurrentInteraction();
        if (!interaction || interaction->prompt.empty()) return false;
        owner->GetComponent<TextSpriteComponent>()->SetText(interaction->prompt);
        return true;
    });
}

DialogueController* IScene::CreateDialogue(std::string id, MessageBoxActor::Desc box,
                                           std::optional<ChoiceListActor::Desc> choices)
{
    auto* shot = CreateActor<DialogueShot>();
    box.pauseGame = true;
    box.enableBToClose = false;
    auto* message = CreateHudMessageBox(id, box);
    if (choices)
    {
        if (!choices->font) choices->font = box.font;
        choices->allowCancel = false;
        choices->pauseGame = true;
        message->AttachChoiceList(CreateActor<ChoiceListActor>(*choices));
    }
    DialogueController::Display display{
        ScenarioPlayer::MessageBox(*message), [message] { message->Close(); }, choices.has_value()};
    auto& controller = mDialogues.emplace_back(std::move(id), std::make_unique<DialogueController>(
        *this, *shot, std::move(display), StudioPaths::Base(*mApp->GetAssetManager())));
    return controller.second.get();
}

MessageBoxActor* IScene::CreateHudMessageBox(std::string id, const MessageBoxActor::Desc& desc)
{
    auto* box = CreateActor<MessageBoxActor>(desc);
    Hud().BindMessageBox(std::move(id), box);
    return box;
}

// 編集パネルでの変更は描画中に届くため、テクスチャのロードと部品の生成は次の更新で行う。
void IScene::UpdateHud()
{
    if (!mHud.Empty()) mHud.Resize(GetUIRootRect(mApp->GetRenderer()));
    mHud.UpdateVisibility();
    auto& sample = mHud.preview;
    if (sample.changed)
    {
        sample.changed = false;
        if (sample.id.empty())
        {
            if (mHudSample) mHudSample->SetEnabled(false);
        }
        else
        {
            if (!mHudSample)
            {
                MessageBoxActor::Desc desc;
                desc.font = mApp->GetAssetManager()->GetFont(desc.defaultFontPath, 24);
                mHudSample = CreateActor<MessageBoxActor>(desc);
            }
            sample.style.ApplyTo(*mHudSample, sample.rect);
            sample.pages = mHudSample->PreviewMessage(sample.text);
        }
    }
    if (!mHud.ImagesChanged()) return;
    const auto& images = mHud.Images();
    if (!images.empty() && !mHudImageActor) mHudImageActor = CreateActor<toy::Actor>();
    while (mHudSprites.size() < images.size())
        mHudSprites.push_back(mHudImageActor->CreateComponent<toy::NineSliceSpriteComponent>());
    for (size_t i = 0; i < mHudSprites.size(); ++i)
    {
        auto* sprite = mHudSprites[i];
        sprite->SetVisible(false);
        if (i >= images.size() || !images[i].visible)
        {
            sprite->SetTexture(nullptr);
            continue;
        }
        const auto& image = images[i];
        auto texture = mApp->GetAssetManager()->GetTexture(image.texture);
        if (!texture || texture->GetWidth() <= 0 || texture->GetHeight() <= 0) continue;
        sprite->SetTexture(texture);
        sprite->SetDrawOrder(image.drawOrder);
        sprite->SetOffset(Vector3(image.rect.Left(), image.rect.Top(), 0));
        sprite->SetSize(image.rect.size);
        const auto& slice = image.nineSlice;
        // 分割なしでは中央の 1 枚だけを描く。小さい画像への差し替えでも UV を反転させない。
        if (slice.enabled && slice.Fits(texture->GetWidth(), texture->GetHeight()))
            sprite->SetBorder(slice.left, slice.top, slice.right, slice.bottom);
        else
            sprite->SetBorder(0);
        sprite->SetCornerScale(slice.cornerScale);
        sprite->SetVisible(true);
    }
    mHud.MarkImagesApplied();
}

void IScene::InspectLayout(SceneDiagnostics& report, const std::string* layoutDraft) const
{
    const std::string id = GetSceneID();
    report.layoutFile = mLayout ? mLayout->sourcePath : mLayoutPath;
    std::string error = mLayoutError;
    std::optional<SceneDesc> draft;
    const auto* layout = GetSceneDesc();
    if (layoutDraft)
    {
        draft = ParseSceneLayout(report.layoutFile, *layoutDraft, error);
        layout = draft ? &*draft : nullptr;
    }
    if (!error.empty()) report.BlockLayout(id, error);
    if (layout)
    {
        report.CheckLayout(*layout);
        auto missing = [&](const std::string& type, const char* kind) {
            report.Report(report.layoutFile, type, std::string("missing ") + kind + " definition");
        };
        if (mLayoutPlayerDefault)
        {
            const auto& type = layout->player && !layout->player->type.empty() ? layout->player->type : *mLayoutPlayerDefault;
            if (const auto* issue = PlayerIssue(type)) report.Report(report.layoutFile, type, issue);
        }
        for (const auto& p : layout->npcs)
            if (!NPCs().contains(p.type)) missing(p.type, "NPC");
        for (const auto& p : layout->companions)
            if (!Companions().contains(p.type)) missing(p.type, "Companion");
        for (const auto& p : layout->spawners)
            if (!Enemies().contains(p.type)) missing(p.type, "Enemy");
        for (const auto& p : layout->staticObjects)
            if (!StaticObjects().contains(p.type)) missing(p.type, "Object");
        for (const auto& p : layout->particles)
            if (!Particles().contains(p.type)) missing(p.type, "Particle");
        ValidateLayout(*layout, report);
    }
}

HudLayout IScene::InspectHud(SceneDiagnostics& report, const HudLayout* hudDraft) const
{
    const std::string id = GetSceneID();
    if (!StudioPaths::ValidId(id)) return {};
    const auto base = StudioPaths::Base(report.assets);
    const StudioPaths paths(base);
    report.hudFile = (paths.Resolve(StudioPaths::Scene(id)) / "HUD.json").string();
    HudLayout hud;
    try
    {
        const auto assignment = LoadHudAssignment(base, id);
        report.hudFile = paths.Resolve(StudioPaths::HUD(assignment.hudID)).string();
        if (hudDraft)
        {
            HudLayoutJson(*hudDraft); // 保存時と同じ形式検査
            hud = *hudDraft;
        }
        else if (assignment.hudID != id || std::filesystem::exists(report.hudFile))
            hud = LoadHudLayout(report.hudFile);
    }
    catch (const std::exception& e)
    {
        report.Report(report.hudFile, id, e.what());
        return {};
    }
    report.CheckHud(hud, mHud);
    ValidateHud(hud, report);
    return hud;
}

std::vector<std::string> IScene::CheckScene(const std::string* layoutDraft, const HudLayout* hudDraft) const
{
    SceneDiagnostics report{*mApp->GetAssetManager()};
    InspectLayout(report, layoutDraft);
    InspectHud(report, hudDraft);
    return std::move(report.issues);
}

void IScene::ReloadHud()
{
    SceneDiagnostics report{*mApp->GetAssetManager()};
    auto layout = InspectHud(report, nullptr);
    for (const auto& issue : report.issues) SDL_Log("[Scene] %s", issue.c_str());
    mHud.SetLayout(std::move(layout), GetUIRootRect(mApp->GetRenderer()));
}

std::optional<PlayArea> IScene::PlaceGround(const GroundDesc& desc)
{
    return PlaceGrounds({&desc, 1});
}

std::optional<PlayArea> IScene::PlaceGrounds(std::span<const GroundDesc> grounds)
{
    std::optional<PlayArea> bounds;
    std::vector<Polygon> polygons;
    for (const auto& desc : grounds)
    {
        auto mesh = mApp->GetAssetManager()->GetMesh(desc.model);
        if (!mesh)
        {
            continue;
        }
        auto* actor = CreateActor<toy::Actor>();
        actor->SetPosition(desc.position);
        actor->SetRotation(desc.rotation);
        actor->SetScale(desc.scale);

        auto* component = actor->CreateComponent<toy::MeshComponent>();
        component->SetMesh(mesh);
        component->SetAxisScale(desc.axisScale);
        component->SetToonRender(false);
        component->SetEnableShadow(false);

        if (!desc.collision && !desc.autoPlayArea)
        {
            continue;
        }
        const auto world = component->LocalScaleMatrix() * actor->GetWorldTransform();
        for (const auto& vertices : mesh->GetVertexArray())
        {
            const auto part = vertices->GetWorldPolygons(world);
            if (desc.collision)
            {
                polygons.insert(polygons.end(), part.begin(), part.end());
            }
            if (!desc.autoPlayArea)
            {
                continue;
            }
            for (const auto& polygon : part)
            {
                for (const auto& point : {polygon.a, polygon.b, polygon.c})
                {
                    const Vector3 p{point.x, 0, point.z};
                    if (!bounds)
                    {
                        bounds = PlayArea{p, p};
                    }
                    bounds->min.x = std::min(bounds->min.x, p.x);
                    bounds->min.z = std::min(bounds->min.z, p.z);
                    bounds->max.x = std::max(bounds->max.x, p.x);
                    bounds->max.z = std::max(bounds->max.z, p.z);
                }
            }
        }
    }
    // 物理ワールドの地形は一括登録。後のメッシュで先の地形を消さない。
    if (mHasGround || !polygons.empty())
    {
        mApp->GetPhysWorld()->SetGroundPolygons(polygons);
    }
    mHasGround = !polygons.empty();
    return bounds;
}

void IScene::ConstrainToPlayArea(Prefab& prefab) const
{
    if (mPlayArea)
    {
        prefab.SetPositionBoundsXZ(mPlayArea->min, mPlayArea->max);
    }
}

void IScene::FollowBoundaryPlayer()
{
    if (mFollowPlayer && mCharacters.Player())
        UpdatePlayAreaBoundary(mCharacters.Player()->GetPosition());
}

void IScene::CreatePlayAreaBoundary(const Vector3& color, bool followPlayer)
{
    if (!mPlayArea || !mPlayAreaBoundary.empty())
    {
        return;
    }
    mFollowPlayer = followPlayer;

    const auto& [min, max] = *mPlayArea;
    const float width = max.x - min.x;
    const float depth = max.z - min.z;
    if (!std::isfinite(width) || !std::isfinite(depth) || width <= 0.0f || depth <= 0.0f)
    {
        return;
    }

    constexpr int dashesPerSection = 4;
    constexpr float edgeInset = 0.04f;
    constexpr float stripWidth = 0.28f;
    constexpr float heightOffset = 0.08f;

    auto* actor = CreateActor<Actor>();
    const auto addEdge = [&](const Vector3& start, const Vector3& along,
                             const Vector3& inward, float length)
    {
        // 大きく拡縮した地形でも辺ごとの描画区間数を抑える。
        const float dashSpacing = std::max(2.0f, length / 2048.0f);
        const float dashLength = dashSpacing * 0.625f;
        const float sectionLength = dashesPerSection * dashSpacing;
        for (float offset = 0.0f; offset < length; offset += sectionLength)
        {
            const float end = std::min(offset + sectionLength, length);
            std::vector<Vector3> triangles;
            for (float dash = offset; dash < end; dash += dashSpacing)
            {
                const auto a = start + along * (dash + std::min(0.25f, (end - dash) * 0.25f))
                                     + inward * edgeInset;
                const auto b = start + along * std::min(dash + 0.25f + dashLength, end)
                                     + inward * edgeInset;
                const auto strip = inward * stripWidth;
                Vector3 corners[] = {a, b, b + strip, a + strip};
                bool onGround = true;
                for (auto& corner : corners)
                {
                    if (!SnapToTerrain(corner, heightOffset))
                    {
                        onGround = false;
                        break;
                    }
                }
                if (onGround)
                {
                    triangles.insert(triangles.end(), {
                        corners[0], corners[1], corners[2],
                        corners[0], corners[2], corners[3],
                    });
                }
            }

            if (!triangles.empty())
            {
                auto* mesh = actor->CreateComponent<UnlitMeshComponent>(100, VisualLayer::Effect3D);
                mesh->SetStyle({.color = color, .depthWrite = false, .useFog = true});
                mesh->SetAlphaMultiplier(0.0f);
                mesh->SetTriangles(triangles);
                mPlayAreaBoundary.push_back({mesh, start + along * offset, start + along * end});
            }
        }
    };

    addEdge(Vector3(min.x, 0.0f, min.z), Vector3::UnitX, Vector3::UnitZ, width);
    addEdge(Vector3(min.x, 0.0f, max.z), Vector3::UnitX, Vector3::UnitZ * -1.0f, width);
    addEdge(Vector3(min.x, 0.0f, min.z), Vector3::UnitZ, Vector3::UnitX, depth);
    addEdge(Vector3(max.x, 0.0f, min.z), Vector3::UnitZ, Vector3::UnitX * -1.0f, depth);
}

void IScene::UpdatePlayAreaBoundary(const Vector3& observerPosition)
{
    constexpr float visibleDistance = 22.0f;
    constexpr float fullOpacityDistance = 6.0f;
    for (const auto& section : mPlayAreaBoundary)
    {
        const float dx = observerPosition.x - std::clamp(observerPosition.x, section.start.x, section.end.x);
        const float dz = observerPosition.z - std::clamp(observerPosition.z, section.start.z, section.end.z);
        const float distance = std::sqrt(dx * dx + dz * dz);
        const float t = std::clamp((visibleDistance - distance) / (visibleDistance - fullOpacityDistance),
                                   0.0f, 1.0f);
        section.mesh->SetAlphaMultiplier(t * t * (3.0f - 2.0f * t));
    }
}

//============================================================
// Unload
//============================================================
void IScene::Unload()
{
    for (auto& [id, dialogue] : mDialogues) dialogue->Cancel();
    mPendingTalks.clear();
    if (mResultMenu) mResultMenu->Close();
    mResultMenu = nullptr;
    mHud = {};
    mHudSample = nullptr;
    mHudImageActor = nullptr;
    mHudSprites.clear();
    mInteractions.Clear();
    mNPCInteractions.clear();
    mCharacters.Clear();
    mLayoutPlayerDefault.reset();
    mPlayerRequiresCombat = false;
    mPreviewTargets.clear();
    UnloadScene();
    mDialogues.clear();
    
    if (mHasGround)
    {
        mApp->GetPhysWorld()->SetGroundPolygons({});
        mHasGround = false;
    }

    mFollowPlayer = false;
    mPlayAreaBoundary.clear();
    mFixedCamera = nullptr;
    mTerrainArea.reset();
    mPlayArea.reset();
    ReleaseEnvironment();
    mWeather.SetLayers(false, false);
    mWeather.SetWeatherDome(nullptr);
    mWeather.SetWeatherOverlay(nullptr);
    DestroyAllActors();
    mSkyWeather = {};
    mApp = nullptr;
}

//============================================================
// DestroyAllActors
//============================================================
void IScene::DestroyAllActors()
{
    for (const auto& handle : mActors)
    {
        if (auto* actor = handle.Resolve())
        {
            actor->DestroyActor();
        }
    }
    mTimedParticles.clear();
    mActors.clear();
}

} // namespace toy::kit
