#version 460

layout(location = 0) in vec2 aPos;
layout(location = 0) out vec2 vUV;

// 全画面フェード用の頂点はクリップ座標で受け取り、カメラの変換を通さない。
void main()
{
    vUV = aPos * 0.5 + 0.5;
    gl_Position = vec4(aPos, 0.0, 1.0);
}
