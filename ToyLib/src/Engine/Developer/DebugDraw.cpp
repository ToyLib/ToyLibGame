#include "Engine/Developer/DebugDraw.h"
#include "Engine/Developer/DebugDrawSystem.h"

namespace toy
{

// 全呼び出し元で線分の蓄積先を共有する。Shutdown() 後は次の Initialize() まで未登録の状態に戻る。
std::unique_ptr<DebugDrawSystem> DebugDraw::sSystem = nullptr;

void DebugDraw::Initialize()
{
    if (!sSystem)
    {
        sSystem = std::make_unique<DebugDrawSystem>();
    }
}

void DebugDraw::Shutdown()
{
    sSystem.reset();
}

void DebugDraw::Clear()
{
    if (sSystem)
    {
        sSystem->Clear();
    }
}

void DebugDraw::Line(const Vector3& a,
                     const Vector3& b)
{
    if (sSystem)
    {
        sSystem->AddLine(a, b);
    }
}

void DebugDraw::Ray(const Vector3& origin,
                    const Vector3& dir,
                    float length)
{
    if (sSystem)
    {
        sSystem->AddRay(origin, dir, length);
    }
}

void DebugDraw::Box(const Vector3& min,
                    const Vector3& max)
{
    if (sSystem)
    {
        sSystem->AddBox(min, max);
    }
}

void DebugDraw::Sphere(const Vector3& center,
                       float radius,
                       int segments)
{
    if (sSystem)
    {
        sSystem->AddSphere(center, radius, segments);
    }
}

void DebugDraw::Arrow(const Vector3& origin,
                      const Vector3& dir,
                      float length)
{
    if (sSystem)
    {
        sSystem->AddArrow(origin, dir, length);
    }
}

DebugDrawSystem* DebugDraw::GetSystem()
{
    return sSystem.get();
}

} // namespace toy
