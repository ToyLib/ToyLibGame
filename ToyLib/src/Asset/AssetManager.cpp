#include "Utils/Log.h"
#include <limits>
#include "Asset/AssetManager.h"
#include "Asset/Material/Texture.h"
#include "Asset/Geometry/Mesh.h"
#include "Asset/Audio/SoundEffect.h"
#include "Asset/Audio/Music.h"
#include "Asset/Font/TextFont.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace toy {

AssetManager::AssetManager() = default;
AssetManager::~AssetManager()
{
    UnloadData();
}

void AssetManager::Mount(const std::string& name, const std::filesystem::path& root, Directories directories)
{
    if (mMounts.Mount(name, root, std::move(directories))) UnloadData(name);
}

void AssetManager::Unmount(const std::string& name)
{
    if (mMounts.Unmount(name)) UnloadData(name);
}

std::filesystem::path AssetManager::ResolvePath(const std::string& mount, const std::filesystem::path& path) const
{
    return mMounts.ResolvePath(mount, path);
}

std::pair<std::string, std::string> AssetManager::SplitPath(const std::string& logical) const
{
    return mMounts.SplitPath(logical);
}

std::filesystem::path AssetManager::ResolveLogicalPath(const std::filesystem::path& logical) const
{
    return mMounts.ResolveLogicalPath(logical);
}

void AssetManager::UnloadData(const std::string& name)
{
    mMeshes.Clear(name);
    mTextures.Clear(name);
    mMusics.Clear(name);
    mSoundEffects.Clear(name);
    mTextFonts.Clear(name);
}

void AssetManager::UnloadData()
{
    mMeshes.Clear();
    mTextures.Clear();
    mMusics.Clear();
    mSoundEffects.Clear();
    mTextFonts.Clear();
}

std::shared_ptr<Mesh> AssetManager::GetMesh(const std::string& mount, const std::string& path, bool isRightHanded)
{
    const auto relative = mMounts.Relative(mount, path);
    return mMeshes.Get({mount, relative, isRightHanded}, [&](Mesh& asset) {
        return asset.Load(mount + "/" + relative, this, isRightHanded);
    });
}

std::shared_ptr<Texture> AssetManager::GetTexture(const std::string& mount, const std::string& path)
{
    const auto relative = mMounts.Relative(mount, path);
    return mTextures.Get({mount, relative}, [&](Texture& asset) {
        return asset.Load(mount + "/" + relative, this);
    });
}

std::shared_ptr<SoundEffect> AssetManager::GetSoundEffect(const std::string& mount, const std::string& path)
{
    const auto relative = mMounts.Relative(mount, path);
    return mSoundEffects.Get({mount, relative}, [&](SoundEffect& asset) {
        return asset.Load(mount + "/" + relative, this);
    });
}

std::shared_ptr<Music> AssetManager::GetMusic(const std::string& mount, const std::string& path)
{
    const auto relative = mMounts.Relative(mount, path);
    return mMusics.Get({mount, relative}, [&](Music& asset) {
        return asset.Load(mount + "/" + relative, this);
    });
}

std::shared_ptr<TextFont> AssetManager::GetFont(const std::string& mount, const std::string& path, int pointSize)
{
    const auto relative = mMounts.Relative(mount, path);
    return mTextFonts.Get({mount, relative, pointSize}, [&](TextFont& asset) {
        const auto file = ResolvePath(mount, relative).string();
        if (asset.Load(file, pointSize)) return true;
        LogError("[AssetManager] Failed to load font: %s (size: %d)", file.c_str(), pointSize);
        return false;
    });
}

std::shared_ptr<Texture> AssetManager::GetEmbeddedTexture(const std::string& nameKey,
                                                           const uint8_t* data, size_t dataSize)
{
    const auto [mount, path] = SplitPath(nameKey);
    return mTextures.Get({mount, path, detail::TextureSource::Embedded}, [&](Texture& texture) {
        return data && dataSize && dataSize <= std::numeric_limits<int>::max()
            && texture.LoadFromMemory(data, static_cast<int>(dataSize));
    });
}

std::shared_ptr<Texture> AssetManager::GetSoftShadowTexture()
{
    return mTextures.Get({{}, "SoftShadow", detail::TextureSource::Builtin}, [](Texture& texture) {
        return texture.CreateAlphaCircle(128, .5f, .5f, Vector3::Zero, .8f);
    });
}

std::shared_ptr<Texture> AssetManager::GetWhite1x1Texture()
{
    return mTextures.Get({{}, "White", detail::TextureSource::Builtin}, [](Texture& texture) {
        uint8_t px[4] = {255, 255, 255, 255};
        return texture.CreateFromPixels(px, 1, 1, true);
    });
}

namespace {

// 角丸矩形（原点中心、半サイズ half、角の半径 r）までの符号付き距離（内側が負）
float RoundedRectSDF(float px, float py, float half, float r)
{
    const float qx = std::fabs(px) - (half - r);
    const float qy = std::fabs(py) - (half - r);
    const float ox = std::max(qx, 0.0f);
    const float oy = std::max(qy, 0.0f);
    return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - r;
}

// 距離 → 被覆率（1px 幅でアンチエイリアス）
float Coverage(float sdf)
{
    return std::clamp(0.5f - sdf, 0.0f, 1.0f);
}

} // namespace

std::shared_ptr<class Texture> AssetManager::GetRoundedRectTexture(int radius, int lineWidth)
{
    radius    = std::max(radius, 1);
    lineWidth = std::clamp(lineWidth, 0, radius);

    const std::string nameKey =
        "__sys_ROUNDRECT_r" + std::to_string(radius) + "_w" + std::to_string(lineWidth);
    return mTextures.Get({{}, nameKey, detail::TextureSource::Builtin}, [&](Texture& texture) {
        // 角 radius px ＋ 中央 4px（9-slice で伸ばす部分）
        const int   size = radius * 2 + 4;
        const float half = size * 0.5f;

        std::vector<uint8_t> px(static_cast<size_t>(size) * size * 4);
        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                // ピクセル中心で評価
                const float cx = (x + 0.5f) - half;
                const float cy = (y + 0.5f) - half;

                float a = Coverage(RoundedRectSDF(cx, cy, half, static_cast<float>(radius)));
                if (lineWidth > 0)
                {
                    // 内側の角丸矩形をくり抜いて枠線にする
                    const float inner = Coverage(RoundedRectSDF(cx, cy, half - lineWidth,
                                                                static_cast<float>(radius - lineWidth)));
                    a = std::max(0.0f, a - inner);
                }

                uint8_t* p = &px[(static_cast<size_t>(y) * size + x) * 4];
                p[0] = 255;
                p[1] = 255;
                p[2] = 255;
                p[3] = static_cast<uint8_t>(a * 255.0f + 0.5f);
            }
        }

        return texture.CreateFromPixels(px.data(), size, size, true);
    });
}

} // namespace toy
