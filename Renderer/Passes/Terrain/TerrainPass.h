//
// Created by thino.ivarsson on 2026-12-07.
//

#ifndef CAELUSENGINE_TERRAINPASS_H
#define CAELUSENGINE_TERRAINPASS_H
#include <vulkan/vulkan_core.h>

#include "Renderer/FrameData.h"
#include "Renderer/Renderer.h"
#include "Simulation/Body.h"

namespace Caelus
{
    class TerrainPass
    {
    public:
        TerrainPass() = delete;

        explicit TerrainPass(Renderer& renderer);
        void update();
        void record(VkCommandBuffer& cmd, const Body& body, const FrameData& frameData, bool wireFrame = false);
        void destroy();
    private:
        Renderer& m_renderer;
        Mesh m_planeMesh;

        VkPipeline m_pipeline;
        VkPipelineLayout m_pipelineLayout;

        VkPipeline m_wireframePipeline;
        VkPipelineLayout m_wireframePipelineLayout;
    };
} // Caelus

#endif //CAELUSENGINE_TERRAINPASS_H
