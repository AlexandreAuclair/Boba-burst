#pragma once

#include <array>
#include <cstring>
#include <memory>
#include <vector>

#include "../Scenes/bb_scene.h"
#include "../VulkanContext/bb_vulkanContext.h"
#include "../UIRenderer/UIRenderer.h"
#include "../UIRenderer/PauseMenuGeometry.h"
#include "../Game/bb_gameManager.h"
#include <glm/glm.hpp>

class VulkanRenderer
{
public:
	VulkanRenderer(VulkanContext &);
	VulkanRenderer(VulkanRenderer &&) = delete;

	VulkanRenderer &operator=(VulkanRenderer &&) = delete;

	void SetScene(std::shared_ptr<Scene>);

	void Draw(UIScreen menu);
	void BeginFrame();
	void EndFrame();

	UIPushConstants GetPauseMenuSize(
		uint32_t framebufferWidth,
		uint32_t framebufferHeight
	) const;

private:
	struct PerFrameInfo
	{
		vk::UniqueFence doneFence;
		vk::UniqueCommandBuffer commandBuffer;
	};

	struct SWAPCHAIN_SEMAPAIR
	{
		vk::UniqueSemaphore imageAcquireSema;
		vk::UniqueSemaphore renderCompleteSema;
	};

	struct GBufferAttachment
	{
		vk::UniqueImage image;
		vk::UniqueDeviceMemory memory;
		vk::UniqueImageView view;
	};

	struct GBuffer
	{
		GBufferAttachment albedo;
		GBufferAttachment normal;
		GBufferAttachment position;
	};

	struct DeferredLightUBO
	{
		glm::vec4 direction{glm::normalize(glm::vec3(-1.0f, -1.0f, -1.0f)), 0.0f};
		glm::vec4 color{1.0f, 1.0f, 1.0f, 0.0f};
		glm::vec4 cameraPosition{0.0f, 2.0f, 5.0f, 1.0f};
	};

	void CreatePerFrameInfo();
	void CreateDepthbuffer();
	void CreateGBuffer();
	void DestroyGBuffer();
	void CreateRenderPass();
	void CreateFramebuffers();
	void CreateLightingResources();
	void UpdateLightingDescriptorSet();

	void RecreateSwapChain();

	void SetCameraPosition(const glm::vec3 &cameraPosition);

	std::unique_ptr<UIRenderer> m_uiRenderer;
	VulkanContext &m_context;

	// Ressources de profondeur et G-Buffer
	vk::UniqueImage m_depthbufferImage;
	vk::UniqueDeviceMemory m_depthbufferImageMemory;
	vk::UniqueImageView m_depthbufferImageView;

	GBuffer m_gBuffer;
	vk::UniqueSampler m_gBufferSampler;

	// Render passes et Framebuffers
	vk::UniqueRenderPass m_gBufferRenderPass;
	vk::UniqueRenderPass m_lightingRenderPass;
	vk::UniqueFramebuffer m_gBufferFramebuffer;
	std::vector<vk::UniqueFramebuffer> m_swapChainFramebuffers;

	// Pipeline et ressources de la passe d'éclairage (Deferred Lighting)
	DeferredLightUBO m_lightData{};
	vk::UniqueBuffer m_lightUniformBuffer;
	vk::UniqueDeviceMemory m_lightUniformMemory;
	void *m_lightUniformMapped = nullptr;

	vk::UniqueDescriptorSetLayout m_lightingDescriptorSetLayout;
	vk::UniqueDescriptorPool m_lightingDescriptorPool;
	vk::DescriptorSet m_lightingDescriptorSet{};
	vk::UniquePipelineLayout m_lightingPipelineLayout;
	vk::UniquePipeline m_lightingPipeline;

	std::array<SWAPCHAIN_SEMAPAIR, 5> m_swapChainSemaPairs;
	int m_currentSwapChainSemaPair = 0;

	std::array<PerFrameInfo, 2> m_perFrameInfos;
	int m_currentFrameIndex = 0;
	uint32_t m_currentSwapChainImageIndex = -1;

	std::shared_ptr<Scene> m_scene;
};