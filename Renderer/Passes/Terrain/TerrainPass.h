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
        Math::Vector2 heightRange;
        Math::Vector2 padding;
    };

    class TerrainPass
    {
    public:
        TerrainPass() = delete;

        explicit TerrainPass(Renderer& renderer, Body& body);
        void update();
        void record(VkCommandBuffer& cmd, const Body& body, const FrameData& frameData, const std::vector<Textures::Texture>& bodyTextures, const std::vector<Textures::Texture>& groundLUTs, bool wireFrame = false);
        void destroy();
    private:
        Renderer& m_renderer;
        Mesh m_planeMesh;

        VkPipeline m_pipeline;
        VkPipelineLayout m_pipelineLayout;

        VkPipeline m_wireframePipeline;
        VkPipelineLayout m_wireframePipelineLayout;
        
        Textures::Texture m_heightMap;

        QuadTree m_tree;
    };
} // Caelus

#endif //CAELUSENGINE_TERRAINPASS_H
