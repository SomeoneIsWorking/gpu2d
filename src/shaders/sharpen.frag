#version 450
// FidelityFX Super Resolution 1 RCAS (AMD, MIT): sharpening limited by the 4 neighbours' range.

layout(set = 2, binding = 0) uniform sampler2D image;
layout(set = 3, binding = 0) uniform Sharpen {
    float amount;
};
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 outColour;

// FSR_RCAS_LIMIT: the lobe's floor, keeping the kernel's centre weight positive.
const float lobeLimit = 0.25 - 1.0 / 16.0;

void main() {
    ivec2 size = textureSize(image, 0);
    ivec2 at = clamp(ivec2(uv * vec2(size)), ivec2(0), size - ivec2(1));
    ivec2 last = size - ivec2(1);
    //    b
    //  d e f
    //    h
    vec3 b = texelFetch(image, clamp(at + ivec2(0, -1), ivec2(0), last), 0).rgb;
    vec3 d = texelFetch(image, clamp(at + ivec2(-1, 0), ivec2(0), last), 0).rgb;
    vec3 e = texelFetch(image, at, 0).rgb;
    vec3 f = texelFetch(image, clamp(at + ivec2(1, 0), ivec2(0), last), 0).rgb;
    vec3 h = texelFetch(image, clamp(at + ivec2(0, 1), ivec2(0), last), 0).rgb;

    vec3 lowest = min(min(b, d), min(f, h));
    vec3 highest = max(max(b, d), max(f, h));
    vec3 hitMin = min(lowest, e) / max(4.0 * highest, 1.0e-5);
    vec3 hitMax = (1.0 - max(highest, e)) / min(4.0 * lowest - 4.0, -1.0e-5);
    vec3 lobes = max(-hitMin, hitMax);
    float lobe = max(-lobeLimit, min(max(lobes.r, max(lobes.g, lobes.b)), 0.0)) * amount;
    vec3 sharpened = (lobe * (b + d + f + h) + e) / (4.0 * lobe + 1.0);
    outColour = vec4(sharpened, 1.0);
}
