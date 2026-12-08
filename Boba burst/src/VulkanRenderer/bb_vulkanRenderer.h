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
		uint32_t framebufferHeight) const;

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
		glm::mat4 lightSpaceMatrix{1.0f};
	};

	struct BloomParams
	{
		glm::vec2 texelSize{1.0f / 1280.0f, 1.0f / 720.0f};
		float threshold = 0.85f;
		float intensity = 0.75f;
	};

	struct BloomBlurPushConstants
	{
		glm::vec2 direction;
		float padding0 = 0.0f;
		float padding1 = 0.0f;
	};

	struct ShadowMap
	{
		vk::UniqueImage image;
		vk::UniqueDeviceMemory memory;
		vk::UniqueImageView view;
		vk::UniqueSampler sampler;

		vk::UniqueRenderPass renderPass;
		vk::UniqueFramebuffer framebuffer;

		vk::UniqueDescriptorSetLayout descriptorSetLayout;
		vk::UniqueDescriptorPool descriptorPool;
		vk::DescriptorSet descriptorSet{};

		vk::UniquePipelineLayout pipelineLayout;
		vk::UniquePipeline pipeline;

		glm::mat4 lightSpaceMatrix{1.0f};

		uint32_t resolution = 2048;
	};

	void CreatePerFrameInfo();
	void CreateDepthbuffer();
	void CreateGBuffer();
	void DestroyGBuffer();
	void CreateBloomResources();
	void DestroyBloomResources();
	void CreateRenderPass();
	void CreateFramebuffers();
	void CreateLightingResources();
	void UpdateLightingDescriptorSet();
	void UpdateBloomDescriptorSets();

	void RecreateSwapChain();

	void SetCameraPosition(const glm::vec3 &cameraPosition);

	void CreateShadowResources();
	void CreateShadowImage();
	void CreateShadowRenderPass();
	void CreateShadowFramebuffer();

	void RenderShadowMap(vk::CommandBuffer cmd);

	void UpdateLightSpaceMatrix();

	std::unique_ptr<UIRenderer> m_uiRenderer;
	VulkanContext &m_context;

	// Ressources de profondeur et G-Buffer
	vk::UniqueImage m_depthbufferImage;
	vk::UniqueDeviceMemory m_depthbufferImageMemory;
	vk::UniqueImageView m_depthbufferImageView;

	GBuffer m_gBuffer;
	vk::UniqueSampler m_gBufferSampler;

	// Ressources intermédiaires Scène HDR + Bloom
	GBufferAttachment m_sceneColor;
	GBufferAttachment m_bloomBright;
	GBufferAttachment m_bloomBlurH;
	GBufferAttachment m_bloomBlurV;
	vk::UniqueSampler m_bloomSampler;

	BloomParams m_bloomParams{};

	// Render passes et Framebuffers
	vk::UniqueRenderPass m_gBufferRenderPass;
	vk::UniqueRenderPass m_sceneColorRenderPass;
	vk::UniqueRenderPass m_bloomPostRenderPass;
	vk::UniqueRenderPass m_lightingRenderPass;

	vk::UniqueFramebuffer m_gBufferFramebuffer;
	vk::UniqueFramebuffer m_sceneColorFramebuffer;
	vk::UniqueFramebuffer m_bloomBrightFramebuffer;
	vk::UniqueFramebuffer m_bloomBlurHFramebuffer;
	vk::UniqueFramebuffer m_bloomBlurVFramebuffer;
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

	// Pipelines et descriptors du Bloom (Extract, Blur H/V, Composite)
	vk::UniqueDescriptorSetLayout m_singleTexDescriptorSetLayout;
	vk::UniqueDescriptorSetLayout m_compositeDescriptorSetLayout;
	vk::UniqueDescriptorPool m_bloomDescriptorPool;

	vk::DescriptorSet m_bloomExtractDescriptorSet{};
	vk::DescriptorSet m_bloomBlurHDescriptorSet{};
	vk::DescriptorSet m_bloomBlurVDescriptorSet{};
	vk::DescriptorSet m_bloomCompositeDescriptorSet{};

	vk::UniquePipelineLayout m_bloomExtractPipelineLayout;
	vk::UniquePipeline m_bloomExtractPipeline;

	vk::UniquePipelineLayout m_bloomBlurPipelineLayout;
	vk::UniquePipeline m_bloomBlurPipeline;

	vk::UniquePipelineLayout m_bloomCompositePipelineLayout;
	vk::UniquePipeline m_bloomCompositePipeline;

	std::array<SWAPCHAIN_SEMAPAIR, 5> m_swapChainSemaPairs;
	int m_currentSwapChainSemaPair = 0;

	std::array<PerFrameInfo, 2> m_perFrameInfos;
	int m_currentFrameIndex = 0;
	uint32_t m_currentSwapChainImageIndex = -1;

	std::shared_ptr<Scene> m_scene;

	ShadowMap m_shadowMap;
};