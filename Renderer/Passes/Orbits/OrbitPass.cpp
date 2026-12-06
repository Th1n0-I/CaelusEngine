//
// Created by thino.ivarsson on 2026-12-04.
//

#include "OrbitPass.h"

#include <fstream>
#include <numbers>

#include "Renderer/FrameData.h"
#include "Renderer/Renderer.h"
#include "tracy/Tracy.hpp"

namespace Caelus
{
    constexpr int OrbitLineResolution = 512;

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

    OrbitPass::OrbitPass(Renderer& renderer) : m_renderer(renderer)
    {
        ZoneScopedN("Orbit Line Rendering");
        auto vertCode = readFile("shaders/Line.vert.spv");
        auto fragCode = readFile("shaders/Line.frag.spv");

        VkShaderModule vertModule = createShaderModule(renderer.context().device, vertCode);
        VkShaderModule fragModule = createShaderModule(renderer.context().device, fragCode);

        PipelineDesc lineDesc{};
        lineDesc.vert = vertModule;
        lineDesc.frag = fragModule;
        lineDesc.vertexStride = sizeof(float) * 3;
        lineDesc.topology = VK_PRIMITIVE_TOPOLOGY_LINE_STRIP;
        lineDesc.depthWrite = false;
        lineDesc.alphaBlend = true;
        lineDesc.pushConstantSize = sizeof(LineConsts);
        createPipeline(renderer.context().device, renderer.swapChain().HDRFormat, lineDesc, m_pipelineLayout, m_pipeline);

        m_buffer = renderer.createDynamicBuffer(64 * 1024 * sizeof(float) * 3, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);

        vkDestroyShaderModule(renderer.context().device, vertModule, nullptr);
        vkDestroyShaderModule(renderer.context().device, fragModule, nullptr);
    }

    void OrbitPass::update(const std::vector<Body>& bodies, const std::vector<int>& indices, double time, const FrameData& frameData) {
        m_vertices.clear();
        m_orbitRanges.clear();

        for (int i = 0; i < indices.size(); i++)
        {
            const auto& body = bodies[indices[i]];

            double n = sqrt(bodies[body.parent].gravParam.value() / (body.orbit.value().semiMajorAxis * body.orbit.value().semiMajorAxis * body.orbit.value().semiMajorAxis));
            double planetM = fmod(body.orbit.value().meanAnomalyAtEpoch + n * time, 2 * std::numbers::pi);
            double step = 2 * std::numbers::pi / OrbitLineResolution;
            int k = floor(fmod(planetM - body.orbit.value().meanAnomalyAtEpoch + 2 * std::numbers::pi, 2 * std::numbers::pi) / step);
            uint32_t first = m_vertices.size() / 3;
            for (int j = 0; j <= body.orbitPoints.size(); j++) {
                auto position = body.orbitPoints[j % body.orbitPoints.size()];
                position += bodies[body.parent].worldPosition;
                Math::Vector3 orbitRenderPos = toRenderSpace(position, frameData.camPos);
                m_vertices.push_back(orbitRenderPos.x); m_vertices.push_back(orbitRenderPos.y); m_vertices.push_back(orbitRenderPos.z);

                if (j == k) {
                    Math::Vector3 planetRenderPos = toRenderSpace(body.worldPosition, frameData.camPos);
                    m_vertices.push_back(planetRenderPos.x); m_vertices.push_back(planetRenderPos.y); m_vertices.push_back(planetRenderPos.z);
                }
            }
            m_orbitRanges.push_back({first, (uint32_t)(m_vertices.size() / 3) - first});
        }

    }

    void OrbitPass::record(const VkCommandBuffer& cmd, const FrameData& frameData) const
    {
        memcpy(m_buffer.mapped, m_vertices.data(), m_vertices.size() * sizeof(float));
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeline);

        constexpr VkDeviceSize lineOffset = 0;
        vkCmdBindVertexBuffers(cmd, 0, 1, &m_buffer.handle, &lineOffset);

        LineConsts lineConsts{};
        for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) lineConsts.viewProj[i][j] = frameData.viewProj.m[i][j];
        lineConsts.color = {1.0f, 1.0f, 1.0f, 0.4f};
        vkCmdPushConstants(cmd, m_pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(lineConsts), &lineConsts);

        for (const auto& r : m_orbitRanges)
            vkCmdDraw(cmd, r.count, 1, r.first, 0);
    }

    void OrbitPass::destroy()
    {
        m_renderer.destroyBuffer(m_buffer);
        vkDestroyPipeline(m_renderer.context().device, m_pipeline, nullptr);
        vkDestroyPipelineLayout(m_renderer.context().device, m_pipelineLayout, nullptr);
    }
}
