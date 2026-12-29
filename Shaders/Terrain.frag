#version 450

layout(location = 0) in vec3 fragNormal;
layout(location = 1) in vec3 fragPos;
layout(location = 2) in float fragHeight;
layout(location = 0) out vec4 outColor;


layout(push_constant) uniform Consts{
    mat4 matrix;
    vec4 bodyPosRadius;
    vec4 sunPosE;
    vec2 corner; float size; int face;
} pc;

#include "Eclipse.glsl"

layout(set = 0, binding = 0) uniform sampler2D starMap;
layout(set = 1, binding = 0) uniform sampler2D atmoTransmittanceLUT;
layout(set = 4, binding = 0) uniform sampler2D skyIrradianceLUT;

vec2 uvFromDirection(vec3 d) {
    return vec2(0.5 + atan(d.z, d.x) / (2.0 * 3.1415926535), 0.5 - asin(d.y) / 3.1415926535);
}

mat3 rotX(float a) { float c = cos(a), s = sin(a); return mat3(1,0,0,  0,c,s,  0,-s,c); }
mat3 rotY(float a) { float c = cos(a), s = sin(a); return mat3(c,0,-s, 0,1,0,  s,0,c); }

void main(){
    vec3 renderPos = pc.bodyPosRadius.xyz + fragPos * pc.bodyPosRadius.w;

    vec3 normal = normalize(fragNormal);
    vec2 uv = uvFromDirection(normalize(fragPos));

    vec4 texCol = vec4(texture(starMap, vec2(1.0 - uv.x, uv.y)).rgb, 1.0);

    vec3 baseCol = texCol.rgb;
    
    vec3 toSun = normalize(pc.sunPosE.xyz - fragPos);

    vec3 up = normalize(fragPos);
    vec2 lutUV = vec2(dot(up, toSun) * 0.5 + 0.5, 0.5);
    
    vec3 T = texture(atmoTransmittanceLUT, lutUV).rgb;
    vec3 sky = texture(skyIrradianceLUT, lutUV).rgb;

    float t = max(dot(normal, toSun), 0.0);
    vec3 light = (T * t + sky) * pc.sunPosE.w * getEclipseShadowAmount(renderPos);
    
    outColor = vec4(baseCol / 3.1415926535 * light, 1.0);
}