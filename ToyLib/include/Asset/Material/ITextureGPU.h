#pragma once

namespace toy {

//============================================================
// ITextureGPU
//  Texture から利用する GPU リソースの共通操作。
//  ピクセルの転送、描画先の確保、バインドと解放を OpenGL / Vulkan の各実装に委ねる。
//============================================================
class ITextureGPU
{
public:
    virtual ~ITextureGPU() = default;

    virtual bool CreateFromPixels(const void* pixels,
                                  int width,
                                  int height,
                                  bool hasAlpha) = 0;

    virtual void CreateShadowMap(int width, int height) = 0;

    virtual void CreateRenderColorRGBA8(int w, int h) = 0;

    virtual void SetActive(int unit) = 0;

    virtual void Unload() = 0;
};

} // namespace toy
