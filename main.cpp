#include <iostream>
#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>
#include <cstdio>
#include <vector>
#include <fstream>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_vulkan.h>
#include <numbers>
#include <tracy/Tracy.hpp>

#include "Simulation/Body.h"
#include "Core/Camera.h"
#include "Renderer/Vulkan/Pipeline.h"
#include "Renderer/Renderer.h"
#include "Renderer/Vulkan/Vertex.h"
#include "Math/Math.h"
#include "Renderer/Vulkan/Mesh.h"
#include "Renderer/Primitives.h"
#include "Simulation/KeplerOrbit.h"
#include "Simulation/SolarSystem.h"
#include "stb_image.h"
#include "Renderer/FrameData.h"

using namespace Caelus::Math;

struct TonemapPushConstants {
    float exposure;
};

struct OccluderConstants {
    int32_t info[4];
    Vector4 sunPosInfo;
    Vector4 Occluders[28];
};

static float GetBrightnessFromWorldPos(const WorldPos worldPos, float exposure) {
    double d = length(worldPos);
    double E = 128000 * pow(1.0 / doubleToAU(d), 2) * exposure;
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

void drawBodyTree(const std::vector<Caelus::Body>& bodies, int index, int& followIndex, Caelus::Camera& camera) {
    ImGui::PushID(index);

    bool hasChildren = false;
    for (const auto& body : bodies) {
        if (body.parent == index) {
            hasChildren = true;
            break;
        }
    }

    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
    if (!hasChildren) flags |= ImGuiTreeNodeFlags_Leaf;
    if (index == followIndex) flags |= ImGuiTreeNodeFlags_Selected;

    bool open = ImGui::TreeNodeEx(bodies[index].name.c_str(), flags | ImGuiTreeNodeFlags_Framed);
    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
        followIndex = index;
        camera.SetDistance(bodies[index].radius * 5);
    }

    if (open) {
        for (int i = 0; i < bodies.size(); i++) {
            if (bodies[i].parent == index) { drawBodyTree(bodies, i, followIndex, camera); }
        }
        ImGui::TreePop();
    }
    ImGui::PopID();
}

void updateAtmoUBO(std::vector<Caelus::Body>& bodies, Caelus::Renderer& renderer, Caelus::Buffer& atmoBuffer, Caelus::UniformBuffer& atmosphereUBO, std::vector<Caelus::Textures::Texture>& atmoODLUTs, std::vector<Caelus::Textures::Texture>& atmoMultiscatterLUTs, std::vector<Caelus::Textures::Texture>& atmoGroundTransmittanceLUTs)
{
    ZoneScopedN("Atmos | LUT | UBO")

    vkDeviceWaitIdle(renderer.context().device);

    for (auto& tex : atmoODLUTs) renderer.destroyTexture(tex);
    for (auto& tex : atmoGroundTransmittanceLUTs) renderer.destroyTexture(tex);
    for (auto& tex : atmoMultiscatterLUTs) renderer.destroyTexture(tex);

    atmoODLUTs.clear();
    atmoMultiscatterLUTs.clear();
    atmoGroundTransmittanceLUTs.clear();

    Caelus::AtmoUboConsts consts{};

    for (auto& body : bodies) {
        if (!body.atmosphereParams) continue;
        auto ODTex = Caelus::generateODLUT(256, 512, body.atmosphereParams.value(), renderer);
        auto msTex = Caelus::generateMultiScatterLUT(64, 64, body.atmosphereParams.value(), renderer);
        auto groundTex = Caelus::generateGroundTransmittanceLUT(256, body.atmosphereParams.value(), renderer);
        body.atmosphereResourseIndex = atmoODLUTs.size();
        atmoODLUTs.push_back(ODTex);
        atmoMultiscatterLUTs.push_back(msTex);
        atmoGroundTransmittanceLUTs.push_back(groundTex);

        const auto& atmo = body.atmosphereParams.value();

        Caelus::SingleAtmoParams params{};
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

    memcpy(atmoBuffer.mapped, &consts, sizeof(consts));
}

int main() {
    glfwInit();

    // finds monitors and hooks to the os type shi
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

    auto vertCode = readFile("shaders/triangle.vert.spv");
    auto fragCode = readFile("shaders/triangle.frag.spv");
    auto lineVertCode = readFile("shaders/Line.vert.spv");
    auto lineFragCode = readFile("shaders/Line.frag.spv");

    // Creates a window >_<
    GLFWwindow* window = glfwCreateWindow(800, 600, "Caelus", nullptr, nullptr);
    Caelus::Renderer renderer(window, vertCode, fragCode, lineVertCode, lineFragCode);

    // The context, whatever that is
    ImGui::CreateContext();

    // The input / output, you tell it what inputs ur doing and it tells you if those inputs are meant for ImGui
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable; // Lets windows snap to each other
    ImGui::StyleColorsDark(); // Dark mode cuz i don wanna get flashbanged

    // Links imgui with glfw
    ImGui_ImplGlfw_InitForVulkan(window, true);

    VkPipelineRenderingCreateInfo renderingInfo{};
    renderingInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    renderingInfo.colorAttachmentCount = 1;
    renderingInfo.pColorAttachmentFormats = &renderer.swapChain().format;
    renderingInfo.depthAttachmentFormat = VK_FORMAT_UNDEFINED;

    ImGui_ImplVulkan_InitInfo initInfo{};
    initInfo.ApiVersion = VK_API_VERSION_1_3;
    initInfo.Instance = renderer.context().instance;
    initInfo.PhysicalDevice = renderer.context().gpu;
    initInfo.Device = renderer.context().device;
    initInfo.QueueFamily = renderer.context().queueFamilyIndex;
    initInfo.Queue = renderer.context().graphicsQueue;
    initInfo.DescriptorPoolSize = IMGUI_IMPL_VULKAN_MINIMUM_SAMPLED_IMAGE_POOL_SIZE;
    initInfo.MinImageCount = 2;
    initInfo.ImageCount = static_cast<uint32_t>(renderer.swapChain().images.size());
    initInfo.UseDynamicRendering = true;
    initInfo.PipelineInfoMain.PipelineRenderingCreateInfo = renderingInfo;

    ImGui_ImplVulkan_Init(&initInfo);
    printf("Successfully initialized ImGui!\n");

    float clearColor[4] = {0.0f, 0.0f, 0.0f, 1.0f};

    Caelus::Camera camera{};

    float sensitivity = 0.005f;
    float moveSpeed = 3.0f;
    double lastX, lastY;
    bool looking = false;

    Caelus::MeshData sphereMeshData = Caelus::createCubeSphere(128);

    Caelus::Mesh cubeMesh = renderer.createMesh(sphereMeshData.Vertices, sphereMeshData.Indices);

    auto bodies = Caelus::createSolarSystem();
    
    std::vector<Caelus::Textures::Texture> textures;
    
    
    Caelus::FullScreenShader atmosphereShader;
    Caelus::FullScreenShader tonemapShader;

    auto atmosphereUBO = renderer.createUniformBuffer();
    
    {
        auto code = readFile("shaders/Atmosphere.frag.spv");
        atmosphereShader = renderer.createFullScreenShader(code, sizeof(Caelus::AtmosphereConstants), std::vector{renderer.textureSetLayout(), renderer.textureSetLayout(), renderer.occluderBuffer().descriptorSetLayout(), atmosphereUBO.descriptorSetLayout()} ,VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_SRC1_COLOR, true);
    }

    {
        auto code = readFile("shaders/Tonemap.frag.spv");
        tonemapShader = renderer.createFullScreenShader(code, 0, std::vector(1 ,renderer.textureSetLayout()),VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ZERO, false);
    }

    unsigned char white[4] = {255, 255, 255, 255};
    unsigned char black[4] = {0, 0, 0, 255};
    auto whiteTexture = renderer.createTexture(white, 1, 1, VK_FORMAT_R8G8B8A8_SRGB, 4, VK_SAMPLER_ADDRESS_MODE_REPEAT, VK_SAMPLER_ADDRESS_MODE_REPEAT);
    auto blackTexture = renderer.createTexture(black, 1, 1, VK_FORMAT_R8G8B8A8_SRGB, 4, VK_SAMPLER_ADDRESS_MODE_REPEAT, VK_SAMPLER_ADDRESS_MODE_REPEAT);
    auto starTexture = renderer.createTexture(ASSETS_DIR "/Textures/starmap_2020_16k.png");
    if (starTexture.descriptorSet == VK_NULL_HANDLE) {starTexture = blackTexture;}

    for (auto& body : bodies) {
        if (body.texturePath.empty()) continue;
        auto tex = renderer.createTexture(body.texturePath.c_str());
        if (tex.descriptorSet == VK_NULL_HANDLE) {tex = whiteTexture;}
        body.textureIndex = textures.size();
        textures.push_back(tex);
    }
    

    
    std::vector<Caelus::Textures::Texture> atmoODLUTs;
    std::vector<Caelus::Textures::Texture> atmoMultiscatterLUTs;
    std::vector<Caelus::Textures::Texture> atmoGroundTransmittanceLUTs;

    Caelus::Buffer atmoBuffer = renderer.createDynamicBuffer(sizeof(Caelus::AtmoUboConsts), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);

    {
        VkDescriptorBufferInfo bufferInfo{
            .buffer = atmoBuffer.handle,
            .offset = 0,
            .range = sizeof(Caelus::AtmoUboConsts),
        };

        VkWriteDescriptorSet descriptorSet{
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .pNext = nullptr,
            .dstSet = atmosphereUBO.binding(),
            .dstBinding = 0,
            .dstArrayElement = 0,
            .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
            .pBufferInfo = &bufferInfo,
        };

        vkUpdateDescriptorSets(renderer.context().device, 1, &descriptorSet, 0, nullptr);
    }
    
    updateAtmoUBO(bodies, renderer, atmoBuffer, atmosphereUBO, atmoODLUTs, atmoMultiscatterLUTs, atmoGroundTransmittanceLUTs);
    
    int followIndex = 3;


    Caelus::Buffer lineBuffer = renderer.createDynamicBuffer(64 * 1024 * sizeof(float) * 3, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    std::vector<float> lineVerts;
    struct OrbitRange { uint32_t first, count; };
    std::vector<OrbitRange> orbitRanges;
    
    // Uniform buffer - data that doesn't change per draw. Used since push constants don't guarantee more than 128 bytes of data.
    Caelus::Buffer OccluderBuffer = renderer.createDynamicBuffer(sizeof(OccluderConstants), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    
    VkDescriptorBufferInfo bufferInfo{
        .buffer = OccluderBuffer.handle,
        .offset = 0,
        .range = sizeof(OccluderConstants),
    };
    
    VkWriteDescriptorSet descriptorSet{
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .pNext = nullptr,
        .dstSet = renderer.occluderBuffer().binding(),
        .dstBinding = 0,
        .dstArrayElement = 0,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        .pBufferInfo = &bufferInfo,
    };
    
    vkUpdateDescriptorSets(renderer.context().device, 1, &descriptorSet, 0, nullptr);

    // Settings
    double time = 0, timeScale = 1, sunIntensity = 16.8;
    float EV = 15;
    std::string overlayText;
    float overlayTimer = 0.0f, starLuminance = 1.0f;
    bool drawOrbits = true, drawLabels = true;
    
    while (!glfwWindowShouldClose(window)) {
        lineVerts.clear();
        orbitRanges.clear();
        glfwPollEvents();

        ImGui_ImplVulkan_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        ImGui::DockSpaceOverViewport(0, nullptr, ImGuiDockNodeFlags_PassthruCentralNode);

        //! Has to after ImGui
        double mouseX, mouseY;
        Vector3 moveVector{.x = 0.0f, .y = 0.0f, .z = 0.0f};

        auto rmbDown = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
        if (rmbDown && !looking && !io.WantCaptureMouse) {
            glfwGetCursorPos(window, &mouseX, &mouseY);
            looking = true;
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
            lastX = mouseX;
            lastY = mouseY;
        } else if (rmbDown && looking && !io.WantCaptureMouse) {
            double deltaY, deltaX;
            glfwGetCursorPos(window, &mouseX, &mouseY);
            deltaX = mouseX - lastX;
            deltaY = mouseY - lastY;
            lastX = mouseX;
            lastY = mouseY;
            camera.LookAround(sensitivity * deltaY, sensitivity * -deltaX);
        } else if (!rmbDown && looking && !io.WantCaptureMouse) {
            looking = false;
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        }
        
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) { moveVector.y += 1.0; }
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) { moveVector.y -= 1.0; }
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) { moveVector.x += 1.0; }
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) { moveVector.x -= 1.0; }
        if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) { moveVector.z += 1.0; }
        if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) { moveVector.z -= 1.0; }
        if (moveVector.x != 0.0f || moveVector.y != 0.0f || moveVector.z != 0.0f) {
            moveVector = normalize(moveVector) * moveSpeed * io.DeltaTime;
            Matrix4x4 v = camera.GetView();
            Vector3 right = {v.m[0][0], v.m[1][0], v.m[2][0]};
            Vector3 forward = {-v.m[0][2], -v.m[1][2], -v.m[2][2]};
            Vector3 up = {0.0f, 1.0f, 0.0f};
            right = right * moveVector.x;
            forward = forward * moveVector.y;
            up = up * moveVector.z;
            moveVector = up + right + forward;

            camera.GetPosition() = {
                .x = camera.GetPosition().x + moveVector.x,
                .y = camera.GetPosition().y + moveVector.y,
                .z = camera.GetPosition().z + moveVector.z
            };
        }

        if (glfwGetKey(window, GLFW_KEY_O) == GLFW_PRESS) { camera.GetFov() *= powf(0.7f, io.DeltaTime); }
        if (glfwGetKey(window, GLFW_KEY_I) == GLFW_PRESS) { camera.GetFov() /= powf(0.7f, io.DeltaTime); }

        if (!io.WantCaptureMouse && io.MouseWheel != 0.0f) camera.GetDistance() *= pow(0.9, io.MouseWheel);

        
        static bool drawAtmoInspector = false, updateAtmoValues = false;
        if (ImGui::BeginMainMenuBar()) {
            if (ImGui::BeginMenu("Renderer")) {
                if (ImGui::BeginMenu("Clear Color")) {
                    ImGui::ColorPicker3("Clear Color", &clearColor[0]);
                    ImGui::EndMenu();
                }
                ImGui::DragFloat("Star Luminance", &starLuminance, 0.01f);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Camera")) {
                for (int i = 0; i < bodies.size(); i++) {
                    if (bodies[i].parent == Caelus::Body::noParent) { drawBodyTree(bodies, i, followIndex, camera); }
                }
                ImGui::DragFloat("Sensitivity", &sensitivity, 0.01f);
                ImGui::DragFloat("Exposure", &EV, 0.01f);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Simulation")) {
                ImGui::DragScalarN("TimeScale", ImGuiDataType_Double, &timeScale, 1, 0.01f);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("AtmosDebug")) {
                ImGui::DragScalarN("Sun Intensity", ImGuiDataType_Double, &sunIntensity, 1, 0.1f);
                
                
                ImGui::MenuItem("Atmosphere Inspector", nullptr, &drawAtmoInspector);
                
                ImGui::EndMenu();
            }
            
            if (ImGui::BeginMenu("UI")) {
                ImGui::Checkbox("Orbit Lines", &drawOrbits);
                ImGui::Checkbox("Planet Labels", &drawLabels);
                ImGui::EndMenu();
            }
            ImGui::EndMainMenuBar();
        }
        
        if (drawAtmoInspector) 
            if (Caelus::DrawAtmoInspector(bodies)) {
                updateAtmoValues = true;
            }
        
        if (ImGui::IsKeyPressed(ImGuiKey_Period, false)) {
            timeScale *= 10;
            overlayTimer = 2.0f;
            overlayText = "Time Warp: " + std::to_string((int)timeScale) + "x";
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Comma, false)) {
            timeScale /= 10; 
            overlayTimer = 2.0f;
            overlayText = "Time Warp: " + std::to_string((int)timeScale) + "x";
        }
        
        if (overlayTimer > 0.0f) {
            overlayTimer -= io.DeltaTime;
            
            float alpha = std::min(overlayTimer / 0.5f, 1.0f);
            
            ImFont* font = ImGui::GetFont();
            float size = 22.0f;
            ImVec2 textSize = font->CalcTextSizeA(size, FLT_MAX, 0.0f, overlayText.c_str());
            
            ImVec2 pos = {(io.DisplaySize.x - textSize.x) * 0.5f, 40.0f};
            ImGui::GetForegroundDrawList()->AddText(font, size, pos,
        IM_COL32(180, 220, 120, (int)(alpha * 255)), overlayText.c_str());
        }

        {
            ZoneScopedN("Orbit movement");
            for (auto& body : bodies) {
                if (body.orbit)
                    body.localPosition = Caelus::GetPositionFromOrbit(
                        body.orbit.value(), bodies[body.parent].gravParam.value(), time);
            }

            for (auto& body : bodies) {
                if (body.parent == Caelus::Body::noParent) body.worldPosition = body.localPosition;
                else body.worldPosition = bodies[body.parent].worldPosition + body.localPosition;
            }

            camera.Follow(bodies[followIndex].worldPosition + WorldPos{ bodies[followIndex].radius + 2, 0, 0});
        }
        const float aspect = static_cast<float>(renderer.swapChain().extent.width)
            / static_cast<float>(renderer.swapChain().extent.height);

        Caelus::FrameData frameData{
            .viewProj = camera.GetPerspective(aspect, 0.1f, 100.0f) * camera.GetView(),
            .camPos = camera.GetPosition(),
            .sunRenderPos = toRenderSpace(bodies[0].worldPosition, camera.GetPosition()),
            .res = {static_cast<int>(renderer.swapChain().extent.width), static_cast<int>(renderer.swapChain().extent.height)},
            .fov = camera.GetFov(),
            .exposure = 1.0f / (1.2f * powf(2, EV)),
        };

        if (drawOrbits || drawLabels) {
            ZoneScopedN("Orbit lines");
            ImDrawList* drawList = ImGui::GetForegroundDrawList();

            for (const auto& body : bodies) {
                bool drawPlanetData = true;
                bool drawOrbit = true;

                Vector3 renderPos = toRenderSpace(body.worldPosition, frameData.camPos);
                Vector4 clipPos = frameData.viewProj * Vector4(renderPos.x, renderPos.y, renderPos.z, 1.0f);
                if (clipPos.w <= 0.0f) drawPlanetData = false;

                float screenX = (clipPos.x / clipPos.w * 0.5f + 0.5f) * frameData.res[0];
                float screenY = (clipPos.y / clipPos.w * 0.5f + 0.5f) * frameData.res[1];

                if (body.parent != Caelus::Body::noParent) {
                    Vector3 parentRenderPos = toRenderSpace(bodies[body.parent].worldPosition, frameData.camPos);
                    Vector4 parentClipPos = frameData.viewProj * Vector4(parentRenderPos.x, parentRenderPos.y, parentRenderPos.z,
                                                               1.0f);
                    if (clipPos.w > 0.0f) {
                        float parentScreenX = (parentClipPos.x / parentClipPos.w * 0.5f + 0.5f) * frameData.res[0];
                        float parentScreenY = (parentClipPos.y / parentClipPos.w * 0.5f + 0.5f) * frameData.res[1];

                        if (std::abs(parentScreenX - screenX) < 10 && std::abs(parentScreenY - screenY) < 10) {
                            drawPlanetData = false;
                            drawOrbit = false;
                        }
                    }
                }

                if (body.orbit && drawOrbit && drawOrbits) {
                    Vector4 lastClip{};
                    
                    double n = sqrt(bodies[body.parent].gravParam.value() / (body.orbit.value().semiMajorAxis * body.orbit.value().semiMajorAxis * body.orbit.value().semiMajorAxis));
                    double planetM = fmod(body.orbit.value().meanAnomalyAtEpoch + n * time, 2 * std::numbers::pi);
                    double step = 2 * std::numbers::pi / Caelus::orbitLineResolution;
                    int k = floor(fmod(planetM - body.orbit.value().meanAnomalyAtEpoch + 2 * std::numbers::pi, 2 * std::numbers::pi) / step);
                    uint32_t first = lineVerts.size() / 3;
                    for (int i = 0; i <= body.orbitPoints.size(); i++) {
                        auto position = body.orbitPoints[i % body.orbitPoints.size()];
                        position += bodies[body.parent].worldPosition;
                        Vector3 orbitRenderPos = toRenderSpace(position, frameData.camPos);
                        lineVerts.push_back(orbitRenderPos.x); lineVerts.push_back(orbitRenderPos.y); lineVerts.push_back(orbitRenderPos.z);
                        
                        if (i == k) {
                            Vector3 planetRenderPos = toRenderSpace(body.worldPosition, frameData.camPos);
                            lineVerts.push_back(planetRenderPos.x); lineVerts.push_back(planetRenderPos.y); lineVerts.push_back(planetRenderPos.z);
                        }
                    }
                    orbitRanges.push_back({first, (uint32_t)(lineVerts.size() / 3) - first});
                }

                if (drawPlanetData && drawLabels) {
                    drawList->AddCircle({screenX, screenY}, 6.0f, IM_COL32(80, 150, 255, 255));
                    drawList->AddText({screenX, screenY - 8.0f}, IM_COL32_WHITE, body.name.c_str());
                }
            }
        }

        ImGui::Render();

        if (updateAtmoValues)
        {
            updateAtmoValues = false;
            updateAtmoUBO(bodies, renderer, atmoBuffer, atmosphereUBO, atmoODLUTs, atmoMultiscatterLUTs, atmoGroundTransmittanceLUTs);
        }

        VkCommandBuffer cmd = renderer.beginFrame(clearColor);
        if (cmd == VK_NULL_HANDLE) continue;
        
        memcpy(lineBuffer.mapped, lineVerts.data(), lineVerts.size() * sizeof(float));

        OccluderConstants occluderConstants{};
        occluderConstants.info[0] = 0;
        
        occluderConstants.sunPosInfo = {frameData.sunRenderPos.x, frameData.sunRenderPos.y, frameData.sunRenderPos.z, bodies[0].radius};
        
        {
            ZoneScopedN("Eclipse Culling");
            
            auto added = std::vector(bodies.size(), false);
            for (int i = 0; i < bodies.size(); i++) {
                const auto& body1 = bodies[i]; // Body which is being eclipsed
                if (body1.parent == Caelus::Body::noParent) continue;
                
                const auto sunAngSize = bodies[0].radius / length(body1.worldPosition);
                auto a = WorldPos{} - body1.worldPosition;
                
                for (int j = 0; j < bodies.size(); j++  ) {
                    if (added[j]) continue;
                    const auto& body2 = bodies[j]; // Body which is eclipsing
                    if (body2.parent == Caelus::Body::noParent) continue;
                    if (i == j ) continue;
                    
                    if (length(body1.worldPosition) < length(body2.worldPosition)) continue;
                    
                    
                    auto b = body2.worldPosition - body1.worldPosition;
                    
                    auto angOfSep = acos(dot(normalize(a), normalize(b)));
                    
                    double threshold;
                    
                    const auto bodyAngSize = bodies[j].radius / distance(body1.worldPosition, body2.worldPosition);
                    
                    if (body1.atmosphereParams.has_value()) threshold = asin((body1.radius + body1.atmosphereParams.value().atmosphereHeight) / distance(body1.worldPosition, body2.worldPosition));
                    else threshold = asin((body1.radius) / distance(body1.worldPosition, body2.worldPosition)) + sunAngSize + bodyAngSize;
                    if (threshold < angOfSep) continue;
                    
                    added[j] = true;
                    auto renderPos = toRenderSpace(body2.worldPosition, frameData.camPos);
                    occluderConstants.Occluders[occluderConstants.info[0]] = {renderPos.x, renderPos.y, renderPos.z, body2.radius};
                    occluderConstants.info[0]++;
                    if (occluderConstants.info[0] >= 28) break;
                }
            }
        }
        
        memcpy(OccluderBuffer.mapped, &occluderConstants, sizeof(OccluderConstants));
        
        VkDescriptorSet occDescriptorSet[1] = {renderer.occluderBuffer().binding()};
        
        vkCmdBindDescriptorSets(renderer.commandBuffer(), VK_PIPELINE_BIND_POINT_GRAPHICS, renderer.pipelineLayout(), 2, 1, occDescriptorSet, 0, nullptr);

        Caelus::Consts consts{};
        consts.res[0] = frameData.res[0];
        consts.res[1] = frameData.res[1];

        {
            ZoneScopedN("Skybox Rendering");
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, renderer.skyPipeline());
            Matrix4x4 model = ::scale(Vector3(1e13f, 1e13f, 1e13f));
            Matrix4x4 matrix = frameData.viewProj * model;
            
            for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) consts.matrix[i][j] = matrix.m[i][j];
            consts.bodyPosRadius = {0, 0, 0, 1e13f};
            consts.sunPosEmissive.w = 2;
            consts.E = frameData.exposure * starLuminance;
            VkDescriptorSet descriptors[2] = {starTexture.descriptorSet, whiteTexture.descriptorSet};
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, renderer.skyPipelineLayout(), 0, 2, descriptors, 0, nullptr);
            vkCmdPushConstants(cmd, renderer.skyPipelineLayout(),
                                   VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Caelus::Consts),
                                   &consts);
            Caelus::Renderer::drawMesh(cmd, cubeMesh);
        }
        {
            ZoneScopedN("Body Rendering");
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, renderer.pipeline());
            for (const Caelus::Body& body  : bodies) {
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
                
                const auto& tex = body.textureIndex != Caelus::Body::noParent ? textures[body.textureIndex] : whiteTexture;
                Caelus::Textures::Texture atmoTex;
                
                if (!body.atmosphereParams) atmoTex = whiteTexture;
                else atmoTex = atmoGroundTransmittanceLUTs[body.atmosphereResourseIndex];
                
                VkDescriptorSet descriptors[2] = {tex.descriptorSet, atmoTex.descriptorSet};                
                vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, renderer.pipelineLayout(), 0, 2, descriptors, 0, nullptr);
                
                vkCmdPushConstants(cmd, renderer.pipelineLayout(),
                                   VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Caelus::Consts),
                                   &consts);
                Caelus::Renderer::drawMesh(cmd, cubeMesh);
            }
        }
        {
            ZoneScopedN("OrbitLine Rendering");
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, renderer.linePipeline());
        
            VkDeviceSize lineOffset = 0;
            vkCmdBindVertexBuffers(cmd, 0, 1, &lineBuffer.handle, &lineOffset);
        
            Caelus::LineConsts lineConsts{};
            for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) lineConsts.viewProj[i][j] = frameData.viewProj.m[i][j];
            lineConsts.color = {1.0f, 1.0f, 1.0f, 0.4f};
            vkCmdPushConstants(cmd, renderer.linePipelineLayout(), VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(lineConsts), &lineConsts);
        
            for (const auto& r : orbitRanges)
                vkCmdDraw(cmd, r.count, 1, r.first, 0);
        }
        {
            ZoneScopedN("Atmosphere Rendering");
            for (auto& body : bodies) {
                if (!body.atmosphereParams) continue;
                auto& atmosphere = body.atmosphereParams.value();
                auto renderPos = toRenderSpace(body.worldPosition, frameData.camPos);


                {
                    VkDescriptorSet descSet[2] = {renderer.occluderBuffer().binding(), atmosphereUBO.binding()};
                    vkCmdBindDescriptorSets(renderer.commandBuffer(), VK_PIPELINE_BIND_POINT_GRAPHICS, atmosphereShader.layout, 2, 2, descSet, 0, nullptr);
                }
                
                Caelus::AtmosphereConstants atmoConsts{};
                atmoConsts.BodyPosition = renderPos;                    atmoConsts.FOV = frameData.fov;
                atmoConsts.SunPos = frameData.sunRenderPos;                       atmoConsts.E = GetBrightnessFromWorldPos(body.worldPosition, frameData.exposure);
                atmoConsts.camera = {camera.GetPitch(), camera.GetYaw()};
                atmoConsts.res = {static_cast<float>(frameData.res[0]), static_cast<float>(frameData.res[1])};
                atmoConsts.indx = body.atmosphereResourseIndex;

                renderer.DrawFullScreenShader(atmosphereShader, &atmoConsts, atmoODLUTs[body.atmosphereResourseIndex], atmoMultiscatterLUTs[body.atmosphereResourseIndex]);
            }
        }
        
        renderer.endScene();
        {
            renderer.DrawFullScreenShader(tonemapShader, &consts, renderer.hdrTexture());
        }
        ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), cmd);


        renderer.endFrame();
        time += io.DeltaTime * timeScale;
        FrameMark;
    }

    vkDeviceWaitIdle(renderer.context().device);

    // Clean everything

    renderer.destroyTexture(whiteTexture);
    renderer.destroyTexture(blackTexture);
    renderer.destroyTexture(starTexture);
    for (auto& tex : textures) renderer.destroyTexture(tex);
    for (auto& tex : atmoODLUTs) renderer.destroyTexture(tex);
    for (auto& tex : atmoGroundTransmittanceLUTs) renderer.destroyTexture(tex);
    for (auto& tex : atmoMultiscatterLUTs) renderer.destroyTexture(tex);

    renderer.destroyMesh(cubeMesh);
    renderer.destroyBuffer(lineBuffer);

    ImGui_ImplVulkan_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
