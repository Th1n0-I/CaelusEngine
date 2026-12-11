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
} pc;

const vec3 N[6] = {vec3(0, 1, 0), vec3(0, -1, 0), vec3(1, 0, 0), vec3(-1, 0, 0), vec3(0, 0, 1), vec3(0, 0, -1)};
const vec3 U[6] = {vec3(1, 0, 0), vec3(1, 0, 0), vec3(0, 0, 1), vec3(0, 0, 1), vec3(0, -1, 0), vec3(0, 1, 0)};
const vec3 V[6] = {vec3(0, 0, -1), vec3(0, 0, 1), vec3(0, -1, 0), vec3(0, 1, 0), vec3(1, 0, 0), vec3(1, 0, 0)};

vec3 hash33(vec3 p3) {
    p3 = fract(p3 * vec3(.1031, .1030, .0973));
    p3 += dot(p3, p3.yxz + 33.33);
    return fract((p3.xxy + p3.yxx) * p3.zyx);
}

vec3 randomUnitVector(vec3 point){
    return normalize(hash33(point) * 2 - 1);
}

float lerp(float a, float b, float t){
    return a + smoothstep(0, 1, t) * (b - a);
}

float perlin3D(vec3 point, float frequency){

    vec3 modifiedPoint = point * frequency;
    vec3 cellPos = mod(modifiedPoint, 1);
    vec3 cellIndx = modifiedPoint - cellPos;

    vec3 cp0 = vec3(0, 0, 0);
    vec3 cp1 = vec3(1, 0, 0);
    vec3 cp2 = vec3(0, 1, 0);
    vec3 cp3 = vec3(1, 1, 0);
    vec3 cp4 = vec3(0, 0, 1);
    vec3 cp5 = vec3(1, 0, 1);
    vec3 cp6 = vec3(0, 1, 1);
    vec3 cp7 = vec3(1, 1, 1);


    vec3 c0 = randomUnitVector(cp0 + cellIndx);
    vec3 c1 = randomUnitVector(cp1 + cellIndx);
    vec3 c2 = randomUnitVector(cp2 + cellIndx);
    vec3 c3 = randomUnitVector(cp3 + cellIndx);
    vec3 c4 = randomUnitVector(cp4 + cellIndx);
    vec3 c5 = randomUnitVector(cp5 + cellIndx);
    vec3 c6 = randomUnitVector(cp6 + cellIndx);
    vec3 c7 = randomUnitVector(cp7 + cellIndx);

    float d0 = dot(c0, cellPos - cp0);
    float d1 = dot(c1, cellPos - cp1);
    float d2 = dot(c2, cellPos - cp2);
    float d3 = dot(c3, cellPos - cp3);
    float d4 = dot(c4, cellPos - cp4);
    float d5 = dot(c5, cellPos - cp5);
    float d6 = dot(c6, cellPos - cp6);
    float d7 = dot(c7, cellPos - cp7);

    float x0 = lerp(d0, d1, cellPos.x);
    float x1 = lerp(d2, d3, cellPos.x);
    float x2 = lerp(d4, d5, cellPos.x);
    float x3 = lerp(d6, d7, cellPos.x);

    float y0 = lerp(x0, x1, cellPos.y);
    float y1 = lerp(x2, x3, cellPos.y);

    float z0 = lerp(y0, y1, cellPos.z);

    return z0;
}

float perlinOctaves(vec3 position, float frequency, int octaves){
    float result = 0;
    float weight = 0;
    for(int i = 0; i < octaves; i++){
        result += perlin3D(position, frequency * pow(2, i)) * (1 / pow(2, i));
        weight += 1 / pow(2, i);
    }
    return result / weight;
}

void main(){
    vec2 faceUV = pc.corner + inPosition.xz * pc.size;
    vec3 cubePos = N[pc.face] + faceUV.x * U[pc.face] + faceUV.y * V[pc.face];
    vec3 unitSpherePos = normalize(cubePos);

    vec2 faceUVOffsetU = pc.corner + vec2(inPosition.x + 1.0 / 32.0, inPosition.z) * pc.size;
    vec2 faceUVOffsetV = pc.corner + vec2(inPosition.x, inPosition.z + 1.0 / 32.0) * pc.size;

    vec3 cubePosOffsetU = N[pc.face] + faceUVOffsetU.x * U[pc.face] + faceUVOffsetU.y * V[pc.face];
    vec3 cubePosOffsetV = N[pc.face] + faceUVOffsetV.x * U[pc.face] + faceUVOffsetV.y * V[pc.face];

    vec3 unitSpherePosOffsetU = normalize(cubePosOffsetU);
    vec3 unitSpherePosOffsetV = normalize(cubePosOffsetV);

    float terrainFreq = 0.5;
    int terrainOct = 10;
    float terrainHeight = 50000;

    float height = max(perlinOctaves(unitSpherePos, terrainFreq, terrainOct) * terrainHeight, 0);

    float heightOffsetU = max(perlinOctaves(unitSpherePosOffsetU, terrainFreq, terrainOct) * terrainHeight, 0);
    float heightOffsetV = max(perlinOctaves(unitSpherePosOffsetV, terrainFreq, terrainOct) * terrainHeight, 0);

    vec3 adjustedPos = unitSpherePos + height * unitSpherePos / pc.bodyPosRadius.w;
    vec3 adjustedPosOffsetU = unitSpherePosOffsetU + heightOffsetU * unitSpherePosOffsetU / pc.bodyPosRadius.w;
    vec3 adjustedPosOffsetV = unitSpherePosOffsetV + heightOffsetV * unitSpherePosOffsetV / pc.bodyPosRadius.w;

    vec3 normal = cross(adjustedPosOffsetU - adjustedPos, adjustedPosOffsetV - adjustedPos);

    gl_Position = pc.matrix * (vec4(adjustedPos, 1.0));
    fragNormal = normal;
    fragPos = adjustedPos;
    fragHeight = height;
}