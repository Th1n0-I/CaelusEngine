//
// Created by thino.ivarsson on 2026-12-07.
//

#include "AtmospherePass.h"
#include "Atmosphere.h"
#include "Core/Camera.h"

#include "Core/FileIO.h"
#include "Renderer/FrameData.h"
#include "Renderer/Lighting.h"

#include "Simulation/Body.h"

#include "Renderer/Vulkan/Buffer.h"
#include "Renderer/Renderer.h"
#include "Renderer/Vulkan/UniformBuffer.h"
#include "Renderer/Vulkan/Textures.h"

#include "tracy/Tracy.hpp"

namespace Caelus{
    AtmospherePass::AtmospherePass(Renderer& renderer, std::vector<Body>& bodies) : m_renderer(renderer)
    {
        m_uniformBuffer = m_renderer.createUniformBuffer();
        m_dynamicBuffer = m_renderer.createDynamicBuffer(sizeof(AtmoUboConsts), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);

        auto code = readFile("shaders/Atmosphere.frag.spv");
        m_shader = renderer.createFullScreenShader(code, sizeof(AtmosphereConstants), std::vector{renderer.textureSetLayout(), renderer.textureSetLayout(), renderer.occluderBuffer().descriptorSetLayout(), m_uniformBuffer.descriptorSetLayout(), renderer.textureSetLayout()} ,VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_SRC1_COLOR, true);

        VkDescriptorBufferInfo bufferInfo{
            .buffer = m_dynamicBuffer.handle,
            .offset = 0,
            .range = sizeof(Caelus::AtmoUboConsts),
        };

        VkWriteDescriptorSet descriptorSet{
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .pNext = nullptr,
            .dstSet = m_uniformBuffer.binding(),
            .dstBinding = 0,
            .dstArrayElement = 0,
            .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
            .pBufferInfo = &bufferInfo,
        };

        vkUpdateDescriptorSets(renderer.context().device, 1, &descriptorSet, 0, nullptr);
        updateAtmosphereValues(bodies);
    }

    void AtmospherePass::updateAtmosphereValues(std::vector<Body>& bodies)
    {
        ZoneScopedN("Atmos | LUT | UBO")

        vkDeviceWaitIdle(m_renderer.context().device);

        for (auto& tex : m_opticalDepthTextures) m_renderer.destroyTexture(tex);
        for (auto& tex : m_groundTransmittanceTextures) m_renderer.destroyTexture(tex);
        for (auto& tex : m_multiScatterTextures) m_renderer.destroyTexture(tex);
        for (auto& tex : m_skyIrradianceTextures) m_renderer.destroyTexture(tex);

        m_opticalDepthTextures.clear();
        m_multiScatterTextures.clear();
        m_groundTransmittanceTextures.clear();
        m_skyIrradianceTextures.clear();

        AtmoUboConsts consts{};

        for (auto& body : bodies) {
            if (!body.atmosphereParams) continue;
            auto ODTex = generateODLUT(256, 512, body.atmosphereParams.value(), m_renderer);
            auto msTex = generateMultiScatterLUT(64, 64, body.atmosphereParams.value(), m_renderer);
            auto groundTex = generateGroundTransmittanceLUT(256, body.atmosphereParams.value(), m_renderer);
            auto irradianceTex = generateSkyIrradianceLUT(256, body.atmosphereParams.value(), m_renderer);
            body.atmosphereResourseIndex = m_opticalDepthTextures.size();
            m_opticalDepthTextures.push_back(ODTex);
            m_multiScatterTextures.push_back(msTex);
            m_groundTransmittanceTextures.push_back(groundTex);
            m_skyIrradianceTextures.push_back(irradianceTex);

            const auto& atmo = body.atmosphereParams.value();

            SingleAtmoParams params{};
            params.atmosphereHeight = atmo.atmosphereHeight;
            params.mieAbsorption = atmo.mieAbsorption;
            params.MieBeta = atmo.mieBeta;
            params.mieScaleHeight = atmo.mieScaleHeight;
            params.mieG = atmo.mieG;
            params.Radius = atmo.radius;
            params.scaleHeight = atmo.rayleighScaleHeight;
            params.Rayleigh = atmo.rayleighBeta;
            params.ozoneAbsorption = atmo.ozoneAbsorption;
            params.ozoneAltitude = atmo.ozoneAltitude;
            params.ozoneHalfWidth = atmo.ozoneHalfWidth;

            consts.atmospheres[body.atmosphereResourseIndex] = params;
        }

        memcpy(m_dynamicBuffer.mapped, &consts, sizeof(consts));
    }

    void AtmospherePass::record(std::vector<Body>& bodies, FrameData& frameData, Camera& camera)
    {
        ZoneScopedN("Atmosphere Rendering");
        for (auto& body : bodies) {
            if (!body.atmosphereParams) continue;
            auto& atmosphere = body.atmosphereParams.value();
            auto renderPos = toRenderSpace(body.worldPosition, frameData.camPos);


            {
                VkDescriptorSet descSet[3] = {m_renderer.occluderBuffer().binding(), m_uniformBuffer.binding(), m_renderer.depthTexture().descriptorSet};
                vkCmdBindDescriptorSets(m_renderer.commandBuffer(), VK_PIPELINE_BIND_POINT_GRAPHICS, m_shader.layout, 2, 3, descSet, 0, nullptr);
            }

            Caelus::AtmosphereConstants atmoConsts{};
            atmoConsts.BodyPosition = renderPos;                    atmoConsts.FOV = frameData.fov;
            atmoConsts.SunPos = frameData.sunRenderPos;                       atmoConsts.E = GetBrightnessFromWorldPos(body.worldPosition, frameData.exposure);
            atmoConsts.camera = {camera.GetPitch(), camera.GetYaw()};
            atmoConsts.res = {static_cast<float>(frameData.res[0]), static_cast<float>(frameData.res[1])};
            atmoConsts.cameraUp = camera.GetUp();
            atmoConsts.indx = body.atmosphereResourseIndex;

            m_renderer.DrawFullScreenShader(m_shader, &atmoConsts, m_opticalDepthTextures[body.atmosphereResourseIndex], m_multiScatterTextures[body.atmosphereResourseIndex]);
        }
    }

    void AtmospherePass::destroy()
    {
        for (auto& tex : m_opticalDepthTextures) m_renderer.destroyTexture(tex);
        for (auto& tex : m_multiScatterTextures) m_renderer.destroyTexture(tex);
        for (auto& tex : m_groundTransmittanceTextures) m_renderer.destroyTexture(tex);
        for (auto& tex : m_skyIrradianceTextures) m_renderer.destroyTexture(tex);

        m_renderer.destroyBuffer(m_dynamicBuffer);

        vkDestroyPipeline(m_renderer.context().device, m_shader.pipeline, nullptr);
        vkDestroyPipelineLayout(m_renderer.context().device, m_shader.layout, nullptr);

        vkDestroyDescriptorSetLayout(m_renderer.context().device, m_uniformBuffer.descriptorSetLayout(), nullptr);

    }
}
