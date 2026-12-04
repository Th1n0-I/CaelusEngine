//
// Created by thino.ivarsson on 2026-12-04.
//

#ifndef CAELUSENGINE_ORBITPASS_H
#define CAELUSENGINE_ORBITPASS_H
#include "Renderer/FrameData.h"
#include "Renderer/Renderer.h"
#include "Renderer/Vulkan/Pipeline.h"
#include "Simulation/Body.h"

namespace Caelus
{
    struct LineConsts {
        float viewProj[4][4];
        Math::Vector4 color;
    };

    struct OrbitRange { uint32_t first, count; };

    class OrbitPass
    {
    public:
        OrbitPass() = delete;

        explicit OrbitPass(Renderer& renderer);
        void update(const std::vector<Body>& bodies, const std::vector<int>& indices, double time, const FrameData& frameData);
        void record(const VkCommandBuffer& cmd, const FrameData& frameData) const;
        void destroy();

        [[nodiscard]] VkPipeline pipeline() const { return m_pipeline; }
        [[nodiscard]] VkPipelineLayout pipelineLayout() const { return m_pipelineLayout; }
    private:
        VkPipeline m_pipeline = VK_NULL_HANDLE;
        VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE;
        Buffer m_buffer;

        std::vector<float> m_vertices;
        std::vector<OrbitRange> m_orbitRanges;

       Renderer& m_renderer;
    };
}



#endif //CAELUSENGINE_ORBITPASS_H
