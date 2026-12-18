#include "KitScene/IScene.h"
#include "Environment/OceanHeightMap.h"
#include "PlaceRegistered.h"
#include "KitStudio/StudioPaths.h"
#include "Asset/AssetManager.h"
#include "Asset/Geometry/Mesh.h"
#include "Asset/Geometry/VertexArray.h"
#include "Graphics/Mesh/MeshComponent.h"
#include "Graphics/Sprite/SpriteComponent.h"
#include "Asset/Material/Texture.h"
#include "Render/IRenderer.h"
#include "Environment/OceanComponent.h"
#include "Environment/GroundPlaneComponent.h"
#include "KitPrefab/Prefab.h"
#include "Physics/PhysWorld.h"
#include "Physics/ColliderComponent.h"
#include "Physics/BoundingVolumeComponent.h"
#include <algorithm>
#include <filesystem>

namespace toy::kit {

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

// 仮想解像度の変更やポーズ中のプレビューにも描画時に追従する。
class StageBackgroundSprite final : public SpriteComponent
{
public:
    explicit StageBackgroundSprite(Actor* owner)
        : SpriteComponent(owner, 0, VisualLayer::Background2D) { SetIsTopLeft(false); }

    BackgroundFit fit = BackgroundFit::Cover;

    void GatherRenderItems(RenderQueue& queue) override
    {
        const auto texture = GetTexture();
        if (!texture || !IsVisible()) return;
        const auto ui = GetOwner()->GetApp()->GetRenderer()->GetUIScaleInfo();
        if (ui.scale <= 0 || texture->GetWidth() <= 0 || texture->GetHeight() <= 0) return;
        const float x = ui.screenW / (ui.scale * texture->GetWidth());
        const float y = ui.screenH / (ui.scale * texture->GetHeight());
        const float uniform = fit == BackgroundFit::Cover ? std::max(x, y) : std::min(x, y);
        if (fit == BackgroundFit::Stretch) SetScale(x, y);
        else SetScale(uniform, uniform);
        SetOffset(Vector3((ui.screenW * .5f - ui.offsetX) / ui.scale,
                          (ui.screenH * .5f - ui.offsetY) / ui.scale, 0));
        SpriteComponent::GatherRenderItems(queue);
    }
};

bool IScene::ApplyStageBackground(const Background2DDesc& background)
{
    if (!background.enabled)
    {
        if (mStageBackground) mStageBackground->SetVisible(false);
        return true;
    }
    auto texture = background.texture.empty() ? nullptr : mApp->GetAssetManager()->GetTexture(background.texture);
    if (!texture)
    {
        if (mStageBackground) mStageBackground->SetVisible(false);
        return false;
    }
    if (!mStageBackground)
        mStageBackground = CreateActor<Actor>()->CreateComponent<StageBackgroundSprite>();
    mStageBackground->fit = background.fit;
    mStageBackground->SetTexture(texture);
    mStageBackground->SetVisible(true);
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
    ApplyStageBackground(mLayout->background2D);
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
            // 追従カメラは対象のアニメーション更新後に撮影できるよう、キャラクターの後に生成する。
            if (IsMountedCapture(item.type)) continue;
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

std::optional<PlayArea> IScene::PlaceGround(const GroundDesc& desc)
{
    return PlaceGrounds({&desc, 1});
}

std::optional<PlayArea> IScene::PlaceGrounds(std::span<const GroundDesc> grounds)
{
    std::optional<PlayArea> bounds;
    std::vector<Polygon> polygons;
    const bool hasOcean = std::ranges::any_of(grounds, &GroundDesc::ocean);
    std::vector<OceanComponent*> oceans;
    std::vector<Polygon> seabed;
    auto collect = [&](const GroundDesc& desc, const std::vector<Polygon>& part) {
        if (desc.collision)
        {
            polygons.insert(polygons.end(), part.begin(), part.end());
        }
        if (!desc.autoPlayArea)
        {
            return;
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
    };

    for (const auto& desc : grounds)
    {
        if (desc.planeSize)
        {
            auto* actor = CreateActor<toy::Actor>();
            actor->SetPosition(desc.position);
            GroundPlaneComponent* plane;
            if (desc.ocean)
            {
                auto* ocean = actor->CreateComponent<OceanComponent>();
                const auto& sea = desc.oceanSettings;
                oceans.push_back(ocean);
                ocean->SetShoreSettings(sea.shore);
                ocean->SetShallowColor(sea.shallowColor);
                ocean->SetWaveScale(sea.waveScale);
                ocean->SetWaveStrength(sea.waveStrength);
                ocean->SetWaveSpeed(sea.waveSpeed);
                ocean->SetWindDirection(sea.WindDirection());
                ocean->SetReflectionStrength(sea.reflectionStrength);
                ocean->SetSunGlitterStrength(sea.sunGlitterStrength);
                if (mLayout && grounds.data() == mLayout->grounds.data())
                    BindPreview(desc.position, actor);
                plane = ocean;
            }
            else
            {
                plane = actor->CreateComponent<GroundPlaneComponent>();
            }
            plane->SetFollowCamera(false);
            plane->SetSize(*desc.planeSize);
            plane->SetColor(desc.planeColor);
            if (desc.collision || desc.autoPlayArea)
                collect(desc, plane->GetGroundPolygons());
            continue;
        }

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

        if (!desc.collision && !desc.autoPlayArea && !hasOcean)
        {
            continue;
        }
        const auto world = component->LocalScaleMatrix() * actor->GetWorldTransform();
        for (const auto& vertices : mesh->GetVertexArray())
        {
            const auto part = vertices->GetWorldPolygons(world);
            if (hasOcean)
                seabed.insert(seabed.end(), part.begin(), part.end());
            collect(desc, part);
        }
    }
    if (!oceans.empty() && !seabed.empty())
    {
        auto map = OceanHeightMap::Create(seabed);
        for (auto* ocean : oceans)
            ocean->SetHeightMap(map);
    }
    // 物理ワールドの地形は一括登録。後のメッシュで先の地形を消さない。
    if (mHasGround || !polygons.empty())
    {
        mApp->GetPhysWorld()->SetGroundPolygons(polygons);
    }
    mHasGround = !polygons.empty();
    // Auto 対象をまとめた後、足元の判定点が端から外れないようにする。
    // 小さな地形でも移動範囲が残るよう、各辺の余白はその軸の長さの 10% まで。
    if (bounds && bounds->Valid())
    {
        const auto size = bounds->max - bounds->min;
        const Vector3 margin(std::min(1.f, size.x * .1f), 0.f, std::min(1.f, size.z * .1f));
        const PlayArea inset{bounds->min + margin, bounds->max - margin};
        if (inset.Valid()) return inset;
    }
    return bounds;
}

} // namespace toy::kit
