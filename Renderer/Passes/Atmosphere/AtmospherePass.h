//
// Created by thino.ivarsson on 2026-12-07.
//

#ifndef CAELUSENGINE_ATMOSPHEREPASS_H
#define CAELUSENGINE_ATMOSPHEREPASS_H
#include "Core/Camera.h"
#include "Renderer/FrameData.h"
#include "Renderer/Renderer.h"
#include "Simulation/Body.h"

namespace Caelus
{
    class AtmospherePass
    {
    public:
        AtmospherePass() = delete;

        explicit AtmospherePass(Renderer& renderer, std::vector<Body>& bodies);
        void updateAtmosphereValues(std::vector<Body>& bodies);
        void record(std::vector<Body>& bodies, FrameData& frameData, Camera& camera);
        void destroy();

        [[nodiscard]] UniformBuffer& uniformBuffer() {return m_uniformBuffer;};
        [[nodiscard]] std::vector<Textures::Texture>& groundTransmittanceTextures() {return m_groundTransmittanceTextures;};
        [[nodiscard]] std::vector<Textures::Texture>& skyIrradianceTextures() {return m_skyIrradianceTextures;};
    private:
        Renderer& m_renderer;
        FullScreenShader m_shader;

        UniformBuffer m_uniformBuffer;
        Buffer m_dynamicBuffer;

        std::vector<Textures::Texture> m_opticalDepthTextures;
        std::vector<Textures::Texture> m_multiScatterTextures;
        std::vector<Textures::Texture> m_groundTransmittanceTextures;
        std::vector<Textures::Texture> m_skyIrradianceTextures;
    };
}



#endif //CAELUSENGINE_ATMOSPHEREPASS_H
