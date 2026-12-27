#version 450

layout(location = 0) in vec3 inPosition;

layout(location = 0) out vec3 fragNormal;
layout(location = 1) out vec3 fragPos;
layout(location = 2) out float fragHeight;

layout(push_constant) uniform Consts{
    mat4 matrix;
    vec4 bodyPosRadius;
    vec4 sunPosEmissiveE;
    vec2 corner; float size; int face;
    vec2 heightRange;
} pc;

layout(set = 3, binding = 0) uniform sampler2D heightMap;

const vec3 N[6] = {vec3(0, 1, 0), vec3(0, -1, 0), vec3(1, 0, 0), vec3(-1, 0, 0), vec3(0, 0, 1), vec3(0, 0, -1)};
const vec3 U[6] = {vec3(1, 0, 0), vec3(1, 0, 0), vec3(0, 0, 1), vec3(0, 0, 1), vec3(0, -1, 0), vec3(0, 1, 0)};
const vec3 V[6] = {vec3(0, 0, -1), vec3(0, 0, 1), vec3(0, -1, 0), vec3(0, 1, 0), vec3(1, 0, 0), vec3(1, 0, 0)};

vec2 uvFromDirection(vec3 d) {
    return vec2(0.5 + atan(d.z, d.x) / (2.0 * 3.1415926535), 0.5 - asin(d.y) / 3.1415926535);
}

vec4 bsplineWeights(float t){
    float t2 = t * t, t3 = t2 * t;
    return vec4(
(1.0 - 3.0 * t + 3.0 * t2 - t3) / 6.0,
(4.0 - 6.0 * t2 + 3.0 * t3) / 6.0,
(1.0 + 3.0 * t + 3.0 * t2 - 3.0 * t3) / 6.0,
    t3 / 6.0);
}

float sampleHeightBiCubic(vec2 uv){
    ivec2 size = textureSize(heightMap, 0);
    vec2 p = uv * vec2(size) - 0.5;
    ivec2 base = ivec2(floor(p));
    vec2 f = p - floor(p);
    vec4 wx = bsplineWeights(f.x);
    vec4 wy = bsplineWeights(f.y);
    
    float h = 0.0;
    for (int j = 0; j < 4; j++){
        int y = clamp(base.y - 1 + j, 0, size.y - 1);
        float row = 0.0;
        for(int i = 0; i < 4; i++){
            int x = (base.x - 1 + i + size.x) % size.x;
            row += wx[i] * texelFetch(heightMap, ivec2(x, y), 0).r;
        }
        h += wy[j] * row;
    }    
    return h;
}

float sampleHeight(vec3 dir){
    vec2 uv = uvFromDirection(dir);
    float pixel = sampleHeightBiCubic(vec2(1.0 - uv.x, uv.y));
    return mix(pc.heightRange.x, pc.heightRange.y, pixel);
}

void main(){
    vec2 faceUV = pc.corner + inPosition.xz * pc.size;
    vec3 cubePos = N[pc.face] + faceUV.x * U[pc.face] + faceUV.y * V[pc.face];
    vec3 unitSpherePos = normalize(cubePos);

    float stepUV = max(pc.size / 32.0, 3.1415926535 / float(textureSize(heightMap, 0).x));
    
    vec2 faceUVOffsetU = faceUV + vec2(stepUV, 0.0);
    vec2 faceUVOffsetV = faceUV + vec2(0.0, stepUV);

    vec3 cubePosOffsetU = N[pc.face] + faceUVOffsetU.x * U[pc.face] + faceUVOffsetU.y * V[pc.face];
    vec3 cubePosOffsetV = N[pc.face] + faceUVOffsetV.x * U[pc.face] + faceUVOffsetV.y * V[pc.face];

    vec3 unitSpherePosOffsetU = normalize(cubePosOffsetU);
    vec3 unitSpherePosOffsetV = normalize(cubePosOffsetV);

    float height = sampleHeight(unitSpherePos);

    float heightOffsetU = sampleHeight(unitSpherePosOffsetU);
    float heightOffsetV = sampleHeight(unitSpherePosOffsetV);

    vec3 adjustedPos = unitSpherePos + height * unitSpherePos / pc.bodyPosRadius.w;
    vec3 adjustedPosOffsetU = unitSpherePosOffsetU + heightOffsetU * unitSpherePosOffsetU / pc.bodyPosRadius.w;
    vec3 adjustedPosOffsetV = unitSpherePosOffsetV + heightOffsetV * unitSpherePosOffsetV / pc.bodyPosRadius.w;

    vec3 normal = cross(adjustedPosOffsetU - adjustedPos, adjustedPosOffsetV - adjustedPos);
    
    gl_Position = pc.matrix * (vec4(adjustedPos, 1.0));
    fragNormal = normal;
    fragPos = adjustedPos;
    fragHeight = height;
}