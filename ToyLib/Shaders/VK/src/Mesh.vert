#version 450

layout(set = 0, binding = 0, std140, row_major) uniform SceneUBO
{
    mat4 viewProj;
    vec4 cameraPos;
    vec4 ambientLight;
    vec4 dirDir;
    vec4 dirDiffuse;
    vec4 dirSpecular;
} uScene;

layout(push_constant, row_major) uniform PC
{
    mat4 world;
    vec4 baseColor_useTex;
    vec4 misc;
    vec4 overrideColor;
} pc;

layout(location=0) in vec3 inPosition;
layout(location=1) in vec3 inNormal;
layout(location=2) in vec2 inTexCoord;

layout(location=0) out vec2 vUV;
layout(location=1) out vec3 vNormalWS;
layout(location=2) out vec3 vWorldPos;

void main()
{
    // 位置は行ベクトルとして扱い、ワールド変換、ビュー射影変換の順に掛ける。
    vec4 worldPos = vec4(inPosition, 1.0) * pc.world;
    vWorldPos = worldPos.xyz;

    gl_Position = worldPos * uScene.viewProj;

    vNormalWS = normalize(inNormal * mat3(pc.world));
    vUV = inTexCoord;
}
