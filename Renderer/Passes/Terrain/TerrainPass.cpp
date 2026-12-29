//
// Created by thino.ivarsson on 2026-12-07.
//

#include "TerrainPass.h"

#include <complex.h>
#include <ctime>
#include <numbers>
#include <stb_image.h>

#include "Core/FileIO.h"
#include "Renderer/Lighting.h"
#include "Renderer/Primitives.h"
#include "Renderer/Passes/Bodies/BodyPass.h"
#include "Simulation/Body.h"

namespace Caelus
{
    TerrainPass::TerrainPass(Renderer& renderer, std::vector<Body>& bodies) : m_renderer(renderer)
    {

        MeshData md = createPlaneMesh(32);
        m_planeMesh = m_renderer.createMesh(md.Vertices, md.Indices);

        auto vertCode = readFile("shaders/Terrain.vert.spv");
        auto fragCode = readFile("shaders/Terrain.frag.spv");

        VkShaderModule vertModule = createShaderModule(renderer.context().device, vertCode);
        VkShaderModule fragModule = createShaderModule(renderer.context().device, fragCode);

        PipelineDesc mainDesc{
            .vert = vertModule,
            .frag = fragModule,
            .vertexStride = sizeof(Vertex),
            .pushConstantSize = sizeof(TerrainConsts),
            .setLayouts = {renderer.textureSetLayout(), renderer.textureSetLayout(), renderer.occluderBuffer().descriptorSetLayout(), renderer.textureSetLayout(), renderer.textureSetLayout()},
        };

        m_pipeline = nullptr; m_pipelineLayout = nullptr; m_wireframePipeline = nullptr; m_wireframePipelineLayout = nullptr;
        createPipeline(renderer.context().device, renderer.swapChain().HDRFormat, mainDesc, m_pipelineLayout, m_pipeline);
        createPipeline(renderer.context().device, renderer.swapChain().HDRFormat, mainDesc, m_wireframePipelineLayout, m_wireframePipeline, VK_POLYGON_MODE_LINE);

        vkDestroyShaderModule(renderer.context().device, vertModule, nullptr);
        vkDestroyShaderModule(renderer.context().device, fragModule, nullptr);
        
        for (int i = 0; i < bodies.size(); i++) {
            if (!bodies[i].terrainParams.has_value()) continue;
            
            int w, h, channels;
            stbi_us* heights = stbi_load_16(bodies[i].terrainParams.value().    heightMapPath.c_str(), &w, &h, &channels, STBI_grey);
            if (!heights) {printf("stb failed: %s\n", stbi_failure_reason()); continue;}
            
            auto heightMap = renderer.createTexture(heights, w, h, VK_FORMAT_R16_UNORM, 2, VK_SAMPLER_ADDRESS_MODE_REPEAT, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE);
            stbi_image_free(heights);
            
            m_terrains.push_back({i, heightMap, QuadTree(bodies[i])});
        }
    }

    void TerrainPass::record(VkCommandBuffer& cmd, const std::vector<Body>& bodies, const FrameData& frameData, const std::vector<Textures::Texture>& bodyTextures, const std::vector<Textures::Texture>& groundLUTs, const std::vector<Textures::Texture>& skyLUTs, bool wireFrame)
    {
        
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, wireFrame ? m_wireframePipeline : m_pipeline);

        VkDescriptorSet occDescriptorSet[1] = {m_renderer.occluderBuffer().binding()};
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelineLayout, 2, 1, occDescriptorSet, 0, nullptr);

        for (Terrain& terrain : m_terrains) {
            TerrainConsts consts = {};
            const auto& body = bodies[terrain.bodyIndex];
            
            const Math::Vector3 renderPos = toRenderSpace(body.worldPosition, frameData.camPos);
            const float r = body.radius;
            
            Math::Matrix4x4 model = translate(renderPos) * Math::scale(Math::Vector3(r, r, r));
            Math::Matrix4x4 matrix = frameData.viewProj * model;
            
            for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) consts.matrix[i][j] = matrix.m[i][j];
            
            consts.bodyPosRadius = {renderPos.x, renderPos.y, renderPos.z, body.radius};

            const float emissive = body.emissive ? 1 : 0;
            consts.sunPosE = {frameData.sunRenderPos.x, frameData.sunRenderPos.y, frameData.sunRenderPos.z, emissive};

            consts.sunPosE.w = GetBrightnessFromWorldPos(body.worldPosition, frameData.exposure);
            
            consts.corner = {-1, -1};
            consts.size = 2;
        
            Textures::Texture atmoTex;

            if (!body.atmosphereParams) atmoTex = m_renderer.whiteTexture();
            else atmoTex = groundLUTs[body.atmosphereResourseIndex];
            
            Textures::Texture skyTex = body.atmosphereParams ? skyLUTs[body.atmosphereResourseIndex] : m_renderer.blackTexture();
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelineLayout, 4, 1, &skyTex.descriptorSet, 0, nullptr);

            VkDescriptorSet descriptors[2] = {bodyTextures[terrain.bodyIndex].descriptorSet, atmoTex.descriptorSet};
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelineLayout, 0, 2, descriptors, 0, nullptr);

            const TerrainParams& tp = body.terrainParams.value();
            consts.heightRange = {tp.minHeight, tp.maxHeight};
        
            VkDescriptorSet heightSet[1] = {terrain.heightMap.descriptorSet};
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelineLayout, 3, 1, heightSet, 0, nullptr);
        
            const auto& leaves = terrain.tree.getLeaves(frameData.camPos);
            for (auto& leaf : leaves)
            {
                consts.face = leaf.face;
                consts.corner = leaf.corner;
                consts.size = leaf.size;
                vkCmdPushConstants(cmd, m_pipelineLayout,
                               VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(TerrainConsts ),
                               &consts);
                Renderer::drawMesh(cmd, m_planeMesh);
            }
        }
    }

    void TerrainPass::destroy()
    {
        m_renderer.destroyMesh(m_planeMesh);
        for (auto& terrain : m_terrains)
            m_renderer.destroyTexture(terrain.heightMap);
        vkDestroyPipeline(m_renderer.context().device, m_pipeline, nullptr);
        vkDestroyPipelineLayout(m_renderer.context().device, m_pipelineLayout, nullptr);

        vkDestroyPipeline(m_renderer.context().device, m_wireframePipeline, nullptr);
        vkDestroyPipelineLayout(m_renderer.context().device, m_wireframePipelineLayout, nullptr);
    }
} // Caelus