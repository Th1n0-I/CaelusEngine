//
// Created by thino.ivarsson on 2026-12-07.
//

#ifndef CAELUSENGINE_TERRAINPASS_H
#define CAELUSENGINE_TERRAINPASS_H
#include <vulkan/vulkan_core.h>

#include "Renderer/FrameData.h"
#include "Renderer/Renderer.h"
#include "Simulation/Body.h"
#include "Terrain/QuadTree.h"

namespace Caelus
{
    struct TerrainConsts {
        float matrix[4][4];
        Math::Vector4 bodyPosRadius;
        Math::Vector4 sunPosE;
        Math::Vector2 corner; float size; int face;
    };

    class TerrainPass
    {
    public:
        TerrainPass() = delete;

        explicit TerrainPass(Renderer& renderer, Body& body);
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

        QuadTree m_tree;
    };
} // Caelus

#endif //CAELUSENGINE_TERRAINPASS_H
