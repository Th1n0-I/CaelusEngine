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
    TerrainPass::TerrainPass(Renderer& renderer, Body& body) : m_renderer(renderer), m_tree(QuadTree(body))
    {

        MeshData md = createPlaneMesh(32);
        m_planeMesh = m_renderer.createMesh(md.Vertices, md.Indices);
        
        int w, h, channels;
        stbi_uc* heights = stbi_load(body.terrainParams.value().    heightMapPath.c_str(), &w, &h, &channels, STBI_grey);
        if (!heights) {printf("stb failed: %s\n", stbi_failure_reason()); return;}
        
        m_heightMap = renderer.createTexture(heights, w, h, VK_FORMAT_R8_UNORM, 1, VK_SAMPLER_ADDRESS_MODE_REPEAT, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE);
        stbi_image_free(heights);

        auto vertCode = readFile("shaders/Terrain.vert.spv");
        auto fragCode = readFile("shaders/Terrain.frag.spv");

        VkShaderModule vertModule = createShaderModule(renderer.context().device, vertCode);
        VkShaderModule fragModule = createShaderModule(renderer.context().device, fragCode);

        PipelineDesc mainDesc{
            .vert = vertModule,
            .frag = fragModule,
            .vertexStride = sizeof(Vertex),
            .pushConstantSize = sizeof(TerrainConsts),
            .setLayouts = {renderer.textureSetLayout(), renderer.textureSetLayout(), renderer.occluderBuffer().descriptorSetLayout(), renderer.textureSetLayout()},
        };

        m_pipeline = nullptr; m_pipelineLayout = nullptr; m_wireframePipeline = nullptr; m_wireframePipelineLayout = nullptr;
        createPipeline(renderer.context().device, renderer.swapChain().HDRFormat, mainDesc, m_pipelineLayout, m_pipeline);
        createPipeline(renderer.context().device, renderer.swapChain().HDRFormat, mainDesc, m_wireframePipelineLayout, m_wireframePipeline, VK_POLYGON_MODE_LINE);

        vkDestroyShaderModule(renderer.context().device, vertModule, nullptr);
        vkDestroyShaderModule(renderer.context().device, fragModule, nullptr);
    }

    void TerrainPass::update()
    {
        //Like update the quadtrees and store all leaf nodes to be drawn
    }

    void TerrainPass::record(VkCommandBuffer& cmd, const Body& body, const FrameData& frameData, const std::vector<Textures::Texture>& bodyTextures, const std::vector<Textures::Texture>& groundLUTs, bool wireFrame)
    {
        TerrainConsts consts = {};
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, wireFrame ? m_wireframePipeline : m_pipeline);

        VkDescriptorSet occDescriptorSet[1] = {m_renderer.occluderBuffer().binding()};
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelineLayout, 2, 1, occDescriptorSet, 0, nullptr);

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

        VkDescriptorSet descriptors[2] = {bodyTextures[3].descriptorSet, atmoTex.descriptorSet};
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelineLayout, 0, 2, descriptors, 0, nullptr);

        const TerrainParams& tp = body.terrainParams.value();
        consts.heightRange = {tp.minHeight, tp.maxHeight};
        
        VkDescriptorSet heightSet[1] = {m_heightMap.descriptorSet};
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelineLayout, 3, 1, heightSet, 0, nullptr);
        
        const auto& leaves = m_tree.getLeaves(frameData.camPos);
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

    void TerrainPass::destroy()
    {
        m_renderer.destroyMesh(m_planeMesh);
        m_renderer.destroyTexture(m_heightMap);
        vkDestroyPipeline(m_renderer.context().device, m_pipeline, nullptr);
        vkDestroyPipelineLayout(m_renderer.context().device, m_pipelineLayout, nullptr);

        vkDestroyPipeline(m_renderer.context().device, m_wireframePipeline, nullptr);
        vkDestroyPipelineLayout(m_renderer.context().device, m_wireframePipelineLayout, nullptr);
    }
} // Caelus