#pragma once

#include "Graphics/Effect/SceneCaptureComponent.h"
#include "Graphics/Effect/RenderSurfaceComponent.h"
#include <filesystem>

namespace toy::kit {

enum class CaptureMount { World, FollowActor, FollowBone, LookAt };
inline constexpr const char* CaptureMountNames[] = {"World", "FollowActor", "FollowBone", "LookAt"};

struct CaptureAttachment
{
    CaptureMount mode = CaptureMount::World;
    Vector3 position = Vector3::Zero;
    Vector3 rotation = Vector3::Zero;
    std::string bone;
    bool followPosition = true, followRotation = true, followScale = false, hideTarget = false;
};

class MountedCapture : public SceneCaptureComponent
{
public:
    explicit MountedCapture(Actor* actor);
    void Bind(ActorHandle target);
    void Update(float dt) override;
    bool ApplyPose();
    CaptureAttachment attachment;

private:
    ActorHandle mTarget;
    Vector3 mPosition;
    Quaternion mRotation;
    float mScale;
};

struct SceneCaptureData
{
    std::string id = "NewCapture";
    CaptureMode mode = CaptureMode::Mirror;
    SceneCaptureComponent::Desc camera{.updateHz = 30};
    CaptureAttachment attachment;
    SurfaceInfo area{10, 10};
    bool surface = true;
    SurfaceMode material = SurfaceMode::Mirror;
    float width = 10, height = 10, opacity = 1;
    bool flipX = true, flipY = false;
    Vector3 tint{1, 1, 1};
    float scanlineStrength = 1;
    void ApplySurface(RenderSurfaceComponent& plane) const;
};

std::string CaptureJson(const SceneCaptureData& data);
SceneCaptureData ReadCapture(const std::filesystem::path& file);
void SaveCapture(const std::filesystem::path& file, const SceneCaptureData& data,
                 const std::string& original = {});
MountedCapture* AttachCapture(Actor& actor, const SceneCaptureData& data);

} // namespace toy::kit
