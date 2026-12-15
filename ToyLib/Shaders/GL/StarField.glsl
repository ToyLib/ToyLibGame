// Sample a thin spherical shell in a 3D grid, without poles or mirrored hemispheres.
vec3 starLayer(vec3 dir, float scale, float density)
{
    vec3 p = dir * scale;
    vec3 cell = floor(p);
    float seed = hash13(cell);
    float pixel = max(length(dFdx(p)), length(dFdy(p)));
    if (seed >= density) return vec3(0.0);

    vec3 center = cell + 0.28 + 0.44 * vec3(hash13(cell + 13.0),
        hash13(cell + 37.0), hash13(cell + 71.0));
    float shell = abs(length(center) - scale);
    float power = hash13(cell + 101.0);
    float radius = mix(0.045, 0.14, power * power);
    float width = max(radius, min(pixel * 0.75, 0.2));
    float dist = length(p - normalize(center) * scale);
    float light = (1.0 - smoothstep(0.0, width, dist)) * radius / width;
    light *= (1.0 - smoothstep(0.09, 0.18, shell)) * (0.4 + power);
    return mix(vec3(0.64, 0.8, 1.0), vec3(1.0, 0.87, 0.7), hash13(cell + 49.0)) * light;
}

vec3 starField(vec3 dir, float density)
{
    return starLayer(dir, 48.0, density * 0.28) + 0.7 * starLayer(dir, 104.0, density * 0.46);
}

vec3 galaxy(vec3 dir, float drift)
{
    float latitude = abs(dot(dir, normalize(vec3(0.5, -0.2, 0.0))));
    float band = 1.0 - smoothstep(0.2, 0.5, latitude);
    float dust = fbm3(dir * 4.0 + vec3(0.0, drift, 0.0));
    return mix(vec3(0.75, 0.8, 1.0), vec3(1.0, 0.8, 0.9), dust * 0.3) * band * dust;
}

vec3 spaceSky(vec3 dir, float angle, vec3 params)
{
    float c = cos(angle), s = sin(angle);
    dir.xz = mat2(c, s, -s, c) * dir.xz;
    vec3 color = vec3(0.003, 0.005, 0.018) + starField(dir, params.x) * params.y;
    if (params.z > 0.0)
    {
        float dust = fbm3(dir * 3.0 + 7.0);
        float wisps = fbm3(dir * 12.0 + dust * 3.0);
        vec3 tint = mix(vec3(0.08, 0.32, 0.8), vec3(0.72, 0.14, 0.48),
                        smoothstep(0.3, 0.7, dust));
        color += params.z * galaxy(dir, 0.0) * (0.16 + tint * smoothstep(0.27, 0.75, wisps));
    }
    return color;
}
