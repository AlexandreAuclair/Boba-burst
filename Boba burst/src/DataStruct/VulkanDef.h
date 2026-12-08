#pragma once

#include <vulkan/vulkan.hpp>

enum class RenderPhase
{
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
    RenderPhase phase{RenderPhase::GBuffer};
};