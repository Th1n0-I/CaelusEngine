//
// Created by thino.ivarsson on 2026-12-07.
//

#ifndef CAELUSENGINE_TONEMAPPASS_H
#define CAELUSENGINE_TONEMAPPASS_H
#include "Renderer/FullScreenShader.h"
#include "Renderer/Renderer.h"

namespace Caelus
{
    class TonemapPass
    {
    public:
        TonemapPass() = default;

        explicit TonemapPass(Renderer& renderer);
        void record();
        void destroy();
    private:
        Renderer& m_renderer;
        FullScreenShader m_shader;

    };
} // Caelus

#endif //CAELUSENGINE_TONEMAPPASS_H
