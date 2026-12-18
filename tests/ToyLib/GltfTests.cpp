#include "TestSupport.h"
#include "Asset/AssetManager.h"
#include "Asset/Geometry/Mesh.h"
#include "Asset/Geometry/Polygon.h"
#include "Asset/Geometry/VertexArray.h"
#include <SDL3/SDL_stdinc.h>
#include <cmath>
#include <filesystem>
#include <cstdlib>

namespace tests {

void RunGltfTests()
{
    // CTest を経由しない ToyLibTests の一括実行でも新ローダーを選ぶ。
    const auto* env = std::getenv("TOYLIB_GLTF_LOADER");
    const std::string previous = env ? env : "";
    const bool hadValue = env != nullptr;
    CHECK(SDL_setenv_unsafe("TOYLIB_GLTF_LOADER", "cgltf", 1) == 0);
    const auto root = std::filesystem::path(__FILE__).parent_path().parent_path();
    toy::AssetManager assets;
    toy::Mesh mesh;
    for (bool rightHanded : {false, true})
    {
        CHECK(mesh.Load((root / "fixtures/GltfMotion.gltf").string(), &assets, rightHanded));
        CHECK(mesh.GetAnimationClips().size() == 1);
        const auto& clip = mesh.GetAnimationClips().front();
        CHECK(clip.mName == "Move" && clip.mDurationSeconds == 2.f);
        CHECK(mesh.GetVertexArray().size() == 2);
        const auto& triangles = mesh.GetVertexArray().front()->GetPolygons();
        CHECK(triangles.size() == 1);
        const float sign = rightHanded ? 1.f : -1.f;
        CHECK(triangles.front().a.z == sign);
        CHECK(triangles.front().a.y == (rightHanded ? 1.f : 0.f));

        // 同じ形状と同名のジョイントでも、各スキンに独立したパレットを割り当てる。
        CHECK(mesh.SkinParts().size() == 2);
        CHECK(mesh.SkinParts()[0].paletteOffset == 0 && mesh.SkinParts()[1].paletteOffset == 1);
        std::vector<Matrix4> pose;
        for (float t : {0.f, 0.999f, 1.f, 1.001f, 2.f})
        {
            mesh.ComputePoseAtTime(t, clip, pose);
            CHECK(pose.size() == 2);
            CHECK(pose[0].GetTranslation().z == sign * (t < 1.f ? 1.f : t < 2.f ? 3.f : 4.f));
            CHECK(std::abs(pose[0].GetScale().x - (1.f + t)) < 1.e-5f);
            CHECK(pose[1].GetTranslation().x == 5.f && pose[1].GetTranslation().z == 0.f);
        }
    }
    if (hadValue) SDL_setenv_unsafe("TOYLIB_GLTF_LOADER", previous.c_str(), 1);
    else SDL_unsetenv_unsafe("TOYLIB_GLTF_LOADER");
}

} // namespace tests
