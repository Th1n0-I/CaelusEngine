//
// Created by thino.ivarsson on 2026-12-04.
//

#ifndef CAELUSENGINE_BODYPASS_H
#define CAELUSENGINE_BODYPASS_H
#include "Renderer/FrameData.h"
#include "Renderer/Renderer.h"
#include "Simulation/Body.h"

namespace Caelus
{
    struct Consts {
        int res[2];
        float spin[2];
        float matrix[4][4];
        Math::Vector4 bodyPosRadius;
        Math::Vector4 sunPosEmissive;
        float E;
    };

    class BodyPass
    {
    public:
        BodyPass() = delete;

        explicit BodyPass(Renderer& renderer, const std::vector<Body>& bodies);
        void update();
        void record(const VkCommandBuffer& cmd, const std::vector<Body>& bodies, const FrameData& frameData, const std::vector<Textures::Texture>& atmoGroundTransmittanceLUTs, const float starLuminance, const double time);
        void destroy();

        [[nodiscard]] VkPipeline pipeline() const {return m_pipeline;}
        [[nodiscard]] VkPipeline skyPipeline() const {return m_skyPipeline;}
        [[nodiscard]] VkPipelineLayout pipelineLayout() const { return m_pipelineLayout; }
        [[nodiscard]] VkPipelineLayout skyPipelineLayout() const { return m_skyPipelineLayout; }
        [[nodiscard]] const std::vector<Textures::Texture>& bodyTextures() const {return m_bodyTextures;}
    private:
        Renderer& m_renderer;

        VkPipeline m_pipeline = VK_NULL_HANDLE;
        VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE;
        VkPipeline m_skyPipeline = VK_NULL_HANDLE;
        VkPipelineLayout m_skyPipelineLayout = VK_NULL_HANDLE;

        Mesh m_cubeMesh;
        std::vector<Textures::Texture> m_bodyTextures;
        Textures::Texture m_starTexture;
    };
}



#endif //CAELUSENGINE_BODYPASS_H
