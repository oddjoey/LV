#version 450
#extension GL_GOOGLE_include_directive : require

#include "scene_data.glsl"

layout(location = 0) in vec3 fragInk;
layout(location = 1) in vec3 fragWorldPosition;

layout(location = 0) out vec4 outColor;

// As in shader.frag: the haze over a distance, thick in the valley and thinning with height.
float FogAmount(vec3 position, float distance) {
    float density = scene.fogColor.w;
    float falloff = scene.skyZenith.w;
    if (falloff <= 0.0)
        return clamp(1.0 - exp(-density * distance), 0.0, 1.0);
    float cameraY = scene.cameraPosition.y;
    float k = falloff * (position.y - cameraY);
    float along = abs(k) > 1e-3 ? (1.0 - exp(-k)) / k : 1.0;
    float optical = density * exp(-falloff * max(cameraY, -50.0)) * along * distance;
    return clamp(1.0 - exp(-optical), 0.0, 1.0);
}

vec3 Tonemap(vec3 color) {
    color *= scene.cameraPosition.w;
    return clamp((color * (2.51 * color + 0.03)) / (color * (2.43 * color + 0.59) + 0.14), 0.0, 1.0);
}

void main() {
    float distance = length(fragWorldPosition - scene.cameraPosition.xyz);
    vec3 color = mix(fragInk, scene.fogColor.rgb, FogAmount(fragWorldPosition, distance));
    outColor = vec4(Tonemap(color), 1.0);
}
