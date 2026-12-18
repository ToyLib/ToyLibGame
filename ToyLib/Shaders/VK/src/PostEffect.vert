#version 460

layout(location = 0) in vec2 aPos;
layout(location = 0) out vec2 vTex;

// 全画面のクリップ座標を、ポスト処理の入力画像を参照する UV に変換する。
void main()
{
    gl_Position = vec4(aPos, 0.0, 1.0);
    vTex = aPos * 0.5 + 0.5;
}
