#version 450

layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 outColor;

layout(push_constant) uniform Consts{
    float exposure;
} pc;

layout(set = 0, binding = 0) uniform sampler2D hdrTex;

float IGN(vec2 uv){
    return mod(52.9829189 * mod(0.06711056 * uv.x + 0.00583715 * uv.y, 1), 1);
}

vec3 linearToSrgb(vec3 linearRGB) {
    bvec3 cutoff = lessThanEqual(linearRGB, vec3(0.0031308));
    vec3 higher = vec3(1.055) * pow(linearRGB, vec3(1.0 / 2.4)) - vec3(0.055);
    vec3 lower = linearRGB * vec3(12.92);
    return mix(higher, lower, cutoff);
}

vec3 srgbToLinear(vec3 srgb) {
    bvec3 cutoff = lessThanEqual(srgb, vec3(0.04045));
    vec3 higher = pow((srgb + vec3(0.055)) / vec3(1.055), vec3(2.4));
    vec3 lower = srgb / vec3(12.92);
    return mix(higher, lower, cutoff);
}

vec3 aces(vec3 x){
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec4 col = textureLod(hdrTex, uv, 0);
    col.rgb = aces(col.rgb);
    
    vec3 colrSRGB = linearToSrgb(col.rgb);
    colrSRGB.rgb += (IGN(gl_FragCoord.xy) - 0.5) / 255;
    col.rgb = srgbToLinear(colrSRGB);
    
    outColor = vec4(col.rgb, 1.0);
}
