#version 410 core
layout(location=0) in vec2 uv;
layout(location=1) in vec4 tint;
layout(location=0) out vec4 outColor;

void main()
{
    float r2 = dot(uv, uv);
    float light = exp(-18.0 * r2) + 0.09 * exp(-4.5 * r2);
    float a = tint.a * light * (1.0 - smoothstep(0.72, 1.0, r2));
    outColor = vec4(tint.rgb * a, a);
}
