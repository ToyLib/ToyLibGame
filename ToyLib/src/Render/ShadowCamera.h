#pragma once

#include "Render/FrameQueue.h"
#include <array>
#include <cmath>

namespace toy {

//=============================================================================
// ShadowCamera
//  近距離と遠距離でライトの視点を共有する。遠距離側は平行投影の幅と高さをそれぞれ 4 倍にする。
//=============================================================================
struct ShadowCamera
{
    float width;
    float height;
    float nearPlane;
    float farPlane;
    float lightDistance;

    // 指定時は近距離カスケードのテクセル単位でビューの原点を揃える。
    int snapWidth  { 0 };
    int snapHeight { 0 };

    std::array<Matrix4, kShadowCascadeCountMax> Build(const Vector3& cameraPosition,
                                                     const Vector3& cameraForward,
                                                     const Vector3& lightDirection) const
    {
        const Vector3 center = cameraPosition + cameraForward * 30.0f;
        const Vector3 eye = center - lightDirection * lightDistance;
        Matrix4 view = Matrix4::CreateLookAt(eye, center, Vector3::UnitY);
        if (snapWidth > 0 && snapHeight > 0)
        {
            const float dx = width / static_cast<float>(snapWidth);
            const float dy = height / static_cast<float>(snapHeight);
            Vector3 origin = view.GetTranslation();
            origin.x = std::floor(origin.x / dx) * dx;
            origin.y = std::floor(origin.y / dy) * dy;
            view.SetTranslation(origin);
        }

        static_assert(kShadowCascadeCountMax == 2);
        return {
            view * Matrix4::CreateOrtho(width, height, nearPlane, farPlane),
            view * Matrix4::CreateOrtho(width * 4.0f, height * 4.0f, nearPlane, farPlane)
        };
    }
};

} // namespace toy
