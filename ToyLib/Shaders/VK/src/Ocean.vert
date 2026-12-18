#version 460

layout(set=0, binding=0, std140, row_major) uniform SceneUBO
{
    mat4 viewProj;
} uScene;

layout(push_constant) uniform OceanPC
{
    vec4 centerSize;
};

layout(location=0) in vec3 inPosition;
layout(location=2) out vec3 vWorldPos;

void main()
{
    vWorldPos = centerSize.xyz + inPosition * centerSize.w;
    gl_Position = vec4(vWorldPos, 1.0) * uScene.viewProj;
}
