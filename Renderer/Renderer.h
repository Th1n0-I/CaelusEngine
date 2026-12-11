//
// Created by volts on 2026-08-23.
//

#ifndef CAELUSENGINE_RENDERER_H
#define CAELUSENGINE_RENDERER_H

#include "GLFW/glfw3.h"
#include <vector>

#include "Vulkan/Buffer.h"
#include "FullScreenShader.h"
#include "Renderer/Vulkan/SwapChain.h"
#include "Renderer/Vulkan/VulkanContext.h"
#include "Renderer/Vulkan/Vertex.h"
#include "Vulkan/Mesh.h"
#include "Renderer/Vulkan/Textures.h"
#include "Renderer/Vulkan/UniformBuffer.h"

namespace Caelus {
    class Renderer {
    public:
        explicit Renderer(GLFWwindow* window);
        ~Renderer();

        Renderer(const Renderer&) = delete;
        Renderer& operator=(const Renderer&) = delete;

        [[nodiscard]] const GLFWwindow* window() const { return m_window; }
        [[nodiscard]] const VulkanContext& context() const { return m_context; }
        [[nodiscard]] const SwapChain& swapChain() const { return m_swapChain; }
        [[nodiscard]] const VkCommandPool& commandPool() const { return m_commandPool; }
        [[nodiscard]] const VkCommandBuffer& commandBuffer() const { return m_cmd; }
        [[nodiscard]] const VkFence& inFlight() const { return m_inFlight; }
        [[nodiscard]] const VkSemaphore& imageAvailable() const { return m_imageAvailable; }
        [[nodiscard]] const std::vector<VkSemaphore>& renderFinished() const { return m_renderFinished; }
        [[nodiscard]] uint32_t imageIndex() const { return m_imageIndex; }
        [[nodiscard]] Textures::Texture hdrTexture() const { return m_hdrTexture; }
        [[nodiscard]] Textures::Texture depthTexture() const { return m_depthTexture; }
        [[nodiscard]] VkDescriptorSetLayout textureSetLayout() const { return m_textureSetLayout; }

        [[nodiscard]] UniformBuffer occluderBuffer() const { return m_occluderUniformBuffer; }

        [[nodiscard]] Textures::Texture whiteTexture() const { return m_whiteTexture; }
        [[nodiscard]] Textures::Texture blackTexture() const { return m_blackTexture; }

        VkCommandBuffer beginFrame(const float clearColor[4]);
        void endGeometry();
        void endScene();
        void endFrame();

        void resizeSwapChain(GLFWwindow* window);

        Buffer createDynamicBuffer(VkDeviceSize size, VkBufferUsageFlags usage);
        Buffer createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, const void* data);
        void destroyBuffer(Buffer& buffer) const;

        Textures::Texture createTexture(const char* path);
        Textures::Texture createTexture(const void* pixels, int width, int height, VkFormat format, uint32_t bytesPerTexel, VkSamplerAddressMode addressU, VkSamplerAddressMode addressV);
        void createTextureDescriptor(Textures::Texture& tex, VkSamplerAddressMode addressU, VkSamplerAddressMode addressV, VkFilter filter = VK_FILTER_LINEAR);
        void updateTextureDescriptor(Textures::Texture& tex);
        void destroyTexture(Textures::Texture& tex);
        Mesh createMesh(const std::vector<Vertex>& vertices, const std::vector<uint32_t>& indices);
        void destroyMesh(Mesh& mesh);
        static void drawMesh(VkCommandBuffer commandBuffer, Mesh& mesh);
        
        FullScreenShader createFullScreenShader(std::vector<char> fragCode, uint32_t constsSize, const std::vector<VkDescriptorSetLayout>& descriptorSetLayouts, VkBlendFactor srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA, VkBlendFactor dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, bool renderToHDR = true);
        void DrawFullScreenShader(const FullScreenShader& shader, const void* pushConstants) const;
        void DrawFullScreenShader(const FullScreenShader& shader, const void* pushConstants, Textures::Texture tex) const;
        void DrawFullScreenShader(const FullScreenShader& shader, const void* pushConstants, Textures::Texture tex0,
                                  Textures::Texture tex1);

        UniformBuffer createUniformBuffer();

    private:
        GLFWwindow* m_window = nullptr;
        VulkanContext m_context;
        SwapChain m_swapChain;

        VkCommandPool m_commandPool = VK_NULL_HANDLE;
        VkCommandBuffer m_cmd = VK_NULL_HANDLE;
        VkFence m_inFlight = VK_NULL_HANDLE;
        VkSemaphore m_imageAvailable = VK_NULL_HANDLE;
        std::vector<VkSemaphore> m_renderFinished;

        VkDescriptorSetLayout m_textureSetLayout = VK_NULL_HANDLE;

        VkDescriptorPool m_descriptorPool = VK_NULL_HANDLE;

        UniformBuffer m_occluderUniformBuffer;

        Textures::Texture m_hdrTexture;
        Textures::Texture m_depthTexture;

        uint32_t m_imageIndex = 0;

        Textures::Texture m_whiteTexture;
        Textures::Texture m_blackTexture;

        VkCommandBuffer beginOneTimeCommand();
        void endOneTimeCommand(VkCommandBuffer commandBuffer);
    };
} // Caelus

#endif //CAELUSENGINE_RENDERER_H
