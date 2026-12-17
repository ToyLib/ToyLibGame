#include "KitObject/ObjectPlacement.h"
#include "Asset/AssetManager.h"
#include "Asset/Geometry/Mesh.h"
#include "Audio/SoundComponent.h"
#include "Engine/Core/Actor.h"
#include "Engine/Core/Application.h"
#include "Graphics/Mesh/MeshComponent.h"
#include "Physics/ColliderComponent.h"
#include "Physics/BoundingVolumeComponent.h"
#include "Physics/ColliderFlags.h"
#include "Physics/GravityComponent.h"
#include "Physics/PhysWorld.h"
#include "Graphics/Sprite/GroundConformSpriteComponent.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace toy::kit {
namespace {
// 板の向きとは独立した接地影。配置倍率の編集も描画時に反映する。
class ObjectShadow final : public GroundConformSpriteComponent
{
public:
    explicit ObjectShadow(Actor* owner) : GroundConformSpriteComponent(owner)
    {
        SetGridDiv(6);
        SetGroundLift(.025f);
    }

    void Configure(const ObjectData& data, const Cube& bounds, bool preview)
    {
        mPreview = preview;
        mBottom = (bounds.min + bounds.max) * .5f;
        mBottom.y = bounds.min.y;
        mBottom += data.offset;
        const auto size = bounds.max - bounds.min;
        mDiameter = std::max(size.x, size.z) * data.shadowScale;
        SetAlpha(data.shadowAlpha);
    }

private:
    void PreDraw() override
    {
        const auto& world = GetOwner()->GetWorldTransform();
        const auto bottom = Vector3::Transform(mBottom, world);
        if (std::abs(bottom.y - mBottomY) > .001f) mGridVAO.reset();
        mBottomY = bottom.y;
        SetOffsetPosition(bottom - GetOwner()->GetPosition());
        const float width = mDiameter * GetOwner()->GetScale();
        SetSize(width, width);
        SetMaxDeltaFromCenter(width * .75f);
        GroundConformSpriteComponent::PreDraw();
    }

    bool SampleGroundAtXZ(const Vector3& point, GroundHit& hit) const override
    {
        if (mPreview)
        {
            // Designer には地形がないので、表示物の底面を仮の床にする。
            hit = {};
            hit.hit = true;
            hit.y = mBottomY;
            return true;
        }
        auto* actor = GetOwner();
        auto* physics = actor->GetApp()->GetPhysWorld();
        const auto delta = point - actor->GetPosition() - mOffsetPosition;
        // 中心では足元の面を優先し、周囲では斜面を上る分だけ探索開始点を上げる。
        const float radius = std::hypot(delta.x, delta.z);
        float y = mBottomY;
        if (auto* gravity = actor->GetComponent<GravityComponent>(); gravity && gravity->HasGroundPose())
            y = gravity->GetGroundPose().y;
        return physics && physics->GetGroundHitSweepDown(y + radius + .2f, -FLT_MAX,
            point.x, point.z, C_GROUND, hit, actor->GetComponent<ColliderComponent>());
    }

    bool mPreview {};
    Vector3 mBottom { Vector3::Zero };
    float mDiameter {};
    float mBottomY {};
};

// Designer とシーンの両方で、Actor の時間に合わせて輪郭色を更新する。
class OutlineCycle final : public Component
{
public:
    OutlineCycle(Actor* owner, MeshComponent* mesh) : Component(owner), mMesh(mesh) {}

    void Configure(const ObjectOutline& style)
    {
        mStyle = style;
        Update(0);
    }

    void Update(float dt) override
    {
        mElapsed += dt;
        if (mElapsed > mStyle.cycleSec)
        {
            mElapsed = 0;
        }
        const float t = mStyle.cycleSec > 0 ? mElapsed / mStyle.cycleSec : 0;
        mMesh->SetContourColor(mStyle.start * (1 - t) + mStyle.end * t);
    }

private:
    MeshComponent* mMesh;
    ObjectOutline mStyle;
    float mElapsed { 0 };
};
}

void ApplyObjectShadow(Actor& actor, const ObjectData& data, const Cube& bounds, bool preview)
{
    auto* shadow = actor.GetComponent<ObjectShadow>();
    if (!data.simpleShadow)
    {
        if (shadow) shadow->SetVisible(false);
        return;
    }
    if (!shadow)
    {
        auto texture = actor.GetApp()->GetAssetManager()->GetSoftShadowTexture();
        if (!texture) return;
        shadow = actor.CreateComponent<ObjectShadow>();
        shadow->SetTexture(texture);
    }
    shadow->Configure(data, bounds, preview);
    shadow->SetVisible(true);
}

void ApplyObjectBillboard(BillboardComponent& board, const ObjectData& data)
{
    board.SetFacing(data.facing);
    board.SetPivot(data.pivot);
    board.SetLocalOffset(data.offset);
    board.SetShading(data.shading);
    board.SetEnableFog(data.fog);
    board.SetAlphaMask(data.alphaMask);
}

void ApplyObjectMesh(MeshComponent& mesh, const ObjectData& data)
{
    mesh.SetLocalPositon(data.offset);
    mesh.SetToonRender(data.toon);
    mesh.SetEnableShadow(data.shadow);
    mesh.SetContourFactor(data.outline.factor);
    auto* owner = mesh.GetOwner();
    // プレビューで設定を繰り返し適用しても、輪郭色の更新用コンポーネントは共有する。
    auto* cycle = owner->GetComponent<OutlineCycle>();
    if (!cycle && data.outline.factor > 1 && data.outline.cycleSec > 0)
    {
        cycle = owner->CreateComponent<OutlineCycle>(&mesh);
    }
    if (cycle)
    {
        cycle->Configure(data.outline);
    }
    else
    {
        mesh.SetContourColor(data.outline.start);
    }
}

void PlaceObject(Actor& actor, const ObjectData& data, const ScenePlacement& item)
{
    auto* assets = actor.GetApp()->GetAssetManager();
    Cube bounds;
    const bool needsCollider = data.wall || data.ground || data.ceiling || data.gravity;
    if (data.IsBillboard())
    {
        auto texture = assets->GetTexture(data.texture);
        if (!texture) return;
        auto* board = actor.CreateComponent<BillboardComponent>();
        board->SetTexture(texture);
        ApplyObjectBillboard(*board, data);
        bounds = data.BillboardBounds(texture->GetWidth(), texture->GetHeight());
    }
    else
    {
        auto asset = assets->GetMesh(data.model);
        if (!asset) return;
        auto* mesh = actor.CreateComponent<MeshComponent>();
        mesh->SetMesh(asset);
        ApplyObjectMesh(*mesh, data);
        if (data.simpleShadow || needsCollider)
            bounds = BoundingVolumeComponent::MeshBounds(asset->GetVertexArray());
    }
    actor.SetActorID(item.type);
    actor.SetPosition(item.position);
    // スケールは配置側の指定を優先し、回転はモデルの初期姿勢に配置時の回転を合成する。
    actor.SetScale(item.scale.value_or(data.scale));
    actor.SetRotation(Quaternion::Concatenate(Quaternion::FromEulerDegrees(data.rotation), item.rotation));
    if (needsCollider)
    {
        auto* collider = actor.CreateComponent<ColliderComponent>();
        const auto box = data.Bounds(bounds);
        collider->GetBoundingVolume()->ComputeBoundingVolume(box.min, box.max);
        collider->SetFlags((data.wall ? C_WALL : 0) | (data.ground ? C_GROUND : 0) |
                           (data.ceiling ? C_CEILING : 0) | (data.gravity ? C_FOOT : 0));
        collider->SetEnabled(true);
        if (data.gravity)
        {
            actor.CreateComponent<GravityComponent>();
        }
    }
    if (data.simpleShadow) ApplyObjectShadow(actor, data, bounds, false);
    if (!data.sound.empty())
    {
        auto* audio = actor.CreateComponent<SoundComponent>();
        audio->SetSound(data.sound);
        audio->Enable3DSound(true);
        audio->SetLoop(data.loop);
        audio->SetVolume(data.volume);
        audio->Play();
    }
    for (const auto& ref : data.particles)
    {
        LoadParticle(*actor.GetApp(), ref.type).Attach(actor, ref);
    }
}
} // namespace toy::kit
