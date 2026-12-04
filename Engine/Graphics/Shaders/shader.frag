#version 450
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_GOOGLE_include_directive : require

layout(location = 0) in vec3 fragColor;
layout(location = 1) in vec2 fragTexCoord;
layout(location = 2) in vec3 fragNormal;
layout(location = 3) in vec3 fragWorldPosition;

layout(set = 1, binding = 0) uniform sampler2D textures[];

#include "scene_data.glsl"
layout(set = 2, binding = 1) uniform sampler2DArrayShadow shadowMap;
// One layer per shadowed point light.
layout(set = 2, binding = 2) uniform sampler2DArrayShadow lightShadowMaps;

// The object's own shading, from its instance data (see shader.vert).
layout(location = 6) flat in vec4 tint;
layout(location = 7) flat in uvec2 fragTextureShading;
layout(location = 8) flat in float emissive;
#define textureIndex fragTextureShading.x
#define shading (fragTextureShading.y & 0xFFu)     // 0 lit, 1 unlit, 2 sky
#define receivesSunShadows ((fragTextureShading.y & 0x100u) == 0u)

layout(location = 0) out vec4 outColor;
#ifdef MOTION_VECTORS
layout(location = 4) in vec4 fragClipPosition;
layout(location = 5) in vec4 fragPreviousClipPosition;
// How far this pixel's surface moved since last frame, towards where it was, in screen UV.
layout(location = 1) out vec2 outMotion;
#endif

const uint SHADING_UNLIT = 1u;
const uint SHADING_SKY = 2u;
const uint SHADING_CUTOUT = 3u;    // lit, cut out by the texture's alpha
const uint SHADING_BEAM = 4u;      // light scattered in the air: soft-edged glow (see ObjectShading.h)
const uint SHADING_MATTE = 5u;     // lit, with no sun highlight (asphalt)

// Narkowicz's ACES fit: keeps bright sunlight from clipping to flat white.
vec3 Tonemap(vec3 color) {
    color *= scene.cameraPosition.w;
    return clamp((color * (2.51 * color + 0.03)) / (color * (2.43 * color + 0.59) + 0.14), 0.0, 1.0);
}

// Clouds: a layer of them CLOUD_HEIGHT up, drifting with the wind, as much of the sky covered as the scene says.
const float CLOUD_HEIGHT = 1400.0;
const vec2 CLOUD_WIND = vec2(0.8, 0.6);

float Hash2(vec2 p) {
    p = fract(p * vec2(0.1031, 0.1030));
    p += dot(p, p.yx + 33.33);
    return fract((p.x + p.y) * p.x);
}

float ValueNoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(Hash2(i), Hash2(i + vec2(1.0, 0.0)), f.x), mix(Hash2(i + vec2(0.0, 1.0)), Hash2(i + vec2(1.0, 1.0)), f.x), f.y);
}

// How much cloud there is over a point (in metres, on the cloud layer): 0 clear to 1 thick.
float CloudDensity(vec2 point, int octaves) {
    vec2 p = (point + CLOUD_WIND * scene.sunColor.w) / 1800.0;
    float value = 0.0, amplitude = 0.5;
    for (int i = 0; i < octaves; i++) {
        value += amplitude * ValueNoise(p);
        p = p * 2.07 + vec2(13.1, 7.7);
        amplitude *= 0.5;
    }
    float cover = scene.sunDirection.w;
    float threshold = mix(0.78, 0.28, cover);
    return smoothstep(threshold, threshold + 0.22, value);
}

vec3 SkyColor(vec3 direction) {
    float up = direction.y;
    vec3 sky = mix(scene.skyHorizon.rgb, scene.skyZenith.rgb, pow(clamp(up, 0.0, 1.0), 0.45));
    // Below the horizon the sky fades into ground haze.
    vec3 haze = mix(scene.skyHorizon.rgb, scene.groundColor.rgb, 0.5);
    sky = mix(sky, haze, clamp(-up * 6.0, 0.0, 1.0));

    // Sun disc and the glow around it.
    float sunDot = max(dot(direction, scene.sunDirection.xyz), 0.0);
    float aboveHorizon = smoothstep(-0.03, 0.02, up);
    vec3 sunGlow = scene.sunColor.rgb * (smoothstep(0.9995, 0.9998, sunDot) * 12.0 + pow(sunDot, 16.0) * 0.15) * aboveHorizon;

    // The clouds, where the view meets their layer: lit on top by the sun and the sky, greyer underneath where
    // they're thick, bright-edged round the sun, and lost in the haze toward the horizon.
    if (up > 0.01 && scene.sunDirection.w > 0.0) {
        float reach = (CLOUD_HEIGHT - scene.cameraPosition.y) / up;
        vec2 point = scene.cameraPosition.xz + direction.xz * reach;
        float density = CloudDensity(point, 5);
        if (density > 0.0) {
            // Thicker toward the sun: less light through it.
            vec3 toSun = scene.sunDirection.xyz;
            float toward = CloudDensity(point + normalize(toSun.xz + vec2(1e-4)) * 220.0, 3);
            float light = clamp(1.0 - 0.75 * toward, 0.25, 1.0);
            vec3 skyLight = mix(scene.skyHorizon.rgb, scene.skyZenith.rgb, 0.4);
            vec3 lit = scene.sunColor.rgb * 0.42 * max(toSun.y + 0.15, 0.0) + skyLight * 0.85;
            vec3 shaded = skyLight * 0.55 + scene.groundColor.rgb * 0.25;
            vec3 cloud = mix(shaded, lit, light);
            // Silver round the sun where it's thin.
            cloud += scene.sunColor.rgb * pow(sunDot, 10.0) * (1.0 - density) * 0.6;
            float fade = smoothstep(0.01, 0.12, up) * exp(-reach / 26000.0);
            sky = mix(sky, cloud, density * fade);
            sunGlow *= 1.0 - density * fade;
        }
    }
    return sky + sunGlow;
}

// How much of the view is lost in the haze over a distance: thick down in the valley, thinning with height
// (scene.skyZenith.w), so the hills and the mountain stand out against the sky.
float FogAmount(vec3 position, float distance) {
    float density = scene.fogColor.w;
    float falloff = scene.skyZenith.w;
    if (falloff <= 0.0)
        return clamp(1.0 - exp(-density * distance), 0.0, 1.0);
    float cameraY = scene.cameraPosition.y;
    float rise = position.y - cameraY;
    float k = falloff * rise;
    float along = abs(k) > 1e-3 ? (1.0 - exp(-k)) / k : 1.0;
    float optical = density * exp(-falloff * max(cameraY, -50.0)) * along * distance;
    return clamp(1.0 - exp(-optical), 0.0, 1.0);
}

// The haze's colour along a view: the sky's at the horizon, lit warm toward the sun.
vec3 FogColor(vec3 view) {
    float sunDot = max(dot(view, scene.sunDirection.xyz), 0.0);
    return scene.fogColor.rgb + scene.sunColor.rgb * pow(sunDot, 8.0) * 0.18;
}

bool Inside(vec3 position) {
    int count = int(scene.interiorAmbient.w + 0.5);
    for (int i = 0; i < count; i++)
        if (all(greaterThan(position, scene.interiorMin[i].xyz)) && all(lessThan(position, scene.interiorMax[i].xyz)))
            return true;
    return false;
}

// 3x3 taps of the hardware 2x2 comparison filter.
float SampleCascade(int cascade, vec2 uv, float depth) {
    float texel = scene.shadowParams.w;
    float lit = 0.0;
    for (int x = -1; x <= 1; x++)
        for (int y = -1; y <= 1; y++)
            lit += texture(shadowMap, vec4(uv + vec2(x, y) * texel, float(cascade), depth));
    return lit / 9.0;
}

// How much sun reaches the point: 0 shadowed to 1 lit, or -1 when no cascade covers it.
float SunShadow(vec3 position, vec3 normal, float facing) {
    for (int cascade = 0; cascade < SHADOW_CASCADES; cascade++) {
        // Look up a little off the surface, more on surfaces turned away from the sun, so a
        // surface doesn't shadow itself.
        float texelWorld = scene.cascadeTexels[cascade];
        vec3 offsetPosition = position + normal * texelWorld * (1.5 + 2.5 * (1.0 - facing));
        vec3 projected = (scene.lightViewProj[cascade] * vec4(offsetPosition, 1.0)).xyz;
        vec2 uv = projected.xy * 0.5 + 0.5;
        float margin = 2.0 * scene.shadowParams.w;
        if (all(greaterThan(uv, vec2(margin))) && all(lessThan(uv, vec2(1.0 - margin))) && projected.z > 0.0 && projected.z < 1.0) {
            float lit = SampleCascade(cascade, uv, projected.z);
            if (cascade < SHADOW_CASCADES - 1)
                return lit;
            // The last one fades out over its outer part (by distance, and toward its map's edge), so shadows thin
            // away into the distance instead of stopping on a line.
            float reach = scene.cascadeTexels.w;
            float fromCamera = length(position - scene.cameraPosition.xyz);
            vec2 edge = min(uv, 1.0 - uv);
            float fade = (1.0 - smoothstep(reach * 0.7, reach, fromCamera)) * smoothstep(margin, margin + 0.06, min(edge.x, edge.y));
            return mix(1.0, lit, fade);
        }
    }
    return -1.0;
}

// How much of a shadowed lamp's light reaches the point: 0 shadowed to 1 lit. Outside the lamp's
// shadow cone it's lit.
float LampShadow(int light, vec3 position, vec3 normal, float distance, float facing) {
    vec4 shadow = scene.lightShadow[light];
    int layer = int(shadow.x + 0.5);
    if (shadow.x < 0.0)
        return 1.0;

    // A shadow texel covers more surface the further it is from the lamp, so the offset off the
    // surface grows with distance (and on surfaces turned away from the light).
    float texelWorld = shadow.y * distance;
    vec3 offsetPosition = position + normal * texelWorld * (1.5 + 2.5 * (1.0 - facing));
    vec4 clip = scene.lightShadowViewProj[layer] * vec4(offsetPosition, 1.0);
    if (clip.w <= 0.0)
        return 1.0;
    vec3 projected = clip.xyz / clip.w;
    vec2 uv = projected.xy * 0.5 + 0.5;
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0))) || projected.z <= 0.0 || projected.z >= 1.0)
        return 1.0;

    float texel = shadow.z;
    float lit = 0.0;
    for (int x = -1; x <= 1; x++)
        for (int y = -1; y <= 1; y++)
            lit += texture(lightShadowMaps, vec4(uv + vec2(x, y) * texel, float(layer), projected.z));
    return lit / 9.0;
}

bool CelShading() {
    return scene.renderParams.w > 0.5;
}

// A step from 0 to 1 at `edge`, just wide enough (a pixel or so) not to alias.
float CelStep(float edge, float value) {
    float width = max(fwidth(value), 0.004);
    return smoothstep(edge - width, edge + width, value);
}

// Light in two flat tones, as a painted cel: shade or lit, split hard where a face turns only a little toward it.
float CelBands(float light) {
    return CelStep(0.1, light);
}

// Lamps, with a smooth cut-off at their range. Shadowed ones keep a little of their light in
// shadow, standing in for what bounces off the walls and floor.
vec3 PointLights(vec3 position, vec3 normal, bool inside) {
    vec3 total = vec3(0.0);
    for (int i = 0; i < scene.lightCount.x; i++) {
        vec4 positionRange = scene.lightPositionRange[i];
        vec4 colorZone = scene.lightColorZone[i];
        int zone = int(colorZone.w + 0.5);
        if ((zone == 1 && !inside) || (zone == 2 && inside))
            continue;

        vec3 toLight = positionRange.xyz - position;
        float distance = length(toLight);
        if (distance >= positionRange.w)
            continue;
        float ratio = distance / positionRange.w;
        float window = clamp(1.0 - ratio * ratio * ratio * ratio, 0.0, 1.0);
        float attenuation = window * window / (1.0 + distance * distance);
        float facing = max(dot(normal, toLight / max(distance, 1e-4)), 0.0);
        float shadow = LampShadow(i, position, normal, distance, facing);
        if (CelShading()) {
            // Facing and shadow in hard steps; the fall-off with distance stays smooth, so a room isn't ringed.
            shadow = CelStep(0.5, shadow);
            facing = CelBands(facing);
        }
        total += colorZone.rgb * attenuation * (facing * 0.85 + 0.15) * mix(0.06, 1.0, shadow);
    }
    return total;
}

vec4 Shade() {
    if (shading == SHADING_SKY) {
        vec3 direction = normalize(fragWorldPosition - scene.cameraPosition.xyz);
        return vec4(Tonemap(SkyColor(direction)), 1.0);
    }

    if (shading == SHADING_BEAM) {
        // Thickest where the vertex colour's red says, gone where its surface is seen edge-on (the cone's silhouette)
        // and right in front of the camera, and thinned by the fog like anything else that far off.
        vec3 toCamera = scene.cameraPosition.xyz - fragWorldPosition;
        float cameraDistance = length(toCamera);
        float facing = abs(dot(normalize(fragNormal), toCamera / max(cameraDistance, 1e-4)));
        float fog = FogAmount(fragWorldPosition, cameraDistance);
        float amount = tint.a * fragColor.r * facing * facing * smoothstep(0.4, 2.0, cameraDistance) * (1.0 - fog);
        return vec4(Tonemap(tint.rgb * max(emissive, 1.0)), clamp(amount, 0.0, 1.0));
    }

    // A tint whose alpha is over 1 (2) paints over the model's own colours: their brightness kept, the tint's colour taken.
    bool paintOver = tint.a > 1.5;
    vec3 albedo = (paintOver ? vec3(dot(fragColor, vec3(0.299, 0.587, 0.114))) * 1.6 : fragColor) * tint.rgb;
    // With DLSS the scene renders smaller, so textures are biased to the mip the window would use.
    if (textureIndex != 0) {
        vec4 texel = texture(textures[nonuniformEXT(textureIndex) - 1], fragTexCoord, scene.renderParams.z);
        // (Painted over, the texture's colour goes too, its light and dark kept: leaves take any colour.)
        vec3 detail = texel.rgb;
        // With cel shading the texture's grain is toned down halfway to its average colour (its smallest mip; not cut-out leaves, whose clear texels would pale it), so
        // surfaces read as flat painted colour, as in a comic.
        if (CelShading() && shading != SHADING_CUTOUT)
            detail = mix(textureLod(textures[nonuniformEXT(textureIndex) - 1], fragTexCoord, 16.0).rgb, detail, 0.5);
        albedo *= paintOver ? vec3(dot(detail, vec3(0.299, 0.587, 0.114))) * 1.6 : detail;
        // Cut out where the texture's clear, speckled where it's partly covered.
        if (shading == SHADING_CUTOUT) {
            float dither = fract(sin(dot(floor(gl_FragCoord.xy), vec2(12.9898, 78.233))) * 43758.5453);
            if (texel.a <= dither * 0.98 + 0.01)
                discard;
        }
    }

    if (shading == SHADING_UNLIT)
        return vec4(Tonemap(albedo * max(emissive, 1.0)), min(tint.a, 1.0));

    vec3 normal = normalize(fragNormal);
    if (!gl_FrontFacing)
        normal = -normal;   // the back of a two-sided pane
    vec3 position = fragWorldPosition;
    // (Something the sun's shadow map doesn't fall on is an outside surface, such as a building's siding, even where
    // the edge of an interior's zone reaches into it: inside, nothing but the shadow map would let the sun on it.)
    bool inside = receivesSunShadows && Inside(position);

    // Sun, through the shadow map. Without shadows the roof can't block it, so indoors gets none.
    vec3 sunDirection = scene.sunDirection.xyz;
    float sunFacing = dot(normal, sunDirection);
    float shadow = inside ? 0.0 : 1.0;
    if (scene.shadowParams.z > 0.5 && receivesSunShadows) {
        // The shadows may be cast from somewhere other than where the sun is now (they can stay put all day): the way
        // they're cast is the shadow maps' depth axis. A face turned away from that is in its own shadow.
        vec3 shadowLight = -normalize(vec3(scene.lightViewProj[0][0][2], scene.lightViewProj[0][1][2], scene.lightViewProj[0][2][2]));
        float shadowFacing = dot(normal, shadowLight);
        float sampled = SunShadow(position, normal, clamp(shadowFacing, 0.0, 1.0));
        if (sampled >= 0.0)
            shadow = shadowFacing > 0.0 ? sampled : 0.0;
    }
    bool cel = CelShading();
    // Cel colours are bolder: pushed an eighth further from their grey.
    if (cel)
        albedo = max(mix(vec3(dot(albedo, vec3(0.2126, 0.7152, 0.0722))), albedo, 1.12), 0.0);
    vec3 toCamera = scene.cameraPosition.xyz - position;
    float cameraDistance = length(toCamera);
    vec3 view = toCamera / max(cameraDistance, 1e-4);

    vec3 sun;
    if (cel) {
        // Hard-edged shadows, and the sun in flat bands across a face.
        shadow = CelStep(0.5, shadow);
        shadow = CelBands(max(sunFacing, 0.0) * shadow);
        // (A face fully in the sun gets about what a face half turned to it would, shaded smoothly: so the bands don't
        // wash everything facing the sun out to white.)
        sun = scene.sunColor.rgb * shadow * 0.62;
    }
    else
        sun = scene.sunColor.rgb * max(sunFacing, 0.0) * shadow;

    vec3 ambient;
    if (inside)
        ambient = scene.interiorAmbient.rgb * (0.8 + 0.2 * normal.y);
    else if (cel) {
        // One flat sky light, a little lighter on faces turned up; the shade a cool blue, as in a painted cel.
        vec3 skyLight = mix(scene.skyHorizon.rgb, scene.skyZenith.rgb, 0.6);
        ambient = mix(scene.groundColor.rgb, skyLight, 0.7 + 0.15 * CelStep(0.0, normal.y));
        ambient *= mix(vec3(0.74, 0.84, 1.1), vec3(1.0), shadow);
    }
    else {
        // Sky light from above, bounce from the ground below; a face turned to the sun gets a little of its warmth
        // bounced back too, and one in its own shade (or the shade of something else) a little cooler.
        vec3 skyLight = mix(scene.skyHorizon.rgb, scene.skyZenith.rgb, 0.6);
        ambient = mix(scene.groundColor.rgb, skyLight, normal.y * 0.5 + 0.5);
        ambient += scene.sunColor.rgb * 0.04 * clamp(sunFacing * 0.5 + 0.5, 0.0, 1.0);
        ambient *= mix(vec3(0.92, 0.96, 1.06), vec3(1.0), shadow);
    }

    vec3 lamps = PointLights(position, normal, inside);

    // A sun highlight so metal and glass catch the light: soft, or with cel shading a crisp spot.
    vec3 halfway = normalize(sunDirection + view);
    float highlight = max(dot(normal, halfway), 0.0);
    float specular = 0.0;
    if (shading != SHADING_MATTE)
        specular = cel ? CelStep(0.988, highlight) * 0.06 * step(0.99, shadow)
                       : pow(highlight, 48.0) * 0.12 * shadow * step(0.0, sunFacing);

    vec3 lit = albedo * (ambient + sun + lamps) + scene.sunColor.rgb * specular + albedo * emissive;
    float fog = FogAmount(position, cameraDistance);
    lit = mix(lit, FogColor(-toCamera / max(cameraDistance, 1e-4)), fog);

    return vec4(Tonemap(lit), min(tint.a, 1.0));
}

void main() {
    outColor = Shade();
#ifdef MOTION_VECTORS
    // Both positions without this frame's jitter, so only real movement remains.
    vec2 current = fragClipPosition.xy / fragClipPosition.w - scene.renderParams.xy;
    vec2 previous = fragPreviousClipPosition.xy / fragPreviousClipPosition.w;
    outMotion = (previous - current) * 0.5;
#endif
}
