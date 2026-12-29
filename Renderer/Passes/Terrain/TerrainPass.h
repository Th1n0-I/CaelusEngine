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
    
    struct Terrain {
        int bodyIndex;
        Textures::Texture heightMap;
        QuadTree tree;
    };

    class TerrainPass
    {
    public:
        TerrainPass() = delete;

        explicit TerrainPass(Renderer& renderer, std::vector<Body>& bodies);
        void record(VkCommandBuffer& cmd, const std::vector<Body>& bodies, const FrameData& frameData, const std::vector<Textures::Texture>& bodyTextures, const std::vector<Textures::Texture>& groundLUTs, const std::vector<Textures::Texture>& skyLUTs, bool wireFrame = false);
        void destroy();
    private:
        Renderer& m_renderer;
        Mesh m_planeMesh;

        VkPipeline m_pipeline;
        VkPipelineLayout m_pipelineLayout;

        VkPipeline m_wireframePipeline;
        VkPipelineLayout m_wireframePipelineLayout;
        
        

        std::vector<Terrain> m_terrains;
    };
} // Caelus

#endif //CAELUSENGINE_TERRAINPASS_H
