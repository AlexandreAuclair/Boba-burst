#pragma once

#include <vulkan/vulkan.hpp>
#include <glm/glm.hpp>

enum class RenderPhase
{
    GBuffer,
    Lighting,
    ForwardUnlit,
    BloomExtract,
    BloomBlur,
    BloomComposite,
    Shadow
};

struct DrawInfo
{
    vk::CommandBuffer commandBuffer{};
    vk::RenderPass renderPass{};
    uint32_t subpass{0};
    RenderPhase phase{RenderPhase::GBuffer};
    glm::mat4 lightSpaceMatrix{1.0f};
};