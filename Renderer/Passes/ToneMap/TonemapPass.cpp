//
// Created by thino.ivarsson on 2026-12-07.
//

#include "TonemapPass.h"

#include "Core/FileIO.h"

namespace Caelus
{
    TonemapPass::TonemapPass(Renderer& renderer) : m_renderer(renderer)
    {
        auto code = readFile("shaders/Tonemap.frag.spv");
        m_shader = renderer.createFullScreenShader(code, 0, std::vector(1 ,renderer.textureSetLayout()),VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ZERO, false);

    }

    void TonemapPass::record()
    {
        m_renderer.DrawFullScreenShader(m_shader, nullptr, m_renderer.hdrTexture());
    }

    void TonemapPass::destroy()
    {
        vkDestroyPipeline(m_renderer.context().device, m_shader.pipeline, nullptr);
        vkDestroyPipelineLayout(m_renderer.context().device, m_shader.layout, nullptr);
    }
} // Caelus