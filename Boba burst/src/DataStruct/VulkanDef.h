#pragma once

#include <vulkan/vulkan.hpp>
#include <glm/glm.hpp>

enum class RenderPhase
{
    ShadowMap,
    GBuffer,
    Lighting,
    ForwardUnlit,
    BloomExtract,
    BloomBlur,
    BloomComposite
};

struct DrawInfo
{
    vk::CommandBuffer commandBuffer{};
    vk::RenderPass renderPass{};
    uint32_t subpass{0};
    RenderPhase phase{RenderPhase::ShadowMap};

    glm::mat4 lightViewMatrix{1.0f};
    glm::mat4 lightProjectionMatrix{1.0f};
};