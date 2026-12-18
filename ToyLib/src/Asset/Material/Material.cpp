#include "Asset/Material/Material.h"

namespace toy {

Material::Material() = default;

void Material::SetOverrideColor(bool enable, const Vector3& color)
{
    mOverrideColor = enable;
    mUniformColor  = color;
}

TextureHandle Material::GetDiffuseTextureHandle() const
{
    TextureHandle h;
    h.ptr = mDiffuseMap.get();
    return h;
}

} // namespace toy
