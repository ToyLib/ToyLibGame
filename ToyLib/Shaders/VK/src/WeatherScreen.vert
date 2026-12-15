#version 450

layout(location = 0) in vec2 aPos;
layout(location = 0) out vec2 vUV;

// 画面全体に重ねる天候表現用に、クリップ座標の範囲を 0～1 の UV に変換する。
void main()
{
    vUV = aPos * 0.5 + 0.5;
    gl_Position = vec4(aPos, 0.0, 1.0);
}
