#include "Asset/Material/Material.h"
#include "Render/GL/GLShader.h"
#include "Render/GL/UniformNamesGL.h"
#include "Asset/Material/Texture.h"

namespace toy {

// シェーダーを直接受け取る場合と共有ポインタで受け取る場合で、同じ材質設定を使う。
void Material::BindToShader(GLShader* shader, int textureUnit) const
{
    if (!shader)
    {
        return;
    }

    namespace uniform = toy::glsl::Material;
    shader->SetBooleanUniform(uniform::OverrideEnable, mOverrideColor);
    shader->SetVectorUniform(uniform::OverrideColor, mUniformColor);
    shader->SetVectorUniform(uniform::BaseColor, mDiffuseColor);
    shader->SetFloatUniform(uniform::SpecPower, mShininess);

    // 単色描画でも、設定済みのベースマップは同じスロットにバインドする。
    if (mDiffuseMap)
    {
        mDiffuseMap->SetActive(textureUnit);
    }
    shader->SetTextureUniform(uniform::BaseMap, textureUnit);
    shader->SetBooleanUniform(uniform::UseTexture, UseTextureFinal() && !mOverrideColor);
}

void Material::BindToShader(std::shared_ptr<GLShader> shader, int textureUnit) const
{
    BindToShader(shader.get(), textureUnit);
}

} // namespace toy
