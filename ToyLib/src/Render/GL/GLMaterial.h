#pragma once
#include "Render/ResolvedMeshMaterial.h"

namespace toy
{
class GLShader;
void BindGLMaterial(GLShader& shader, const ResolvedMeshMaterial& material,
                    int unit, Texture* fallback);
}
