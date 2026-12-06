//
// Created by thino.ivarsson on 2026-12-04.
//

#include "BodyPass.h"

#include <fstream>
#include <ios>
#include <iosfwd>
#include <numbers>
#include <string>

#include "Renderer/FrameData.h"
#include "Renderer/Primitives.h"
#include "Simulation/Body.h"
#include "tracy/Tracy.hpp"

using namespace  Caelus::Math;

namespace Caelus
{
    static float GetBrightnessFromWorldPos(const WorldPos worldPos, float exposure) {
        double d = length(worldPos);
        float E = 128000.0f * powf(1.0f / doubleToAU(d), 2) * exposure;
        return E;
    }

    static std::vector<char> readFile(const std::string& path) {
        // Get the file
        std::ifstream file(path, std::ios::ate | std::ios::binary);
        if (!file.is_open()) {
            printf("Failed to open %s\n", path.c_str());
            return {};
        }

        // Get the size of the file
        const size_t fileSize = (size_t)file.tellg();
        std::vector<char> buffer(fileSize);

        // Return the file contents
        file.seekg(0);
        file.read(buffer.data(), static_cast<std::streamsize>(fileSize));
        return buffer;
    }

    BodyPass::BodyPass(Renderer& renderer, const std::vector<Body>& bodies) : m_renderer(renderer)
    {
        auto vertCode = readFile("shaders/triangle.vert.spv");
        auto fragCode = readFile("shaders/triangle.frag.spv");

        VkShaderModule vertModule = createShaderModule(renderer.context().device, vertCode);
        VkShaderModule fragModule = createShaderModule(renderer.context().device, fragCode);

        PipelineDesc mainDesc{
            .vert = vertModule,
            .frag = fragModule,
            .vertexStride = sizeof(Vertex),
            .pushConstantSize = sizeof(Consts),
            .setLayouts = {renderer.textureSetLayout(), renderer.textureSetLayout(), renderer.occluderBuffer().descriptorSetLayout()},
        };
        createPipeline(renderer.context().device, renderer.swapChain().HDRFormat, mainDesc, m_pipelineLayout, m_pipeline);

        PipelineDesc skyDesc = mainDesc;
        skyDesc.depthTest = false;
        skyDesc.depthWrite = false;
        createPipeline(renderer.context().device, renderer.swapChain().HDRFormat, skyDesc, m_skyPipelineLayout, m_skyPipeline);

        vkDestroyShaderModule(renderer.context().device, vertModule, nullptr);
        vkDestroyShaderModule(renderer.context().device, fragModule, nullptr);


        MeshData sphereMeshData = createCubeSphere(128);

        m_cubeMesh = renderer.createMesh(sphereMeshData.Vertices, sphereMeshData.Indices);

        m_starTexture = renderer.createTexture(ASSETS_DIR "/Textures/starmap_2020_16k.png");
        if (m_starTexture.descriptorSet == nullptr) m_starTexture = renderer.blackTexture();

        for (auto& body : bodies)
        {
            if (body.texturePath.empty())
            {
                m_bodyTextures.push_back(renderer.whiteTexture());
                continue;
            }

            auto tex = renderer.createTexture(body.texturePath.c_str());
            if (tex.descriptorSet == VK_NULL_HANDLE) {tex = renderer.whiteTexture();}
            m_bodyTextures.push_back(tex);
        }
    }

    void BodyPass::record(const VkCommandBuffer& cmd, const std::vector<Body>& bodies, const FrameData& frameData, const std::vector<Textures::Texture>& atmoGroundTransmittanceLUTs, const float starLuminance, const double time)
    {
        Consts consts = {};
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_skyPipeline);
        
        VkDescriptorSet occDescriptorSet[1] = {m_renderer.occluderBuffer().binding()};
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelineLayout, 2, 1, occDescriptorSet, 0, nullptr);

        {
            ZoneScopedN("Skybox Rendering");
            Matrix4x4 model = ::scale(Vector3(1e13f, 1e13f, 1e13f));
            Matrix4x4 matrix = frameData.viewProj * model;

            for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) consts.matrix[i][j] = matrix.m[i][j];
            consts.bodyPosRadius = {0, 0, 0, 1e13f};
            consts.sunPosEmissive.w = 2;
            consts.E = frameData.exposure * starLuminance;
            VkDescriptorSet descriptors[2] = {m_starTexture.descriptorSet, m_renderer.whiteTexture().descriptorSet};
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_skyPipelineLayout, 0, 2, descriptors, 0, nullptr);
            vkCmdPushConstants(cmd, m_skyPipelineLayout,
                                   VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Consts),
                                   &consts);
            Renderer::drawMesh(cmd, m_cubeMesh);
        }
        {
            ZoneScopedN("Body Rendering");
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeline);
        
            for (int b = 0; b < bodies.size(); b++) {
                const auto& body = bodies[b];
                const Vector3 renderPos = toRenderSpace(body.worldPosition, frameData.camPos);
                const float r = body.radius;

                Matrix4x4 model = translate(renderPos) * ::scale(Vector3(r, r, r));
                Matrix4x4 matrix = frameData.viewProj * model;

                for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) consts.matrix[i][j] = matrix.m[i][j];

                consts.bodyPosRadius = {renderPos.x, renderPos.y, renderPos.z, body.radius};

                const float emissive = body.emissive ? 1 : 0;
                consts.sunPosEmissive = {frameData.sunRenderPos.x, frameData.sunRenderPos.y, frameData.sunRenderPos.z, emissive};

                double spin = body.rotationalPeriod > 0 ? fmod(2.0 * std::numbers::pi * time / body.rotationalPeriod, 2 * std::numbers::pi) : 0.0;
                consts.spin[0] = (float)body.axialTilt;
                consts.spin[1] = (float)spin;

                if (emissive) consts.E = GetBrightnessFromWorldPos({0, body.radius, 0}, frameData.exposure) / std::numbers::pi;
                else consts.E = GetBrightnessFromWorldPos(body.worldPosition, frameData.exposure);

                const auto& tex = m_bodyTextures[b];
                Textures::Texture atmoTex;

                if (!body.atmosphereParams) atmoTex = m_renderer.whiteTexture();
                else atmoTex = atmoGroundTransmittanceLUTs[body.atmosphereResourseIndex];

                VkDescriptorSet descriptors[2] = {tex.descriptorSet, atmoTex.descriptorSet};
                vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout(), 0, 2, descriptors, 0, nullptr);

                vkCmdPushConstants(cmd, m_pipelineLayout,
                                   VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Consts),
                                   &consts);
                Renderer::drawMesh(cmd, m_cubeMesh);
            }
        }
    }

    void BodyPass::destroy()
    {
        m_renderer.destroyMesh(m_cubeMesh);

        for (auto& tex : m_bodyTextures) {
            if (tex.width == 1) continue;
            m_renderer.destroyTexture(tex);
        }
        m_renderer.destroyTexture(m_starTexture);

        vkDestroyPipeline(m_renderer.context().device, m_pipeline, nullptr);
        vkDestroyPipelineLayout(m_renderer.context().device, m_pipelineLayout, nullptr);
        vkDestroyPipeline(m_renderer.context().device, m_skyPipeline, nullptr);
        vkDestroyPipelineLayout(m_renderer.context().device, m_skyPipelineLayout, nullptr);
    }
}
