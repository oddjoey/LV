#version 450
#extension GL_GOOGLE_include_directive : require

#include "instance_data.glsl"
#include "scene_data.glsl"

// Cel shading's outlines: the object again, pushed out along its outline normals (the normals at each point averaged,
// so hard edges don't split open) by about the same number of pixels at any distance. Its front faces are culled, so
// what's left shows only round its silhouette. They thin away into the distance.
layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inColor;
layout(location = 2) in vec4 inOutlineNormal;   // four signed bytes, the fourth unused

layout(location = 0) out vec3 fragInk;
layout(location = 1) out vec3 fragWorldPosition;

// How wide, as a share of the screen's height: bold comic-book ink, about 3 pixels at 1080p.
const float OUTLINE_WIDTH = 0.0029;
// Where they start to thin, and where they're gone.
const float OUTLINE_FADE_START = 70.0;
const float OUTLINE_FADE_END = 150.0;

void main() {
    InstanceData object = instances[slots[gl_InstanceIndex]];
    vec4 worldPosition = object.model * vec4(inPosition, 1.0);
    float distance = length(worldPosition.xyz - scene.cameraPosition.xyz);
    float fade = 1.0 - smoothstep(OUTLINE_FADE_START, OUTLINE_FADE_END, distance);
    if (fade <= 0.0) {
        gl_Position = vec4(0.0, 0.0, 2.0, 1.0);   // past the far plane: clipped
        return;
    }
    // |proj[1][1]| is 1 / tan(half the field of view) (negative with Vulkan's flipped Y): a metre at this distance is that
    // share of the screen's height, over 2.
    float perMetre = abs(scene.proj[1][1]) * 0.5 / max(distance, 0.05);
    vec3 normal = normalize(mat3(object.model) * inOutlineNormal.xyz);
    worldPosition.xyz += normal * (OUTLINE_WIDTH * fade / perMetre);
    // And a little further from the camera: where it nearly touches another surface (a roof's underside against the
    // top of a wall) that surface wins rather than the two flickering through each other. Round the silhouette there's
    // nothing that close behind, so the outline still shows.
    vec3 away = normalize(worldPosition.xyz - scene.cameraPosition.xyz);
    worldPosition.xyz += away * (0.02 + distance * 0.002);

    gl_Position = scene.proj * scene.view * worldPosition;
    if ((object.flags & INSTANCE_IN_FRONT) != 0u)
        gl_Position.z *= 0.01;
    // The ink: the object's own colour, nearly black, and darker still as the daylight goes. It isn't lit, so a fixed
    // shade would glow against everything round it at night: it follows the outdoor light (the sky's, and some of the
    // sun's or moon's), never brighter than it is by day.
    vec3 skyLight = mix(scene.groundColor.rgb, mix(scene.skyHorizon.rgb, scene.skyZenith.rgb, 0.6), 0.7);
    float light = dot(skyLight + scene.sunColor.rgb * 0.3, vec3(0.2126, 0.7152, 0.0722));
    fragInk = inColor * object.tint.rgb * min(0.05, light * 0.11);
    fragWorldPosition = worldPosition.xyz;
}
