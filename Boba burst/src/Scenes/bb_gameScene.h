#pragma once

#include <string>
#include <glm/mat4x4.hpp>
#include "../VulkanContext/bb_vulkanContext.h"
#include "../DataStruct/bb_lightData.h"
#include "../Game/bb_gameManager.h"
#include "bb_scene.h"

class GameScene : public Scene
{
public:
    GameScene(VulkanContext &context);
    ~GameScene() override;
    void Update(double dt) override;
    void Draw(const DrawInfo &drawInfo) override;

private:
    struct Matrices
    {
        glm::mat4 worldViewProjMatrix;
        glm::mat4 worldMatrix;
    };

    void CreateAndUploadBuffer(
        const void *srcData,
        vk::DeviceSize size,
        vk::BufferUsageFlags usage,
        vk::UniqueBuffer &outBuffer,
        vk::UniqueDeviceMemory &outMemory);
    void CreateVertexBuffer();
    void CreateIndexBuffer();
    void CreatePipelineLayout();
    void CreatePipeline(
        vk::RenderPass renderPass,
        vk::UniquePipeline &pipeline,
        const std::string &vertPath,
        const std::string &fragPath,
        bool depthWrite,
        vk::FrontFace frontFace,
        uint32_t colorAttachmentCount = 1);

    VulkanContext &m_context;

    // Pour placer mon terrain devant ma caméra
    glm::vec3 m_center{0.0f};
    float m_scale = 1.0f;

    Matrices m_matrices = {};

    vk::UniqueBuffer m_vertexBuffer;
    vk::UniqueDeviceMemory m_vertexBufferMemory;

    vk::UniqueBuffer m_indexBuffer;
    vk::UniqueDeviceMemory m_indexBufferMemory;

    vk::UniquePipelineLayout m_pipelineLayout;
    vk::UniquePipeline m_gBufferPipeline;
    vk::UniquePipeline m_pipeline;
    vk::UniquePipeline m_skyboxPipeline;

    vk::UniquePipeline m_shadowPipeline;
    vk::UniquePipelineLayout m_shadowPipelineLayout;

    void CreateShadowPipeline(vk::RenderPass renderPass);

    // ---------- Données pour les textures ----------
    void CreateTextureResources();
    void SendTextureToGPU(Texture &tex);

    vk::UniqueDescriptorPool m_textureDescriptorPool;
    vk::UniqueDescriptorSetLayout m_textureDescriptorSetLayout;
};