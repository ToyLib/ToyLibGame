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

namespace toy::kit {
namespace {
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
        if (data.wall || data.ground || data.ceiling || data.gravity)
            bounds = BoundingVolumeComponent::MeshBounds(asset->GetVertexArray());
    }
    actor.SetActorID(item.type);
    actor.SetPosition(item.position);
    // スケールは配置側の指定を優先し、回転はモデルの初期姿勢に配置時の回転を合成する。
    actor.SetScale(item.scale.value_or(data.scale));
    actor.SetRotation(Quaternion::Concatenate(Quaternion::FromEulerDegrees(data.rotation), item.rotation));
    if (data.wall || data.ground || data.ceiling || data.gravity)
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
