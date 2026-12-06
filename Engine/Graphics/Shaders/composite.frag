#version 450

// Puts the finished scene on the swap chain: DLSS's upscaled frame, or the scene drawn off screen for
// motion blur. It is already tone mapped; the sRGB swap chain does the encoding.
//
// Motion blur: each pixel is smeared along the way it moved across the screen since last frame (the
// scene's motion vectors), as a camera's shutter, open for a moment, would smear it. What moves with the
// camera (the car you're sitting in) doesn't move on screen, so it stays sharp while the road goes past.
layout(set = 0, binding = 0) uniform sampler2D sceneColor;
layout(set = 0, binding = 1) uniform sampler2D sceneMotion;	// screen UV from here to where it was last frame

layout(push_constant) uniform Blur {
    // x: how much of each frame's movement is smeared (0: none, no blur at all), y: the longest smear, in
    // screen UV
    vec4 params;
} blur;

layout(location = 0) in vec2 fragUV;
layout(location = 0) out vec4 outColor;

const int TAPS = 12;

// Interleaved gradient noise: where along the smear the taps start, different from pixel to pixel, so
// the taps' spacing shows as fine grain instead of steps.
float Noise(vec2 pixel) {
    return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
}

void main() {
    vec3 color = texture(sceneColor, fragUV).rgb;
    if (blur.params.x <= 0.0) {
        outColor = vec4(color, 1.0);
        return;
    }

    vec2 motion = texture(sceneMotion, fragUV).xy;
    vec2 smear = motion * blur.params.x;
    float smearLength = length(smear);
    if (smearLength > blur.params.y)
        smear *= blur.params.y / smearLength;
    // Under half a pixel: nothing to see.
    vec2 smearPixels = smear * vec2(textureSize(sceneColor, 0));
    if (dot(smearPixels, smearPixels) < 0.25) {
        outColor = vec4(color, 1.0);
        return;
    }

    float motionLength = length(motion);
    vec3 sum = color;
    float weight = 1.0;
    float start = Noise(gl_FragCoord.xy);
    for (int i = 0; i < TAPS; i++) {
        vec2 uv = fragUV + smear * ((float(i) + start) / float(TAPS) - 0.5);
        // A tap on something moving much less across the screen than this pixel is (the car's pillars and
        // dash, from the seat) is in front of it: it isn't smeared into the world going past behind it.
        float tapMotion = length(texture(sceneMotion, uv).xy);
        float w = smoothstep(0.2, 0.6, tapMotion / motionLength);
        sum += texture(sceneColor, uv).rgb * w;
        weight += w;
    }
    outColor = vec4(sum / weight, 1.0);
}
