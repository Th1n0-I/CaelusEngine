#version 450

layout(location = 0) in vec2 uv;
layout(location = 0, index = 0) out vec4 outColor;
layout(location = 0, index = 1) out vec4 outAlpha;

layout(push_constant) uniform Consts{
    vec3 BodyPosition; float FOV;
    vec3 SunPos; float E;
    vec2 res; vec2 camera;
    vec3 cameraUp; int indx;
} pc;

#include "Eclipse.glsl"

struct singleAtmoParams{
    vec3 Rayleigh; float Radius;
    vec3 MieBeta; float ozoneHalfWidth;
    vec3 mieAbsorption; float mieScaleHeight;
    vec3 ozoneAbsorption; float ozoneAlt;
    vec3 mieG; float atmosphereHeight;
    float scaleHeight;
    float padding0;
    float padding1;
    float padding2;
};

layout(set = 3, binding = 0) uniform Atmo{
    singleAtmoParams atmos[8];
} atmo;

layout(set = 0, binding = 0) uniform sampler2D sunRayLUT;
layout(set = 1, binding = 0) uniform sampler2D multiscatterLUT;
layout(set = 4, binding = 0) uniform sampler2D depthTex;

mat3 rotX(float a) { float c = cos(a), s = sin(a); return mat3(1,0,0,  0,c,s,  0,-s,c); }
mat3 rotY(float a) { float c = cos(a), s = sin(a); return mat3(c,0,-s, 0,1,0,  s,0,c); }



vec3 getRayDirection(out float rayLength){
    vec3 rayDir;
    vec2 ndc = (uv - 0.5) * 2.0;
    
    float f = tan(pc.FOV * 0.5f);
    float aspect = pc.res.x / pc.res.y;
    
    float deltaY = f * -ndc.y;
    float deltaX = f * aspect * ndc.x;
    
    vec3 newPos = vec3(deltaX, deltaY, -1.0);

    rayLength = length(newPos);

    newPos = normalize(newPos);
    
    mat3 mat = rotY(pc.camera.y) * rotX(-pc.camera.x);
    
    vec3 east = normalize(cross(vec3(0, 1, 0), pc.cameraUp));
    vec3 north = cross(pc.cameraUp, east);
    
    mat3 localToWorld = mat3(east, pc.cameraUp, -north);
    
    rayDir = localToWorld * (mat * newPos);
    
    return rayDir;
}

vec2 raySphereIntersect(vec3 rayDir, vec3 rayStart, float sphereRadius){
    vec3 sphereCenter = pc.BodyPosition;
    rayDir = normalize(rayDir);
    vec3 f = rayStart - sphereCenter;

    float distToClosest = -dot(f, rayDir);
    vec3 centerToClosest = f + rayDir * distToClosest;
    float missDistSqr = dot(centerToClosest, centerToClosest);
    float halfChord2 = sphereRadius * sphereRadius - missDistSqr;

    if(halfChord2 <= 0) return vec2(0, 0);

    float halfChord = sqrt(halfChord2);

    float t1 = distToClosest - halfChord;
    float t2 = distToClosest + halfChord;
    return vec2(min(t1, t2), max(t1, t2));
}

vec2 getDoubleSphereIntersect(vec2 big, float depth){
    if(big == vec2(0, 0)) return vec2(0, 0);
    float start = max(big.x, 0);
    float end = 0;
    if(depth == -1) end = big.y;
    else end = min(big.y, depth);
    if (end <= start) return vec2(0, 0);
    return vec2(start, end);
}

vec3 densityAtPoint(vec3 point){
    singleAtmoParams currentAtmo = atmo.atmos[pc.indx];

    float heightAboveSurface = distance(point, pc.BodyPosition) - currentAtmo.Radius;
    float height01 = heightAboveSurface / currentAtmo.scaleHeight;
    float mieHeight01 = heightAboveSurface / currentAtmo.mieScaleHeight;
    float localDensity = exp(-height01);
    float mieLocalDensity = exp(-mieHeight01);
    float ozoneLocalDensity = 0;
    if (currentAtmo.ozoneHalfWidth != 0) ozoneLocalDensity = max(0, 1 - abs(heightAboveSurface - currentAtmo.ozoneAlt) / currentAtmo.ozoneHalfWidth);
    return vec3(localDensity, mieLocalDensity, ozoneLocalDensity);
}

float phaseRayleigh(float cosTheta){
    return 3.0 / (16.0 * 3.1415926535) * (1.0 + cosTheta * cosTheta);
}

vec3 henyeyGreenstein(float cosTheta, vec3 g){
    float x = (1.0 / (4.0 * 3.1415926535)) * ((1 - g.x * g.x) / pow(1.0 + g.x * g.x - 2.0 * g.x * cosTheta, 1.5));
    float y = (1.0 / (4.0 * 3.1415926535)) * ((1 - g.y * g.y) / pow(1.0 + g.y * g.y - 2.0 * g.y * cosTheta, 1.5));
    float z = (1.0 / (4.0 * 3.1415926535)) * ((1 - g.z * g.z) / pow(1.0 + g.z * g.z - 2.0 * g.z * cosTheta, 1.5));
    return vec3(x, y, z);
}

float avg(vec3 v){
    return (v.x + v.y + v.z) / 3;
}

float IGN(vec2 uv){
    return mod(52.9829189 * mod(0.06711056 * uv.x + 0.00583715 * uv.y, 1), 1);
}

void main(){
    singleAtmoParams currentAtmo = atmo.atmos[pc.indx];

    float forwardDistance = 0.1 / textureLod(depthTex, uv, 0).x;

    float depth = 0;

    outColor = vec4(0, 0, 0, 1);
    outAlpha = vec4(1, 1, 1, 0);
    vec3 mieExtinction = currentAtmo.MieBeta + currentAtmo.mieAbsorption;
    
    //-Setup-//
    float rayMagnitute;
    vec3 raydir = getRayDirection(rayMagnitute);

    if(isnan(forwardDistance) || isinf(forwardDistance)){
        depth = -1;
    } else{
        depth = forwardDistance * rayMagnitute;
    }
    
    vec2 ground = raySphereIntersect(raydir, vec3(0, 0, 0), currentAtmo.Radius);
    if (ground.x > 0.0) depth = depth < 0.0 ? ground.x : min(depth, ground.x);
    
    //if (ground.x > 0.0 && ground.x - depth < 0.1 * currentAtmo.Radius)
    //        depth = mix(depth, ground.x, smoothstep(0.08, 0.3, ground.x / currentAtmo.Radius));
    
    vec2 outerIntersect = raySphereIntersect(raydir, vec3(0, 0, 0), currentAtmo.Radius + currentAtmo.atmosphereHeight);
    vec2 Intersect = getDoubleSphereIntersect(outerIntersect, depth);
    if(Intersect == vec2(0, 0)) return;
    
    float tc = clamp(dot(pc.BodyPosition, raydir), Intersect.x, Intersect.y);
    float a = tc - Intersect.x;
    float b = Intersect.y - tc;
    
    int stepCount = 16;

    int nA = a > 0.0 ? clamp(int(ceil(stepCount * a / (a + b))), 1, stepCount - 1) : 0;
    
    float rayLength = Intersect.y - Intersect.x;
    float stepSize = (Intersect.y - Intersect.x) / stepCount;
    
    //-Fields-//
    vec3 inScatteredR = vec3(0);
    vec3 inScatteredM = vec3(0);
    vec3 inScatteredMS = vec3(0);
    vec3 viewRayOpticalDepth = vec3(0);
    
    for(int i = 0; i < stepCount; i++){
        // Position and direction to sun
        float t0, t1;
        if(i < nA){
            float u0 = float(i) / nA, u1 = float(i + 1) / nA;
            t0 = tc - a * pow(1 - u0, 2.0);
            t1 = tc - a * pow(1 - u1, 2.0);
        } else {
            float nB = float(stepCount - nA);
            float u0 = float(i - nA) / nB, u1 = float(i - (nA - 1)) / nB;
            t0 = tc + b * pow(u0, 2.0);
            t1 = tc + b * pow(u1, 2.0);
        }
        float ds = t1 - t0;
        
        vec3 pos = raydir * (0.5 * (t0 + t1));
        vec3 sunDir = normalize(pc.SunPos - pos);
        
        vec3 localDensity = densityAtPoint(pos);
        
        vec3 sigmaT = currentAtmo.Rayleigh * localDensity.x + mieExtinction * localDensity.y + currentAtmo.ozoneAbsorption * localDensity.z;
        vec3 stepLen = (1.0 - exp(-sigmaT * ds)) / max(sigmaT, vec3(1e-8));
        
        vec2 LUTuv = vec2((distance(pos, pc.BodyPosition) - currentAtmo.Radius) / currentAtmo.atmosphereHeight, dot(normalize(pos - pc.BodyPosition), sunDir) * 0.5 + 0.5);
        vec3 multiscatter = textureLod(multiscatterLUT, LUTuv, 0.0).rgb;
        
        vec3 viewTransmittance = exp(-(currentAtmo.Rayleigh * viewRayOpticalDepth.x + mieExtinction * viewRayOpticalDepth.y + currentAtmo.ozoneAbsorption * viewRayOpticalDepth.z));
        vec3 scattering = currentAtmo.Rayleigh * localDensity.x + currentAtmo.MieBeta * localDensity.y;
        
        float eclipseTerm = getEclipseShadowAmount(pos);
        
        inScatteredMS += scattering * viewTransmittance * multiscatter * stepLen * eclipseTerm;

        viewRayOpticalDepth += localDensity * ds;
        
        // Early skip on shadowed
        vec2 sunInnerIntersect = raySphereIntersect(sunDir, pos, currentAtmo.Radius);
        if(sunInnerIntersect != vec2(0,0) && sunInnerIntersect.x >= 0) continue;
        
        //LUT
        vec3 sunOD = textureLod(sunRayLUT, LUTuv, 0.0).rgb;
        
        //How much light gets absorbed.
        vec3 sunTransmittance = exp(-(currentAtmo.Rayleigh * sunOD.r + mieExtinction * sunOD.g + currentAtmo.ozoneAbsorption * sunOD.b)) * eclipseTerm;
        vec3 transmittance = viewTransmittance * sunTransmittance;
        
        inScatteredM += localDensity.y * transmittance * stepLen;
        inScatteredR += localDensity.x * transmittance * stepLen;
    }
    
    float cosTheta = dot(raydir, normalize(pc.SunPos));
    float phaseR = phaseRayleigh(cosTheta);
    vec3 phaseM = henyeyGreenstein(cosTheta, currentAtmo.mieG);
    vec3 rayleigh = inScatteredR * phaseR * currentAtmo.Rayleigh * pc.E;
    vec3 mie = inScatteredM * phaseM * currentAtmo.MieBeta * pc.E;
    vec3 multi = inScatteredMS * pc.E;

    vec3 transmittance = exp(-(currentAtmo.Rayleigh * viewRayOpticalDepth.x + mieExtinction * viewRayOpticalDepth.y + currentAtmo.ozoneAbsorption * viewRayOpticalDepth.z));



    outColor = vec4(rayleigh + mie + multi, 0);
    outAlpha = vec4(transmittance, 0);
}