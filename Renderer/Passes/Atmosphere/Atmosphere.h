//
// Created by volts on 2026-11-16.
//

#ifndef CAELUSENGINE_ATMOSPHERE_H
#define CAELUSENGINE_ATMOSPHERE_H
#include "Renderer/Renderer.h"
#include "Renderer/Vulkan/Textures.h"
#include "Math/Math.h"

namespace Caelus {
    struct Body;

    struct AtmosphereParams {
        float radius = 0;
        float atmosphereHeight = 0;
        float rayleighScaleHeight = 0;
        float mieScaleHeight = 0;
        Math::Vector3 mieG = {0, 0, 0};
        float ozoneAltitude = 0;
        float ozoneHalfWidth = 0;
        Math::Vector3 rayleighBeta = Math::Vector3(1, 1, 1);
        Math::Vector3 mieBeta = Math::Vector3(1, 1, 1);
        Math::Vector3 mieAbsorption = Math::Vector3(1, 1, 1);
        Math::Vector3 ozoneAbsorption = Math::Vector3(1, 1, 1);
        std::vector<float> m_data;
        int m_width;
        int m_height;
    };

    struct SingleAtmoParams
    {
        Math::Vector3 Rayleigh; float Radius;
        Math::Vector3 MieBeta; float ozoneHalfWidth;
        Math::Vector3 mieAbsorption; float mieScaleHeight;
        Math::Vector3 ozoneAbsorption; float ozoneAltitude;
        Math::Vector3 mieG; float atmosphereHeight;
        float scaleHeight;
        float padding[3];
    };

    struct AtmoUboConsts
    {
        SingleAtmoParams atmospheres[8];
    };
    
    struct AtmosphereConstants {
        Math::Vector3 BodyPosition; float FOV;
        Math::Vector3 SunPos; float E;
        Math::Vector2 res; Math::Vector2 camera;
        Math::Vector3 cameraUp; int indx;
    };

    Textures::Texture generateODLUT(int width, int height, AtmosphereParams& params, Renderer& renderer);
    Textures::Texture generateMultiScatterLUT(int width, int height, AtmosphereParams& params, Renderer& renderer);
    Textures::Texture generateGroundTransmittanceLUT(int width, AtmosphereParams& params, Renderer& renderer);
    Textures::Texture generateSkyIrradianceLUT(int width, AtmosphereParams& params, Renderer& renderer);
    
    bool DrawAtmoInspector(std::vector<Body>& bodies);
} // Caelus

#endif //CAELUSENGINE_ATMOSPHERE_H
