#version 450

layout(location = 0) in vec3 inPosition;

layout(location = 0) out vec3 fragNormal;
layout(location = 1) out vec3 fragPos;

layout(push_constant) uniform Consts{
    mat4 matrix;
    vec4 bodyPosRadius;
    vec4 sunPosEmissiveE;
    vec2 corner; float size; int face;
} pc;

const vec3 N[6] = {vec3(0, 1, 0), vec3(0, -1, 0), vec3(1, 0, 0), vec3(-1, 0, 0), vec3(0, 0, 1), vec3(0, 0, -1)};
const vec3 U[6] = {vec3(1, 0, 0), vec3(1, 0, 0), vec3(0, 0, 1), vec3(0, 0, 1), vec3(0, -1, 0), vec3(0, 1, 0)};
const vec3 V[6] = {vec3(0, 0, -1), vec3(0, 0, 1), vec3(0, -1, 0), vec3(0, 1, 0), vec3(1, 0, 0), vec3(1, 0, 0)};

void main(){
    vec2 faceUV = pc.corner + inPosition.xz * pc.size;
    vec3 cubePos = N[pc.face] + faceUV.x * U[pc.face] + faceUV.y * V[pc.face];
    vec3 nInPos = normalize(cubePos);
    gl_Position = pc.matrix * vec4(nInPos, 1.0);
    fragNormal = nInPos;
    fragPos = pc.bodyPosRadius.xyz + pc.bodyPosRadius.w * nInPos;
}