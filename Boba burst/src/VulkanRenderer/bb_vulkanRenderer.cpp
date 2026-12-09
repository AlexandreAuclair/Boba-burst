#include "bb_vulkanRenderer.h"
#include <cassert>

VulkanRenderer::VulkanRenderer(VulkanContext &context)
	: m_context(context)
{
	CreateDepthbuffer();
	CreateGBuffer();
	CreateRenderPass();
	CreateShadowResources();
	CreateBloomResources();
	UpdateBloomDescriptorSets();
	CreateLightingResources();
	UpdateLightingDescriptorSet();

	// Le render pass final (swapchain) existe ici : on peut construire le pipeline UI
	m_uiRenderer = std::make_unique<UIRenderer>(m_context, *m_lightingRenderPass);

	CreateFramebuffers();
	CreatePerFrameInfo();

	for (auto &semaPair : m_swapChainSemaPairs)
	{
		semaPair.imageAcquireSema = context.GetDevice().createSemaphoreUnique({});
		semaPair.renderCompleteSema = context.GetDevice().createSemaphoreUnique({});
	}
}
UIPushConstants VulkanRenderer::GetPauseMenuSize(uint32_t framebufferWidth, uint32_t framebufferHeight) const
{
	if (!m_uiRenderer)
		return {};

	return m_uiRenderer->GetPauseMenuSize(framebufferWidth, framebufferHeight);
}

// =========================================================================
// 1. G-BUFFER (Albedo + Normal + Position)
// =========================================================================
void VulkanRenderer::DestroyGBuffer()
{
	m_gBuffer.position.view.reset();
	m_gBuffer.position.memory.reset();
	m_gBuffer.position.image.reset();

	m_gBuffer.normal.view.reset();
	m_gBuffer.normal.memory.reset();
	m_gBuffer.normal.image.reset();

	m_gBuffer.albedo.view.reset();
	m_gBuffer.albedo.memory.reset();
	m_gBuffer.albedo.image.reset();
}

void VulkanRenderer::CreateGBuffer()
{
	DestroyGBuffer();

	auto device = m_context.GetDevice();
	auto surfaceExtents = m_context.GetSurfaceExtents();

	auto createAttachment = [&](GBufferAttachment &att, vk::Format format)
	{
		vk::ImageCreateInfo imageCreateInfo{};
		imageCreateInfo.setImageType(vk::ImageType::e2D);
		imageCreateInfo.setFormat(format);
		imageCreateInfo.setExtent({surfaceExtents.width, surfaceExtents.height, 1});
		imageCreateInfo.setMipLevels(1);
		imageCreateInfo.setArrayLayers(1);
		imageCreateInfo.setSamples(vk::SampleCountFlagBits::e1);
		imageCreateInfo.setTiling(vk::ImageTiling::eOptimal);
		imageCreateInfo.setUsage(
			vk::ImageUsageFlagBits::eColorAttachment |
			vk::ImageUsageFlagBits::eSampled);
		imageCreateInfo.setInitialLayout(vk::ImageLayout::eUndefined);

		att.image = device.createImageUnique(imageCreateInfo);

		auto memoryReqs = device.getImageMemoryRequirements(*att.image);
		uint32_t memoryTypeIndex = m_context.GetMemoryTypeIndex(
			memoryReqs.memoryTypeBits,
			vk::MemoryPropertyFlagBits::eDeviceLocal);
		assert(memoryTypeIndex != static_cast<uint32_t>(-1));

		vk::MemoryAllocateInfo memoryAllocateInfo{};
		memoryAllocateInfo.setAllocationSize(memoryReqs.size);
		memoryAllocateInfo.setMemoryTypeIndex(memoryTypeIndex);

		att.memory = device.allocateMemoryUnique(memoryAllocateInfo);
		device.bindImageMemory(*att.image, *att.memory, 0);

		vk::ImageViewCreateInfo imageViewCreateInfo{};
		imageViewCreateInfo.setViewType(vk::ImageViewType::e2D);
		imageViewCreateInfo.setImage(*att.image);
		imageViewCreateInfo.setFormat(format);
		imageViewCreateInfo.setSubresourceRange({vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1});

		att.view = device.createImageViewUnique(imageViewCreateInfo);
	};

	createAttachment(m_gBuffer.albedo, vk::Format::eR8G8B8A8Srgb);
	createAttachment(m_gBuffer.normal, vk::Format::eR16G16B16A16Sfloat);
	createAttachment(m_gBuffer.position, vk::Format::eR16G16B16A16Sfloat);

	if (!m_gBufferSampler)
	{
		vk::SamplerCreateInfo samplerInfo{};
		samplerInfo.setMagFilter(vk::Filter::eNearest);
		samplerInfo.setMinFilter(vk::Filter::eNearest);
		samplerInfo.setMipmapMode(vk::SamplerMipmapMode::eNearest);
		samplerInfo.setAddressModeU(vk::SamplerAddressMode::eClampToEdge);
		samplerInfo.setAddressModeV(vk::SamplerAddressMode::eClampToEdge);
		samplerInfo.setAddressModeW(vk::SamplerAddressMode::eClampToEdge);
		m_gBufferSampler = device.createSamplerUnique(samplerInfo);
	}
}

// =========================================================================
// 2. RENDER PASSES (Passe 1 : G-Buffer | Passe 2 : Lighting + UI)
// =========================================================================
void VulkanRenderer::CreateRenderPass()
{
	auto device = m_context.GetDevice();
	auto swapChainFormat = m_context.GetSwapChainImageFormat();

	// -----------------------------------------------------------------
	// 1. RenderPass G-Buffer (Albedo + Normal + Position + Depth)
	// -----------------------------------------------------------------
	{
		std::array<vk::AttachmentDescription, 4> attachments{};

		// 0: Albedo
		attachments[0].setFormat(vk::Format::eR8G8B8A8Srgb);
		attachments[0].setSamples(vk::SampleCountFlagBits::e1);
		attachments[0].setLoadOp(vk::AttachmentLoadOp::eClear);
		attachments[0].setStoreOp(vk::AttachmentStoreOp::eStore);
		attachments[0].setStencilLoadOp(vk::AttachmentLoadOp::eDontCare);
		attachments[0].setStencilStoreOp(vk::AttachmentStoreOp::eDontCare);
		attachments[0].setInitialLayout(vk::ImageLayout::eUndefined);
		attachments[0].setFinalLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

		// 1: Normal
		attachments[1].setFormat(vk::Format::eR16G16B16A16Sfloat);
		attachments[1].setSamples(vk::SampleCountFlagBits::e1);
		attachments[1].setLoadOp(vk::AttachmentLoadOp::eClear);
		attachments[1].setStoreOp(vk::AttachmentStoreOp::eStore);
		attachments[1].setStencilLoadOp(vk::AttachmentLoadOp::eDontCare);
		attachments[1].setStencilStoreOp(vk::AttachmentStoreOp::eDontCare);
		attachments[1].setInitialLayout(vk::ImageLayout::eUndefined);
		attachments[1].setFinalLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

		// 2: Position
		attachments[2].setFormat(vk::Format::eR16G16B16A16Sfloat);
		attachments[2].setSamples(vk::SampleCountFlagBits::e1);
		attachments[2].setLoadOp(vk::AttachmentLoadOp::eClear);
		attachments[2].setStoreOp(vk::AttachmentStoreOp::eStore);
		attachments[2].setStencilLoadOp(vk::AttachmentLoadOp::eDontCare);
		attachments[2].setStencilStoreOp(vk::AttachmentStoreOp::eDontCare);
		attachments[2].setInitialLayout(vk::ImageLayout::eUndefined);
		attachments[2].setFinalLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

		// 3: Depth
		attachments[3].setFormat(vk::Format::eD32Sfloat);
		attachments[3].setSamples(vk::SampleCountFlagBits::e1);
		attachments[3].setLoadOp(vk::AttachmentLoadOp::eClear);
		attachments[3].setStoreOp(vk::AttachmentStoreOp::eDontCare);
		attachments[3].setStencilLoadOp(vk::AttachmentLoadOp::eDontCare);
		attachments[3].setStencilStoreOp(vk::AttachmentStoreOp::eDontCare);
		attachments[3].setInitialLayout(vk::ImageLayout::eUndefined);
		attachments[3].setFinalLayout(vk::ImageLayout::eDepthStencilAttachmentOptimal);

		std::array<vk::AttachmentReference, 3> colorRefs = {
			vk::AttachmentReference{0, vk::ImageLayout::eColorAttachmentOptimal},
			vk::AttachmentReference{1, vk::ImageLayout::eColorAttachmentOptimal},
			vk::AttachmentReference{2, vk::ImageLayout::eColorAttachmentOptimal}};
		vk::AttachmentReference depthRef{3, vk::ImageLayout::eDepthStencilAttachmentOptimal};

		vk::SubpassDescription subpass{};
		subpass.setPipelineBindPoint(vk::PipelineBindPoint::eGraphics);
		subpass.setColorAttachments(colorRefs);
		subpass.setPDepthStencilAttachment(&depthRef);

		std::array<vk::SubpassDependency, 2> deps{};
		deps[0].setSrcSubpass(VK_SUBPASS_EXTERNAL);
		deps[0].setDstSubpass(0);
		deps[0].setSrcStageMask(vk::PipelineStageFlagBits::eFragmentShader);
		deps[0].setDstStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eEarlyFragmentTests);
		deps[0].setSrcAccessMask(vk::AccessFlagBits::eShaderRead);
		deps[0].setDstAccessMask(vk::AccessFlagBits::eColorAttachmentWrite | vk::AccessFlagBits::eDepthStencilAttachmentWrite);
		deps[0].setDependencyFlags(vk::DependencyFlagBits::eByRegion);

		deps[1].setSrcSubpass(0);
		deps[1].setDstSubpass(VK_SUBPASS_EXTERNAL);
		deps[1].setSrcStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eLateFragmentTests);
		deps[1].setDstStageMask(vk::PipelineStageFlagBits::eFragmentShader);
		deps[1].setSrcAccessMask(vk::AccessFlagBits::eColorAttachmentWrite | vk::AccessFlagBits::eDepthStencilAttachmentWrite);
		deps[1].setDstAccessMask(vk::AccessFlagBits::eShaderRead);
		deps[1].setDependencyFlags(vk::DependencyFlagBits::eByRegion);

		vk::RenderPassCreateInfo rpInfo{};
		rpInfo.setAttachments(attachments);
		rpInfo.setSubpasses(subpass);
		rpInfo.setDependencies(deps);

		m_gBufferRenderPass = device.createRenderPassUnique(rpInfo);
	}

	// -----------------------------------------------------------------
	// 2. RenderPass Scène HDR (m_sceneColor : éclairage + skybox)
	// -----------------------------------------------------------------
	{
		vk::AttachmentDescription colorAtt{};
		colorAtt.setFormat(vk::Format::eR16G16B16A16Sfloat);
		colorAtt.setSamples(vk::SampleCountFlagBits::e1);
		colorAtt.setLoadOp(vk::AttachmentLoadOp::eClear);
		colorAtt.setStoreOp(vk::AttachmentStoreOp::eStore);
		colorAtt.setStencilLoadOp(vk::AttachmentLoadOp::eDontCare);
		colorAtt.setStencilStoreOp(vk::AttachmentStoreOp::eDontCare);
		colorAtt.setInitialLayout(vk::ImageLayout::eUndefined);
		colorAtt.setFinalLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

		vk::AttachmentReference colorRef{0, vk::ImageLayout::eColorAttachmentOptimal};

		vk::SubpassDescription subpass{};
		subpass.setPipelineBindPoint(vk::PipelineBindPoint::eGraphics);
		subpass.setColorAttachments(colorRef);

		std::array<vk::SubpassDependency, 2> deps{};
		deps[0].setSrcSubpass(VK_SUBPASS_EXTERNAL);
		deps[0].setDstSubpass(0);
		deps[0].setSrcStageMask(vk::PipelineStageFlagBits::eFragmentShader);
		deps[0].setDstStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput);
		deps[0].setSrcAccessMask(vk::AccessFlagBits::eShaderRead);
		deps[0].setDstAccessMask(vk::AccessFlagBits::eColorAttachmentWrite);
		deps[0].setDependencyFlags(vk::DependencyFlagBits::eByRegion);

		deps[1].setSrcSubpass(0);
		deps[1].setDstSubpass(VK_SUBPASS_EXTERNAL);
		deps[1].setSrcStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput);
		deps[1].setDstStageMask(vk::PipelineStageFlagBits::eFragmentShader);
		deps[1].setSrcAccessMask(vk::AccessFlagBits::eColorAttachmentWrite);
		deps[1].setDstAccessMask(vk::AccessFlagBits::eShaderRead);
		deps[1].setDependencyFlags(vk::DependencyFlagBits::eByRegion);

		vk::RenderPassCreateInfo rpInfo{};
		rpInfo.setAttachments(colorAtt);
		rpInfo.setSubpasses(subpass);
		rpInfo.setDependencies(deps);

		m_sceneColorRenderPass = device.createRenderPassUnique(rpInfo);
	}

	// -----------------------------------------------------------------
	// 3. RenderPass Post-Bloom (extract / blurH / blurV -> sampled ensuite)
	// -----------------------------------------------------------------
	{
		vk::AttachmentDescription colorAtt{};
		colorAtt.setFormat(vk::Format::eR16G16B16A16Sfloat);
		colorAtt.setSamples(vk::SampleCountFlagBits::e1);
		colorAtt.setLoadOp(vk::AttachmentLoadOp::eClear);
		colorAtt.setStoreOp(vk::AttachmentStoreOp::eStore);
		colorAtt.setStencilLoadOp(vk::AttachmentLoadOp::eDontCare);
		colorAtt.setStencilStoreOp(vk::AttachmentStoreOp::eDontCare);
		colorAtt.setInitialLayout(vk::ImageLayout::eUndefined);
		colorAtt.setFinalLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

		vk::AttachmentReference colorRef{0, vk::ImageLayout::eColorAttachmentOptimal};

		vk::SubpassDescription subpass{};
		subpass.setPipelineBindPoint(vk::PipelineBindPoint::eGraphics);
		subpass.setColorAttachments(colorRef);

		std::array<vk::SubpassDependency, 2> deps{};
		deps[0].setSrcSubpass(VK_SUBPASS_EXTERNAL);
		deps[0].setDstSubpass(0);
		deps[0].setSrcStageMask(vk::PipelineStageFlagBits::eFragmentShader);
		deps[0].setDstStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput);
		deps[0].setSrcAccessMask(vk::AccessFlagBits::eShaderRead);
		deps[0].setDstAccessMask(vk::AccessFlagBits::eColorAttachmentWrite);
		deps[0].setDependencyFlags(vk::DependencyFlagBits::eByRegion);

		deps[1].setSrcSubpass(0);
		deps[1].setDstSubpass(VK_SUBPASS_EXTERNAL);
		deps[1].setSrcStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput);
		deps[1].setDstStageMask(vk::PipelineStageFlagBits::eFragmentShader);
		deps[1].setSrcAccessMask(vk::AccessFlagBits::eColorAttachmentWrite);
		deps[1].setDstAccessMask(vk::AccessFlagBits::eShaderRead);
		deps[1].setDependencyFlags(vk::DependencyFlagBits::eByRegion);

		vk::RenderPassCreateInfo rpInfo{};
		rpInfo.setAttachments(colorAtt);
		rpInfo.setSubpasses(subpass);
		rpInfo.setDependencies(deps);

		m_bloomPostRenderPass = device.createRenderPassUnique(rpInfo);
	}

	// -----------------------------------------------------------------
	// 4. RenderPass Final Swapchain (Composite Bloom + UI -> Present)
	// -----------------------------------------------------------------
	{
		vk::AttachmentDescription colorAtt{};
		colorAtt.setFormat(swapChainFormat);
		colorAtt.setSamples(vk::SampleCountFlagBits::e1);
		colorAtt.setLoadOp(vk::AttachmentLoadOp::eClear);
		colorAtt.setStoreOp(vk::AttachmentStoreOp::eStore);
		colorAtt.setStencilLoadOp(vk::AttachmentLoadOp::eDontCare);
		colorAtt.setStencilStoreOp(vk::AttachmentStoreOp::eDontCare);
		colorAtt.setInitialLayout(vk::ImageLayout::eUndefined);
		colorAtt.setFinalLayout(vk::ImageLayout::ePresentSrcKHR);

		vk::AttachmentReference colorRef{0, vk::ImageLayout::eColorAttachmentOptimal};

		vk::SubpassDescription subpass{};
		subpass.setPipelineBindPoint(vk::PipelineBindPoint::eGraphics);
		subpass.setColorAttachments(colorRef);

		std::array<vk::SubpassDependency, 2> deps{};
		deps[0].setSrcSubpass(VK_SUBPASS_EXTERNAL);
		deps[0].setDstSubpass(0);
		deps[0].setSrcStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput);
		deps[0].setDstStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput);
		deps[0].setSrcAccessMask({});
		deps[0].setDstAccessMask(vk::AccessFlagBits::eColorAttachmentWrite);

		deps[1].setSrcSubpass(0);
		deps[1].setDstSubpass(VK_SUBPASS_EXTERNAL);
		deps[1].setSrcStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput);
		deps[1].setDstStageMask(vk::PipelineStageFlagBits::eBottomOfPipe);
		deps[1].setSrcAccessMask(vk::AccessFlagBits::eColorAttachmentWrite);
		deps[1].setDstAccessMask({});

		vk::RenderPassCreateInfo rpInfo{};
		rpInfo.setAttachments(colorAtt);
		rpInfo.setSubpasses(subpass);
		rpInfo.setDependencies(deps);

		m_lightingRenderPass = device.createRenderPassUnique(rpInfo);
	}
}
// =========================================================================
// 3. FRAMEBUFFERS (1 Framebuffer G-Buffer + N Framebuffers Swapchain)
// =========================================================================
void VulkanRenderer::CreateFramebuffers()
{
	auto device = m_context.GetDevice();
	auto surfaceExtents = m_context.GetSurfaceExtents();

	// 1. Framebuffer hors-écran pour la passe G-Buffer
	{
		std::array<vk::ImageView, 4> gAttachments = {
			*m_gBuffer.albedo.view,
			*m_gBuffer.normal.view,
			*m_gBuffer.position.view,
			*m_depthbufferImageView};

		vk::FramebufferCreateInfo fbInfo{};
		fbInfo.setRenderPass(*m_gBufferRenderPass);
		fbInfo.setAttachments(gAttachments);
		fbInfo.setWidth(surfaceExtents.width);
		fbInfo.setHeight(surfaceExtents.height);
		fbInfo.setLayers(1);

		m_gBufferFramebuffer = device.createFramebufferUnique(fbInfo);
	}

	// 2. Framebuffers de la swapchain pour la passe d'éclairage et l'UI
	{
		auto swapChainImageViews = m_context.GetSwapChainImageViews();
		m_swapChainFramebuffers.resize(swapChainImageViews.size());

		for (size_t i = 0; i < swapChainImageViews.size(); i++)
		{
			std::array<vk::ImageView, 1> attachments = {*swapChainImageViews[i]};

			vk::FramebufferCreateInfo fbInfo{};
			fbInfo.setRenderPass(*m_lightingRenderPass);
			fbInfo.setAttachments(attachments);
			fbInfo.setWidth(surfaceExtents.width);
			fbInfo.setHeight(surfaceExtents.height);
			fbInfo.setLayers(1);

			m_swapChainFramebuffers[i] = device.createFramebufferUnique(fbInfo);
		}
	}

	// bloom
	auto extents = m_context.GetSurfaceExtents();

	auto makeSingleFb = [&](vk::RenderPass rp, vk::ImageView view)
	{
		vk::FramebufferCreateInfo fbInfo{};
		fbInfo.setRenderPass(rp);
		fbInfo.setAttachments(view);
		fbInfo.setWidth(extents.width);
		fbInfo.setHeight(extents.height);
		fbInfo.setLayers(1);
		return m_context.GetDevice().createFramebufferUnique(fbInfo);
	};

	m_sceneColorFramebuffer = makeSingleFb(*m_sceneColorRenderPass, *m_sceneColor.view);
	m_bloomBrightFramebuffer = makeSingleFb(*m_bloomPostRenderPass, *m_bloomBright.view);
	m_bloomBlurHFramebuffer = makeSingleFb(*m_bloomPostRenderPass, *m_bloomBlurH.view);
	m_bloomBlurVFramebuffer = makeSingleFb(*m_bloomPostRenderPass, *m_bloomBlurV.view);
}

// =========================================================================
// 4. RESSOURCES DE LA PASSE D'ÉCLAIRAGE (Pipeline plein écran + Descriptors)
// =========================================================================
void VulkanRenderer::CreateLightingResources()
{
	auto device = m_context.GetDevice();

	// --- 1. Uniform Buffer pour la lumière ---
	vk::DeviceSize uboSize = sizeof(DeferredLightUBO);
	vk::BufferCreateInfo bufferInfo{};
	bufferInfo.setSize(uboSize);
	bufferInfo.setUsage(vk::BufferUsageFlagBits::eUniformBuffer);
	m_lightUniformBuffer = device.createBufferUnique(bufferInfo);

	auto memReqs = device.getBufferMemoryRequirements(*m_lightUniformBuffer);
	uint32_t memIdx = m_context.GetMemoryTypeIndex(
		memReqs.memoryTypeBits,
		vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
	assert(memIdx != static_cast<uint32_t>(-1));

	vk::MemoryAllocateInfo allocInfo{};
	allocInfo.setAllocationSize(memReqs.size);
	allocInfo.setMemoryTypeIndex(memIdx);
	m_lightUniformMemory = device.allocateMemoryUnique(allocInfo);
	device.bindBufferMemory(*m_lightUniformBuffer, *m_lightUniformMemory, 0);

	m_lightUniformMapped = device.mapMemory(*m_lightUniformMemory, 0, uboSize);
	std::memcpy(m_lightUniformMapped, &m_lightData, sizeof(DeferredLightUBO));

	// --- 2. Descriptor Set Layout (0: Albedo, 1: Normal, 2: Position, 3: LightUBO, 4: Shadow map) ---
	std::array<vk::DescriptorSetLayoutBinding, 5> bindings{};
	for (uint32_t i = 0; i < 3; i++)
	{
		bindings[i].setBinding(i);
		bindings[i].setDescriptorType(vk::DescriptorType::eCombinedImageSampler);
		bindings[i].setDescriptorCount(1);
		bindings[i].setStageFlags(vk::ShaderStageFlagBits::eFragment);
	}
	bindings[3].setBinding(3);
	bindings[3].setDescriptorType(vk::DescriptorType::eUniformBuffer);
	bindings[3].setDescriptorCount(1);
	bindings[3].setStageFlags(vk::ShaderStageFlagBits::eFragment);

	// Binding 4: Shadow map
	bindings[4].setBinding(4);
	bindings[4].setDescriptorType(
		vk::DescriptorType::eCombinedImageSampler);
	bindings[4].setDescriptorCount(1);
	bindings[4].setStageFlags(
		vk::ShaderStageFlagBits::eFragment);

	vk::DescriptorSetLayoutCreateInfo layoutInfo{};
	layoutInfo.setBindings(bindings);
	m_lightingDescriptorSetLayout = device.createDescriptorSetLayoutUnique(layoutInfo);

	// --- 3. Descriptor Pool & Allocation ---
	std::array<vk::DescriptorPoolSize, 2> poolSizes{};
	poolSizes[0].setType(vk::DescriptorType::eCombinedImageSampler);
	poolSizes[0].setDescriptorCount(4);
	poolSizes[1].setType(vk::DescriptorType::eUniformBuffer);
	poolSizes[1].setDescriptorCount(1);

	vk::DescriptorPoolCreateInfo poolInfo{};
	poolInfo.setMaxSets(1);
	poolInfo.setPoolSizes(poolSizes);
	m_lightingDescriptorPool = device.createDescriptorPoolUnique(poolInfo);

	vk::DescriptorSetAllocateInfo dsAllocInfo{};
	dsAllocInfo.setDescriptorPool(*m_lightingDescriptorPool);
	dsAllocInfo.setSetLayouts(*m_lightingDescriptorSetLayout);
	m_lightingDescriptorSet = device.allocateDescriptorSets(dsAllocInfo)[0];

	// --- 4. Pipeline Layout & Graphics Pipeline (Triangle plein écran) ---
	vk::PipelineLayoutCreateInfo pipelineLayoutInfo{};
	pipelineLayoutInfo.setSetLayouts(*m_lightingDescriptorSetLayout);
	m_lightingPipelineLayout = device.createPipelineLayoutUnique(pipelineLayoutInfo);

	auto vsModule = m_context.CreateShaderModuleFromFile("./shaders_out/fullscreen.vert.spv");
	auto fsModule = m_context.CreateShaderModuleFromFile("./shaders_out/lighting.frag.spv");

	std::array<vk::PipelineShaderStageCreateInfo, 2> shaderStages{};
	shaderStages[0].setStage(vk::ShaderStageFlagBits::eVertex);
	shaderStages[0].setModule(*vsModule);
	shaderStages[0].setPName("main");

	shaderStages[1].setStage(vk::ShaderStageFlagBits::eFragment);
	shaderStages[1].setModule(*fsModule);
	shaderStages[1].setPName("main");

	// Aucun vertex buffer : le triangle plein écran est généré via gl_VertexIndex
	vk::PipelineVertexInputStateCreateInfo vertexInput{};

	vk::PipelineInputAssemblyStateCreateInfo inputAssembly{};
	inputAssembly.setTopology(vk::PrimitiveTopology::eTriangleList);

	vk::PipelineViewportStateCreateInfo viewportState{};
	viewportState.setViewportCount(1);
	viewportState.setScissorCount(1);

	vk::PipelineRasterizationStateCreateInfo rasterizer{};
	rasterizer.setCullMode(vk::CullModeFlagBits::eNone);
	rasterizer.setLineWidth(1.0f);

	vk::PipelineMultisampleStateCreateInfo multisampling{};
	multisampling.setRasterizationSamples(vk::SampleCountFlagBits::e1);

	vk::PipelineColorBlendAttachmentState blendAttachment{};
	blendAttachment.setColorWriteMask(
		vk::ColorComponentFlagBits::eR |
		vk::ColorComponentFlagBits::eG |
		vk::ColorComponentFlagBits::eB |
		vk::ColorComponentFlagBits::eA);

	vk::PipelineColorBlendStateCreateInfo colorBlending{};
	colorBlending.setAttachments(blendAttachment);

	std::array<vk::DynamicState, 2> dynamicStates = {
		vk::DynamicState::eViewport,
		vk::DynamicState::eScissor};
	vk::PipelineDynamicStateCreateInfo dynamicState{};
	dynamicState.setDynamicStates(dynamicStates);

	vk::GraphicsPipelineCreateInfo pipelineInfo{};
	pipelineInfo.setStages(shaderStages);
	pipelineInfo.setPVertexInputState(&vertexInput);
	pipelineInfo.setPInputAssemblyState(&inputAssembly);
	pipelineInfo.setPViewportState(&viewportState);
	pipelineInfo.setPRasterizationState(&rasterizer);
	pipelineInfo.setPMultisampleState(&multisampling);
	pipelineInfo.setPColorBlendState(&colorBlending);
	pipelineInfo.setPDynamicState(&dynamicState);
	pipelineInfo.setLayout(*m_lightingPipelineLayout);
	pipelineInfo.setRenderPass(*m_sceneColorRenderPass);
	pipelineInfo.setSubpass(0);

	m_lightingPipeline = device.createGraphicsPipelineUnique({}, pipelineInfo).value;
}

void VulkanRenderer::UpdateLightingDescriptorSet()
{
	std::array<vk::DescriptorImageInfo, 4> imageInfos{};
	imageInfos[0] = {*m_gBufferSampler, *m_gBuffer.albedo.view, vk::ImageLayout::eShaderReadOnlyOptimal};
	imageInfos[1] = {*m_gBufferSampler, *m_gBuffer.normal.view, vk::ImageLayout::eShaderReadOnlyOptimal};
	imageInfos[2] = {*m_gBufferSampler, *m_gBuffer.position.view, vk::ImageLayout::eShaderReadOnlyOptimal};
	imageInfos[3] = {*m_shadowMap.sampler, *m_shadowMap.view, vk::ImageLayout::eDepthStencilReadOnlyOptimal};

	/*
		std::array<vk::WriteDescriptorSet, 5> writes{};
		for (uint32_t i = 0; i < 3; i++)
		{
			writes[i].setDstSet(m_lightingDescriptorSet);
			writes[i].setDstBinding(i);
			writes[i].setDescriptorType(vk::DescriptorType::eCombinedImageSampler);
			writes[i].setImageInfo(imageInfos[i]);
		}

		writes[3].setDstSet(m_lightingDescriptorSet);
		writes[3].setDstBinding(3);
		writes[3].setDescriptorType(vk::DescriptorType::eUniformBuffer);
		writes[3].setBufferInfo(bufferInfo);

		m_context.GetDevice().updateDescriptorSets(writes, {});*/
	std::array<vk::WriteDescriptorSet, 5> writes{};

	for (uint32_t i = 0; i < 3; i++)
	{
		writes[i].setDstSet(m_lightingDescriptorSet);
		writes[i].setDstBinding(i);
		writes[i].setDescriptorType(
			vk::DescriptorType::eCombinedImageSampler);
		writes[i].setImageInfo(imageInfos[i]);
	}

	// NEW: Shadow map binding 4
	writes[3].setDstSet(m_lightingDescriptorSet);
	writes[3].setDstBinding(4);
	writes[3].setDescriptorType(
		vk::DescriptorType::eCombinedImageSampler);
	writes[3].setImageInfo(imageInfos[3]);

	// UBO remains binding 3
	vk::DescriptorBufferInfo bufferInfo{
		*m_lightUniformBuffer,
		0,
		sizeof(DeferredLightUBO)};

	writes[4].setDstSet(m_lightingDescriptorSet);
	writes[4].setDstBinding(3);
	writes[4].setDescriptorType(
		vk::DescriptorType::eUniformBuffer);
	writes[4].setBufferInfo(bufferInfo);

	m_context.GetDevice().updateDescriptorSets(writes, {});
}

// =========================================================================
// 5. REDIMENSIONNEMENT DE LA FENÊTRE (RecreateSwapChain)
// =========================================================================
void VulkanRenderer::RecreateSwapChain()
{
	int width = 0;
	int height = 0;

	glfwGetFramebufferSize(m_context.window, &width, &height);

	while (width == 0 || height == 0)
	{
		if (glfwWindowShouldClose(m_context.window))
			return;

		glfwWaitEvents();
		glfwGetFramebufferSize(m_context.window, &width, &height);
	}

	m_context.GetDevice().waitIdle();

	// 1. Détruire les framebuffers existants
	m_swapChainFramebuffers.clear();
	m_bloomBlurVFramebuffer.reset();
	m_bloomBlurHFramebuffer.reset();
	m_bloomBrightFramebuffer.reset();
	m_sceneColorFramebuffer.reset();
	m_gBufferFramebuffer.reset();

	// 2. Détruire depth buffer, G-Buffer et ressources bloom dépendant de la taille
	m_depthbufferImageView.reset();
	m_depthbufferImage.reset();
	m_depthbufferImageMemory.reset();

	DestroyGBuffer();
	DestroyBloomResources();
	m_context.CleanUpSwapChain();

	// 3. Recréer la swapchain et les cibles à la nouvelle résolution
	m_context.CreateSwapChain();
	CreateDepthbuffer();
	CreateGBuffer();
	CreateBloomResources();

	// 4. Re-lier les nouvelles ImageViews dans les descriptor sets
	UpdateLightingDescriptorSet();
	UpdateBloomDescriptorSets();

	// 5. Recréer tous les framebuffers
	CreateFramebuffers();
}

void VulkanRenderer::CreatePerFrameInfo()
{
	auto commandBufferAllocateInfo = vk::CommandBufferAllocateInfo{};
	commandBufferAllocateInfo.setCommandBufferCount(m_perFrameInfos.size());
	commandBufferAllocateInfo.setLevel(vk::CommandBufferLevel::ePrimary);
	commandBufferAllocateInfo.setCommandPool(m_context.GetCommandPool());
	auto commandBuffers = m_context.GetDevice().allocateCommandBuffersUnique(commandBufferAllocateInfo);

	for (int i = 0; i < m_perFrameInfos.size(); i++)
	{
		auto &perFrameInfo = m_perFrameInfos[i];

		vk::FenceCreateInfo fenceCreateInfo{};
		fenceCreateInfo.setFlags(vk::FenceCreateFlagBits::eSignaled);
		perFrameInfo.doneFence = m_context.GetDevice().createFenceUnique(fenceCreateInfo);

		perFrameInfo.commandBuffer = std::move(commandBuffers[i]);
	}
}

void VulkanRenderer::CreateDepthbuffer()
{
	auto surfaceExtents = m_context.GetSurfaceExtents();

	vk::ImageCreateInfo imageCreateInfo{};
	imageCreateInfo.setImageType(vk::ImageType::e2D);
	imageCreateInfo.setFormat(vk::Format::eD32Sfloat);
	imageCreateInfo.setUsage(vk::ImageUsageFlagBits::eDepthStencilAttachment);
	imageCreateInfo.setExtent({surfaceExtents.width, surfaceExtents.height, 1});
	imageCreateInfo.setMipLevels(1);
	imageCreateInfo.setArrayLayers(1);
	imageCreateInfo.setInitialLayout(vk::ImageLayout::eUndefined);
	m_depthbufferImage = m_context.GetDevice().createImageUnique(imageCreateInfo);

	auto memoryReqs = m_context.GetDevice().getImageMemoryRequirements(*m_depthbufferImage);
	uint32_t memoryTypeIndex = m_context.GetMemoryTypeIndex(
		memoryReqs.memoryTypeBits,
		vk::MemoryPropertyFlagBits::eDeviceLocal);
	assert(memoryTypeIndex != static_cast<uint32_t>(-1));

	vk::MemoryAllocateInfo memoryAllocateInfo{};
	memoryAllocateInfo.setAllocationSize(memoryReqs.size);
	memoryAllocateInfo.setMemoryTypeIndex(memoryTypeIndex);
	m_depthbufferImageMemory = m_context.GetDevice().allocateMemoryUnique(memoryAllocateInfo);
	m_context.GetDevice().bindImageMemory(*m_depthbufferImage, *m_depthbufferImageMemory, 0);

	vk::ImageViewCreateInfo imageViewCreateInfo{};
	imageViewCreateInfo.setViewType(vk::ImageViewType::e2D);
	imageViewCreateInfo.setImage(*m_depthbufferImage);
	imageViewCreateInfo.setFormat(vk::Format::eD32Sfloat);
	imageViewCreateInfo.setSubresourceRange({vk::ImageAspectFlagBits::eDepth, 0, 1, 0, 1});
	m_depthbufferImageView = m_context.GetDevice().createImageViewUnique(imageViewCreateInfo);
}

void VulkanRenderer::SetScene(std::shared_ptr<Scene> scene)
{
	m_scene = scene;
}

// =========================================================================
// 6. BOUCLE DE RENDU (Passe 1 : G-Buffer -> Passe 2 : Lighting + UI)
// =========================================================================
void VulkanRenderer::Draw(UIScreen menu)
{
	BeginFrame();

	auto surfaceExtents = m_context.GetSurfaceExtents();
	if (surfaceExtents.width == 0 || surfaceExtents.height == 0)
	{
		return;
	}

	auto &gm = GameManager::get();
	if (!gm.players.empty() && gm.players.front())
	{
		SetCameraPosition(gm.players.front()->cam.GetPosition());
	}

	auto &cmd = *m_perFrameInfos[m_currentFrameIndex].commandBuffer;

	vk::Viewport viewport{};
	viewport.setWidth(static_cast<float>(surfaceExtents.width));
	viewport.setHeight(static_cast<float>(surfaceExtents.height));
	viewport.setMinDepth(0.0f);
	viewport.setMaxDepth(1.0f);

	vk::Rect2D scissor{};
	scissor.setExtent(surfaceExtents);

	// ---------------------------------------------------------------------
	// PASSE 0 : SHADOW MAP
	// ---------------------------------------------------------------------
	UpdateLightSpaceMatrix();
	RenderShadowMap(cmd);

	// ---------------------------------------------------------------------
	// PASSE 1 : G-BUFFER (Remplissage Albedo, Normal, Position + Depth)
	// ---------------------------------------------------------------------
	{
		std::array<vk::ClearValue, 4> clearValues{};
		clearValues[0].setColor({0.0f, 0.0f, 0.0f, 0.0f}); // Albedo
		clearValues[1].setColor({0.0f, 0.0f, 0.0f, 0.0f}); // Normal
		clearValues[2].setColor({0.0f, 0.0f, 0.0f, 0.0f}); // Position
		clearValues[3].setDepthStencil({1.0f, 0});		   // Depth

		vk::RenderPassBeginInfo beginInfo{};
		beginInfo.setRenderPass(*m_gBufferRenderPass);
		beginInfo.setFramebuffer(*m_gBufferFramebuffer);
		beginInfo.renderArea.setExtent(surfaceExtents);
		beginInfo.setClearValues(clearValues);

		cmd.beginRenderPass(beginInfo, vk::SubpassContents::eInline);
		cmd.setViewport(0, {viewport});
		cmd.setScissor(0, {scissor});

		if (m_scene)
		{
			DrawInfo drawInfo{};
			drawInfo.commandBuffer = cmd;
			drawInfo.renderPass = *m_gBufferRenderPass;
			drawInfo.phase = RenderPhase::GBuffer;
			m_scene->Draw(drawInfo);
		}

		cmd.endRenderPass();
	}

	// ---------------------------------------------------------------------
	// PASSE 2 : ÉCLAIRAGE + SKYBOX vers image HDR intermédiaire (m_sceneColor)
	// ---------------------------------------------------------------------
	{
		vk::ClearValue colorClearValue{};
		colorClearValue.setColor({0.0f, 0.0f, 0.0f, 1.0f});

		vk::RenderPassBeginInfo beginInfo{};
		beginInfo.setRenderPass(*m_sceneColorRenderPass);
		beginInfo.setFramebuffer(*m_sceneColorFramebuffer);
		beginInfo.renderArea.setExtent(surfaceExtents);
		beginInfo.setClearValues(colorClearValue);

		cmd.beginRenderPass(beginInfo, vk::SubpassContents::eInline);
		cmd.setViewport(0, {viewport});
		cmd.setScissor(0, {scissor});

		// 2a. Rendu des éléments non éclairés (skybox)
		if (m_scene)
		{
			DrawInfo unlitInfo{};
			unlitInfo.commandBuffer = cmd;
			unlitInfo.renderPass = *m_sceneColorRenderPass;
			unlitInfo.phase = RenderPhase::ForwardUnlit;
			m_scene->Draw(unlitInfo);
		}

		// 2b. Rendu de l'éclairage plein écran à partir du G-Buffer
		cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *m_lightingPipeline);
		cmd.bindDescriptorSets(
			vk::PipelineBindPoint::eGraphics,
			*m_lightingPipelineLayout,
			0,
			{m_lightingDescriptorSet},
			{});
		cmd.draw(3, 1, 0, 0);

		cmd.endRenderPass();
	}

	// ---------------------------------------------------------------------
	// PASSE 3 : EXTRACTION DES HAUTES LUMIÈRES (m_sceneColor -> m_bloomBright)
	// ---------------------------------------------------------------------
	{
		vk::ClearValue clearValue{};
		clearValue.setColor({0.0f, 0.0f, 0.0f, 1.0f});

		vk::RenderPassBeginInfo beginInfo{};
		beginInfo.setRenderPass(*m_bloomPostRenderPass);
		beginInfo.setFramebuffer(*m_bloomBrightFramebuffer);
		beginInfo.renderArea.setExtent(surfaceExtents);
		beginInfo.setClearValues(clearValue);

		cmd.beginRenderPass(beginInfo, vk::SubpassContents::eInline);
		cmd.setViewport(0, {viewport});
		cmd.setScissor(0, {scissor});

		cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *m_bloomExtractPipeline);
		cmd.bindDescriptorSets(
			vk::PipelineBindPoint::eGraphics,
			*m_bloomExtractPipelineLayout,
			0,
			{m_bloomExtractDescriptorSet},
			{});
		cmd.pushConstants(
			*m_bloomExtractPipelineLayout,
			vk::ShaderStageFlagBits::eFragment,
			0,
			sizeof(BloomParams),
			&m_bloomParams);
		cmd.draw(3, 1, 0, 0);

		cmd.endRenderPass();
	}

	// ---------------------------------------------------------------------
	// PASSE 4 : FLOU GAUSSIEN HORIZONTAL PUIS VERTICAL
	// ---------------------------------------------------------------------
	struct BlurPushConstants
	{
		glm::vec2 direction;
		float padding0 = 0.0f;
		float padding1 = 0.0f;
	};

	// 4a. Flou horizontal (m_bloomBright -> m_bloomBlurH)
	{
		vk::ClearValue clearValue{};
		clearValue.setColor({0.0f, 0.0f, 0.0f, 1.0f});

		vk::RenderPassBeginInfo beginInfo{};
		beginInfo.setRenderPass(*m_bloomPostRenderPass);
		beginInfo.setFramebuffer(*m_bloomBlurHFramebuffer);
		beginInfo.renderArea.setExtent(surfaceExtents);
		beginInfo.setClearValues(clearValue);

		cmd.beginRenderPass(beginInfo, vk::SubpassContents::eInline);
		cmd.setViewport(0, {viewport});
		cmd.setScissor(0, {scissor});

		BlurPushConstants blurH{};
		blurH.direction = glm::vec2(1.0f / static_cast<float>(surfaceExtents.width), 0.0f);

		cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *m_bloomBlurPipeline);
		cmd.bindDescriptorSets(
			vk::PipelineBindPoint::eGraphics,
			*m_bloomBlurPipelineLayout,
			0,
			{m_bloomBlurHDescriptorSet},
			{});
		cmd.pushConstants(
			*m_bloomBlurPipelineLayout,
			vk::ShaderStageFlagBits::eFragment,
			0,
			sizeof(BlurPushConstants),
			&blurH);
		cmd.draw(3, 1, 0, 0);

		cmd.endRenderPass();
	}

	// 4b. Flou vertical (m_bloomBlurH -> m_bloomBlurV)
	{
		vk::ClearValue clearValue{};
		clearValue.setColor({0.0f, 0.0f, 0.0f, 1.0f});

		vk::RenderPassBeginInfo beginInfo{};
		beginInfo.setRenderPass(*m_bloomPostRenderPass);
		beginInfo.setFramebuffer(*m_bloomBlurVFramebuffer);
		beginInfo.renderArea.setExtent(surfaceExtents);
		beginInfo.setClearValues(clearValue);

		cmd.beginRenderPass(beginInfo, vk::SubpassContents::eInline);
		cmd.setViewport(0, {viewport});
		cmd.setScissor(0, {scissor});

		BlurPushConstants blurV{};
		blurV.direction = glm::vec2(0.0f, 1.0f / static_cast<float>(surfaceExtents.height));

		cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *m_bloomBlurPipeline);
		cmd.bindDescriptorSets(
			vk::PipelineBindPoint::eGraphics,
			*m_bloomBlurPipelineLayout,
			0,
			{m_bloomBlurVDescriptorSet},
			{});
		cmd.pushConstants(
			*m_bloomBlurPipelineLayout,
			vk::ShaderStageFlagBits::eFragment,
			0,
			sizeof(BlurPushConstants),
			&blurV);
		cmd.draw(3, 1, 0, 0);

		cmd.endRenderPass();
	}

	// ---------------------------------------------------------------------
	// PASSE 5 : COMPOSITE BLOOM + UI SUR LA SWAPCHAIN
	// ---------------------------------------------------------------------
	{
		vk::ClearValue colorClearValue{};
		colorClearValue.setColor({0.0f, 0.0f, 0.0f, 1.0f});

		vk::RenderPassBeginInfo beginInfo{};
		beginInfo.setRenderPass(*m_lightingRenderPass);
		beginInfo.setFramebuffer(*m_swapChainFramebuffers[m_currentSwapChainImageIndex]);
		beginInfo.renderArea.setExtent(surfaceExtents);
		beginInfo.setClearValues(colorClearValue);

		cmd.beginRenderPass(beginInfo, vk::SubpassContents::eInline);
		cmd.setViewport(0, {viewport});
		cmd.setScissor(0, {scissor});

		cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *m_bloomCompositePipeline);
		cmd.bindDescriptorSets(
			vk::PipelineBindPoint::eGraphics,
			*m_bloomCompositePipelineLayout,
			0,
			{m_bloomCompositeDescriptorSet},
			{});
		cmd.pushConstants(
			*m_bloomCompositePipelineLayout,
			vk::ShaderStageFlagBits::eFragment,
			0,
			sizeof(BloomParams),
			&m_bloomParams);
		cmd.draw(3, 1, 0, 0);

		// L'UI est dessinée en dernier pour rester nette et non floutée
		if (m_uiRenderer)
		{
			m_uiRenderer->Draw(cmd, surfaceExtents, menu);
		}

		cmd.endRenderPass();
	}

	EndFrame();
}

void VulkanRenderer::BeginFrame()
{
	auto &perFrameInfo = m_perFrameInfos[m_currentFrameIndex];
	auto &swapChainSemaPair = m_swapChainSemaPairs[m_currentSwapChainSemaPair];

	vk::Result res = m_context.GetDevice().waitForFences({*perFrameInfo.doneFence}, vk::True, UINT64_MAX);

	try
	{
		vk::ResultValue result = m_context.GetDevice().acquireNextImageKHR(
			m_context.GetSwapChain(),
			UINT64_MAX,
			*swapChainSemaPair.imageAcquireSema);

		m_currentSwapChainImageIndex = result.value;
	}
	catch (const vk::OutOfDateKHRError &)
	{
		RecreateSwapChain();
		return;
	}

	m_context.GetDevice().resetFences({*perFrameInfo.doneFence});
	perFrameInfo.commandBuffer->reset(vk::CommandBufferResetFlagBits::eReleaseResources);

	vk::CommandBufferBeginInfo beginInfo{};
	beginInfo.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit;
	perFrameInfo.commandBuffer->begin(beginInfo);
}

void VulkanRenderer::EndFrame()
{
	auto &perFrameInfo = m_perFrameInfos[m_currentFrameIndex];
	auto &swapChainSemaPair = m_swapChainSemaPairs[m_currentSwapChainSemaPair];

	perFrameInfo.commandBuffer->end();

	{
		std::array<vk::PipelineStageFlags, 1> waitDstStages = {vk::PipelineStageFlagBits::eColorAttachmentOutput};

		vk::SubmitInfo submitInfo{};
		submitInfo.setCommandBuffers({*perFrameInfo.commandBuffer});
		submitInfo.setWaitSemaphores({*swapChainSemaPair.imageAcquireSema});
		submitInfo.setWaitDstStageMask(waitDstStages);
		submitInfo.setSignalSemaphores({*swapChainSemaPair.renderCompleteSema});
		m_context.GetQueue().submit(submitInfo, *perFrameInfo.doneFence);
	}

	{
		auto swapChains = {m_context.GetSwapChain()};
		vk::PresentInfoKHR presentInfo{};
		presentInfo.setSwapchains(swapChains);
		presentInfo.setImageIndices({m_currentSwapChainImageIndex});
		presentInfo.setWaitSemaphores({*swapChainSemaPair.renderCompleteSema});

		try
		{
			vk::Result res = m_context.GetQueue().presentKHR(presentInfo);
		}
		catch (const vk::OutOfDateKHRError &)
		{
			RecreateSwapChain();
		}
	}

	m_currentSwapChainSemaPair++;
	m_currentSwapChainSemaPair %= m_swapChainSemaPairs.size();

	m_currentFrameIndex++;
	m_currentFrameIndex %= m_perFrameInfos.size();
}

void VulkanRenderer::SetCameraPosition(const glm::vec3 &cameraPosition)
{
	m_lightData.cameraPosition = glm::vec4(cameraPosition, 1.0f);
	if (m_lightUniformMapped)
	{
		std::memcpy(m_lightUniformMapped, &m_lightData, sizeof(DeferredLightUBO));
	}
}

void VulkanRenderer::CreateShadowImage()
{
	auto device = m_context.GetDevice();

	vk::ImageCreateInfo imageInfo{};

	imageInfo.setImageType(vk::ImageType::e2D);
	imageInfo.setFormat(vk::Format::eD32Sfloat);

	imageInfo.setExtent({m_shadowMap.resolution,
						 m_shadowMap.resolution,
						 1});

	imageInfo.setMipLevels(1);
	imageInfo.setArrayLayers(1);
	imageInfo.setSamples(vk::SampleCountFlagBits::e1);
	imageInfo.setTiling(vk::ImageTiling::eOptimal);

	imageInfo.setUsage(
		vk::ImageUsageFlagBits::eDepthStencilAttachment |
		vk::ImageUsageFlagBits::eSampled);

	imageInfo.setInitialLayout(vk::ImageLayout::eUndefined);

	m_shadowMap.image = device.createImageUnique(imageInfo);

	auto requirements =
		device.getImageMemoryRequirements(*m_shadowMap.image);

	uint32_t memoryIndex = m_context.GetMemoryTypeIndex(
		requirements.memoryTypeBits,
		vk::MemoryPropertyFlagBits::eDeviceLocal);

	assert(memoryIndex != static_cast<uint32_t>(-1));

	vk::MemoryAllocateInfo allocationInfo{};
	allocationInfo.setAllocationSize(requirements.size);
	allocationInfo.setMemoryTypeIndex(memoryIndex);

	m_shadowMap.memory = device.allocateMemoryUnique(allocationInfo);

	device.bindImageMemory(
		*m_shadowMap.image,
		*m_shadowMap.memory,
		0);

	vk::ImageViewCreateInfo viewInfo{};

	viewInfo.setImage(*m_shadowMap.image);
	viewInfo.setViewType(vk::ImageViewType::e2D);
	viewInfo.setFormat(vk::Format::eD32Sfloat);

	viewInfo.setSubresourceRange({vk::ImageAspectFlagBits::eDepth,
								  0, 1,
								  0, 1});

	m_shadowMap.view = device.createImageViewUnique(viewInfo);

	// Shadow sampler
	vk::SamplerCreateInfo samplerInfo{};

	samplerInfo.setMagFilter(vk::Filter::eNearest);
	samplerInfo.setMinFilter(vk::Filter::eNearest);

	samplerInfo.setMipmapMode(vk::SamplerMipmapMode::eNearest);

	samplerInfo.setAddressModeU(
		vk::SamplerAddressMode::eClampToBorder);

	samplerInfo.setAddressModeV(
		vk::SamplerAddressMode::eClampToBorder);

	samplerInfo.setAddressModeW(
		vk::SamplerAddressMode::eClampToBorder);

	samplerInfo.setBorderColor(
		vk::BorderColor::eFloatOpaqueWhite);

	samplerInfo.setCompareEnable(VK_FALSE);
	samplerInfo.setMinLod(0.0f);
	samplerInfo.setMaxLod(0.0f);

	m_shadowMap.sampler =
		device.createSamplerUnique(samplerInfo);
}

void VulkanRenderer::CreateShadowRenderPass()
{
	auto device = m_context.GetDevice();

	vk::AttachmentDescription depthAttachment{};

	depthAttachment.setFormat(vk::Format::eD32Sfloat);
	depthAttachment.setSamples(vk::SampleCountFlagBits::e1);

	depthAttachment.setLoadOp(vk::AttachmentLoadOp::eClear);
	depthAttachment.setStoreOp(vk::AttachmentStoreOp::eStore);

	depthAttachment.setStencilLoadOp(
		vk::AttachmentLoadOp::eDontCare);

	depthAttachment.setStencilStoreOp(
		vk::AttachmentStoreOp::eDontCare);

	depthAttachment.setInitialLayout(
		vk::ImageLayout::eUndefined);

	depthAttachment.setFinalLayout(
		vk::ImageLayout::eDepthStencilReadOnlyOptimal);

	vk::AttachmentReference depthReference{};
	depthReference.setAttachment(0);
	depthReference.setLayout(
		vk::ImageLayout::eDepthStencilAttachmentOptimal);

	vk::SubpassDescription subpass{};
	subpass.setPipelineBindPoint(
		vk::PipelineBindPoint::eGraphics);

	subpass.setPDepthStencilAttachment(&depthReference);

	std::array<vk::SubpassDependency, 2> dependencies{};

	// External -> Shadow pass
	dependencies[0].setSrcSubpass(VK_SUBPASS_EXTERNAL);
	dependencies[0].setDstSubpass(0);

	dependencies[0].setSrcStageMask(
		vk::PipelineStageFlagBits::eFragmentShader);

	dependencies[0].setDstStageMask(
		vk::PipelineStageFlagBits::eEarlyFragmentTests |
		vk::PipelineStageFlagBits::eLateFragmentTests);

	dependencies[0].setSrcAccessMask(
		vk::AccessFlagBits::eShaderRead);

	dependencies[0].setDstAccessMask(
		vk::AccessFlagBits::eDepthStencilAttachmentWrite);

	// Shadow pass -> External lighting pass
	dependencies[1].setSrcSubpass(0);
	dependencies[1].setDstSubpass(VK_SUBPASS_EXTERNAL);

	dependencies[1].setSrcStageMask(
		vk::PipelineStageFlagBits::eLateFragmentTests);

	dependencies[1].setDstStageMask(
		vk::PipelineStageFlagBits::eFragmentShader);

	dependencies[1].setSrcAccessMask(
		vk::AccessFlagBits::eDepthStencilAttachmentWrite);

	dependencies[1].setDstAccessMask(
		vk::AccessFlagBits::eShaderRead);

	vk::RenderPassCreateInfo renderPassInfo{};

	renderPassInfo.setAttachments(depthAttachment);
	renderPassInfo.setSubpasses(subpass);
	renderPassInfo.setDependencies(dependencies);

	m_shadowMap.renderPass =
		device.createRenderPassUnique(renderPassInfo);
}

void VulkanRenderer::CreateShadowFramebuffer()
{
	auto device = m_context.GetDevice();

	vk::FramebufferCreateInfo framebufferInfo{};

	framebufferInfo.setRenderPass(*m_shadowMap.renderPass);

	framebufferInfo.setAttachments(*m_shadowMap.view);

	framebufferInfo.setWidth(m_shadowMap.resolution);
	framebufferInfo.setHeight(m_shadowMap.resolution);
	framebufferInfo.setLayers(1);

	m_shadowMap.framebuffer =
		device.createFramebufferUnique(framebufferInfo);
}

void VulkanRenderer::RenderShadowMap(vk::CommandBuffer cmd)
{
	vk::ClearValue clearValue{};
	clearValue.setDepthStencil({1.0f, 0});

	vk::RenderPassBeginInfo beginInfo{};

	beginInfo.setRenderPass(*m_shadowMap.renderPass);
	beginInfo.setFramebuffer(*m_shadowMap.framebuffer);

	beginInfo.renderArea.setOffset({0, 0});
	beginInfo.renderArea.setExtent({m_shadowMap.resolution,
									m_shadowMap.resolution});

	beginInfo.setClearValues(clearValue);

	cmd.beginRenderPass(
		beginInfo,
		vk::SubpassContents::eInline);

	vk::Viewport viewport{};
	viewport.setX(0.0f);
	viewport.setY(0.0f);
	viewport.setWidth(
		static_cast<float>(m_shadowMap.resolution));
	viewport.setHeight(
		static_cast<float>(m_shadowMap.resolution));
	viewport.setMinDepth(0.0f);
	viewport.setMaxDepth(1.0f);

	vk::Rect2D scissor{};
	scissor.setOffset({0, 0});
	scissor.setExtent({m_shadowMap.resolution,
					   m_shadowMap.resolution});

	cmd.setViewport(0, viewport);
	cmd.setScissor(0, scissor);

	if (m_scene)
	{
		DrawInfo drawInfo{};

		drawInfo.commandBuffer = cmd;
		drawInfo.renderPass = *m_shadowMap.renderPass;
		drawInfo.phase = RenderPhase::Shadow;

		// Pass the directional light matrix to GameScene
		drawInfo.lightSpaceMatrix = m_shadowMap.lightSpaceMatrix;

		m_scene->Draw(drawInfo);
	}

	cmd.endRenderPass();
	int i = 0;
}

void VulkanRenderer::UpdateLightSpaceMatrix()
{
	glm::vec3 lightDir = glm::normalize(
		glm::vec3(m_lightData.direction));

	// Center of the scene
	// We can improve this later using your actual scene bounds.
	glm::vec3 sceneCenter = CalculateSceneCenter();

	// Distance between the light and the scene
	float lightDistance = 100.0f;

	// Position of the light camera
	glm::vec3 lightPosition =
		sceneCenter - lightDir * lightDistance;

	// View matrix from the light's perspective
	glm::mat4 lightView = glm::lookAt(
		lightPosition,
		sceneCenter,
		glm::vec3(0.0f, 1.0f, 0.0f));

	// Orthographic projection for directional lighting
	float shadowSize = 100.0f;

	glm::mat4 lightProjection = glm::orthoRH_ZO(
		-shadowSize,
		shadowSize,
		-shadowSize,
		shadowSize,
		0.1f,
		200.0f);

	// Vulkan uses a vertically inverted framebuffer coordinate system
	lightProjection[1][1] *= -1.0f;

	// Final light-space matrix
	m_shadowMap.lightSpaceMatrix = lightProjection * lightView;

	// Keep the lighting UBO synchronized with the shadow matrix.
	m_lightData.lightSpaceMatrix = m_shadowMap.lightSpaceMatrix;

	if (m_lightUniformMapped)
	{
		std::memcpy(
			m_lightUniformMapped,
			&m_lightData,
			sizeof(DeferredLightUBO));
	}
}

void VulkanRenderer::CreateShadowResources()
{
	CreateShadowImage();
	CreateShadowRenderPass();
	CreateShadowFramebuffer();

	assert(m_shadowMap.image);
	assert(m_shadowMap.memory);
	assert(m_shadowMap.view);
	assert(m_shadowMap.sampler);
	assert(m_shadowMap.renderPass);
	assert(m_shadowMap.framebuffer);
}

void VulkanRenderer::DestroyBloomResources()
{
	auto resetAttachment = [](GBufferAttachment &att)
	{
		att.view.reset();
		att.memory.reset();
		att.image.reset();
	};

	resetAttachment(m_bloomBlurV);
	resetAttachment(m_bloomBlurH);
	resetAttachment(m_bloomBright);
	resetAttachment(m_sceneColor);
}

void VulkanRenderer::CreateBloomResources()
{
	DestroyBloomResources();

	auto device = m_context.GetDevice();
	auto extents = m_context.GetSurfaceExtents();

	m_bloomParams.texelSize = glm::vec2(
		extents.width > 0 ? 1.0f / static_cast<float>(extents.width) : 0.0f,
		extents.height > 0 ? 1.0f / static_cast<float>(extents.height) : 0.0f);

	auto createHdrAttachment = [&](GBufferAttachment &att)
	{
		vk::ImageCreateInfo imgInfo{};
		imgInfo.setImageType(vk::ImageType::e2D);
		imgInfo.setFormat(vk::Format::eR16G16B16A16Sfloat);
		imgInfo.setExtent({extents.width, extents.height, 1});
		imgInfo.setMipLevels(1);
		imgInfo.setArrayLayers(1);
		imgInfo.setSamples(vk::SampleCountFlagBits::e1);
		imgInfo.setTiling(vk::ImageTiling::eOptimal);
		imgInfo.setUsage(vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled);
		imgInfo.setInitialLayout(vk::ImageLayout::eUndefined);

		att.image = device.createImageUnique(imgInfo);

		auto memReqs = device.getImageMemoryRequirements(*att.image);
		uint32_t memIdx = m_context.GetMemoryTypeIndex(
			memReqs.memoryTypeBits,
			vk::MemoryPropertyFlagBits::eDeviceLocal);
		assert(memIdx != static_cast<uint32_t>(-1));

		vk::MemoryAllocateInfo allocInfo{};
		allocInfo.setAllocationSize(memReqs.size);
		allocInfo.setMemoryTypeIndex(memIdx);

		att.memory = device.allocateMemoryUnique(allocInfo);
		device.bindImageMemory(*att.image, *att.memory, 0);

		vk::ImageViewCreateInfo viewInfo{};
		viewInfo.setImage(*att.image);
		viewInfo.setViewType(vk::ImageViewType::e2D);
		viewInfo.setFormat(vk::Format::eR16G16B16A16Sfloat);
		viewInfo.setSubresourceRange({vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1});

		att.view = device.createImageViewUnique(viewInfo);
	};

	createHdrAttachment(m_sceneColor);
	createHdrAttachment(m_bloomBright);
	createHdrAttachment(m_bloomBlurH);
	createHdrAttachment(m_bloomBlurV);

	if (!m_bloomSampler)
	{
		vk::SamplerCreateInfo samplerInfo{};
		samplerInfo.setMagFilter(vk::Filter::eLinear);
		samplerInfo.setMinFilter(vk::Filter::eLinear);
		samplerInfo.setMipmapMode(vk::SamplerMipmapMode::eLinear);
		samplerInfo.setAddressModeU(vk::SamplerAddressMode::eClampToEdge);
		samplerInfo.setAddressModeV(vk::SamplerAddressMode::eClampToEdge);
		samplerInfo.setAddressModeW(vk::SamplerAddressMode::eClampToEdge);
		m_bloomSampler = device.createSamplerUnique(samplerInfo);
	}

	// Création unique des layouts, pool, descriptor sets et pipelines
	if (!m_bloomExtractPipeline)
	{
		// 1. Layout 1 texture (extract & blur)
		vk::DescriptorSetLayoutBinding singleBinding{};
		singleBinding.setBinding(0);
		singleBinding.setDescriptorType(vk::DescriptorType::eCombinedImageSampler);
		singleBinding.setDescriptorCount(1);
		singleBinding.setStageFlags(vk::ShaderStageFlagBits::eFragment);

		vk::DescriptorSetLayoutCreateInfo singleLayoutInfo{};
		singleLayoutInfo.setBindings(singleBinding);
		m_singleTexDescriptorSetLayout = device.createDescriptorSetLayoutUnique(singleLayoutInfo);

		// 2. Layout 2 textures (composite : sceneColor + bloomBlur)
		std::array<vk::DescriptorSetLayoutBinding, 2> compBindings{};
		compBindings[0].setBinding(0);
		compBindings[0].setDescriptorType(vk::DescriptorType::eCombinedImageSampler);
		compBindings[0].setDescriptorCount(1);
		compBindings[0].setStageFlags(vk::ShaderStageFlagBits::eFragment);

		compBindings[1].setBinding(1);
		compBindings[1].setDescriptorType(vk::DescriptorType::eCombinedImageSampler);
		compBindings[1].setDescriptorCount(1);
		compBindings[1].setStageFlags(vk::ShaderStageFlagBits::eFragment);

		vk::DescriptorSetLayoutCreateInfo compLayoutInfo{};
		compLayoutInfo.setBindings(compBindings);
		m_compositeDescriptorSetLayout = device.createDescriptorSetLayoutUnique(compLayoutInfo);

		// 3. Pool & allocation (3 sets à 1 texture + 1 set à 2 textures = 5 samplers)
		vk::DescriptorPoolSize poolSize{};
		poolSize.setType(vk::DescriptorType::eCombinedImageSampler);
		poolSize.setDescriptorCount(5);

		vk::DescriptorPoolCreateInfo poolInfo{};
		poolInfo.setMaxSets(4);
		poolInfo.setPoolSizes(poolSize);
		m_bloomDescriptorPool = device.createDescriptorPoolUnique(poolInfo);

		std::array<vk::DescriptorSetLayout, 3> singleLayouts = {
			*m_singleTexDescriptorSetLayout,
			*m_singleTexDescriptorSetLayout,
			*m_singleTexDescriptorSetLayout};
		vk::DescriptorSetAllocateInfo singleAlloc{};
		singleAlloc.setDescriptorPool(*m_bloomDescriptorPool);
		singleAlloc.setSetLayouts(singleLayouts);
		auto singleSets = device.allocateDescriptorSets(singleAlloc);
		m_bloomExtractDescriptorSet = singleSets[0];
		m_bloomBlurHDescriptorSet = singleSets[1];
		m_bloomBlurVDescriptorSet = singleSets[2];

		vk::DescriptorSetAllocateInfo compAlloc{};
		compAlloc.setDescriptorPool(*m_bloomDescriptorPool);
		compAlloc.setSetLayouts(*m_compositeDescriptorSetLayout);
		m_bloomCompositeDescriptorSet = device.allocateDescriptorSets(compAlloc)[0];

		// 4. Helper pipeline plein écran
		auto createFullscreenPipeline = [&](
											vk::UniquePipelineLayout &outLayout,
											vk::UniquePipeline &outPipeline,
											vk::DescriptorSetLayout setLayout,
											vk::RenderPass targetRenderPass,
											uint32_t pushConstantSize,
											const char *fragSpvPath)
		{
			vk::PushConstantRange pcRange{};
			pcRange.setStageFlags(vk::ShaderStageFlagBits::eFragment);
			pcRange.setOffset(0);
			pcRange.setSize(pushConstantSize);

			vk::PipelineLayoutCreateInfo layoutInfo{};
			layoutInfo.setSetLayouts(setLayout);
			if (pushConstantSize > 0)
			{
				layoutInfo.setPushConstantRanges(pcRange);
			}
			outLayout = device.createPipelineLayoutUnique(layoutInfo);

			auto vsModule = m_context.CreateShaderModuleFromFile("./shaders_out/fullscreen.vert.spv");
			auto fsModule = m_context.CreateShaderModuleFromFile(fragSpvPath);

			std::array<vk::PipelineShaderStageCreateInfo, 2> stages{};
			stages[0].setStage(vk::ShaderStageFlagBits::eVertex);
			stages[0].setModule(*vsModule);
			stages[0].setPName("main");

			stages[1].setStage(vk::ShaderStageFlagBits::eFragment);
			stages[1].setModule(*fsModule);
			stages[1].setPName("main");

			vk::PipelineVertexInputStateCreateInfo vertexInput{};
			vk::PipelineInputAssemblyStateCreateInfo inputAssembly{};
			inputAssembly.setTopology(vk::PrimitiveTopology::eTriangleList);

			vk::PipelineViewportStateCreateInfo viewportState{};
			viewportState.setViewportCount(1);
			viewportState.setScissorCount(1);

			vk::PipelineRasterizationStateCreateInfo rasterizer{};
			rasterizer.setCullMode(vk::CullModeFlagBits::eNone);
			rasterizer.setLineWidth(1.0f);

			vk::PipelineMultisampleStateCreateInfo multisampling{};
			multisampling.setRasterizationSamples(vk::SampleCountFlagBits::e1);

			vk::PipelineColorBlendAttachmentState blendAtt{};
			blendAtt.setColorWriteMask(
				vk::ColorComponentFlagBits::eR |
				vk::ColorComponentFlagBits::eG |
				vk::ColorComponentFlagBits::eB |
				vk::ColorComponentFlagBits::eA);

			vk::PipelineColorBlendStateCreateInfo colorBlend{};
			colorBlend.setAttachments(blendAtt);

			std::array<vk::DynamicState, 2> dynStates = {
				vk::DynamicState::eViewport,
				vk::DynamicState::eScissor};
			vk::PipelineDynamicStateCreateInfo dynState{};
			dynState.setDynamicStates(dynStates);

			vk::GraphicsPipelineCreateInfo pipeInfo{};
			pipeInfo.setStages(stages);
			pipeInfo.setPVertexInputState(&vertexInput);
			pipeInfo.setPInputAssemblyState(&inputAssembly);
			pipeInfo.setPViewportState(&viewportState);
			pipeInfo.setPRasterizationState(&rasterizer);
			pipeInfo.setPMultisampleState(&multisampling);
			pipeInfo.setPColorBlendState(&colorBlend);
			pipeInfo.setPDynamicState(&dynState);
			pipeInfo.setLayout(*outLayout);
			pipeInfo.setRenderPass(targetRenderPass);
			pipeInfo.setSubpass(0);

			outPipeline = device.createGraphicsPipelineUnique({}, pipeInfo).value;
		};

		createFullscreenPipeline(
			m_bloomExtractPipelineLayout,
			m_bloomExtractPipeline,
			*m_singleTexDescriptorSetLayout,
			*m_bloomPostRenderPass,
			sizeof(BloomParams),
			"./shaders_out/bloom_extract.frag.spv");

		createFullscreenPipeline(
			m_bloomBlurPipelineLayout,
			m_bloomBlurPipeline,
			*m_singleTexDescriptorSetLayout,
			*m_bloomPostRenderPass,
			sizeof(BloomBlurPushConstants),
			"./shaders_out/blur.frag.spv");

		createFullscreenPipeline(
			m_bloomCompositePipelineLayout,
			m_bloomCompositePipeline,
			*m_compositeDescriptorSetLayout,
			*m_lightingRenderPass,
			sizeof(BloomParams),
			"./shaders_out/bloom_composite.frag.spv");
	}
}

void VulkanRenderer::UpdateBloomDescriptorSets()
{
	auto makeImageInfo = [&](vk::ImageView view)
	{
		return vk::DescriptorImageInfo{*m_bloomSampler, view, vk::ImageLayout::eShaderReadOnlyOptimal};
	};

	auto sceneInfo = makeImageInfo(*m_sceneColor.view);
	auto brightInfo = makeImageInfo(*m_bloomBright.view);
	auto blurHInfo = makeImageInfo(*m_bloomBlurH.view);
	auto blurVInfo = makeImageInfo(*m_bloomBlurV.view);

	std::array<vk::WriteDescriptorSet, 5> writes{};

	// Extract lit m_sceneColor
	writes[0].setDstSet(m_bloomExtractDescriptorSet);
	writes[0].setDstBinding(0);
	writes[0].setDescriptorType(vk::DescriptorType::eCombinedImageSampler);
	writes[0].setImageInfo(sceneInfo);

	// Blur H lit m_bloomBright
	writes[1].setDstSet(m_bloomBlurHDescriptorSet);
	writes[1].setDstBinding(0);
	writes[1].setDescriptorType(vk::DescriptorType::eCombinedImageSampler);
	writes[1].setImageInfo(brightInfo);

	// Blur V lit m_bloomBlurH
	writes[2].setDstSet(m_bloomBlurVDescriptorSet);
	writes[2].setDstBinding(0);
	writes[2].setDescriptorType(vk::DescriptorType::eCombinedImageSampler);
	writes[2].setImageInfo(blurHInfo);

	// Composite lit m_sceneColor (binding 0) et m_bloomBlurV (binding 1)
	writes[3].setDstSet(m_bloomCompositeDescriptorSet);
	writes[3].setDstBinding(0);
	writes[3].setDescriptorType(vk::DescriptorType::eCombinedImageSampler);
	writes[3].setImageInfo(sceneInfo);

	writes[4].setDstSet(m_bloomCompositeDescriptorSet);
	writes[4].setDstBinding(1);
	writes[4].setDescriptorType(vk::DescriptorType::eCombinedImageSampler);
	writes[4].setImageInfo(blurVInfo);

	m_context.GetDevice().updateDescriptorSets(writes, {});
}

glm::vec3 VulkanRenderer::CalculateSceneCenter() const
{
	auto& gm = GameManager::get();

	glm::vec3 sceneMin(
		std::numeric_limits<float>::max());

	glm::vec3 sceneMax(
		std::numeric_limits<float>::lowest());

	bool foundActor = false;

	auto includeActor = [&](const Actor& actor)
		{
			if (!actor.mesh)
				return;

			glm::mat4 worldMat(1.0f);

			worldMat = glm::translate(
				worldMat, actor.GetTransform().position);

			worldMat = glm::rotate(
				worldMat,
				glm::radians(actor.GetTransform().rotation.x),
				glm::vec3(1, 0, 0));

			worldMat = glm::rotate(
				worldMat,
				glm::radians(actor.GetTransform().rotation.y),
				glm::vec3(0, 1, 0));

			worldMat = glm::rotate(
				worldMat,
				glm::radians(actor.GetTransform().rotation.z),
				glm::vec3(0, 0, 1));

			worldMat = glm::scale(
				worldMat, actor.GetTransform().scale);

			AABB bounds = AABB::TransformBounds(
				actor.mesh->localBounds,
				worldMat);

			// Adapt these member names if your AABB uses different ones.
			sceneMin = glm::min(sceneMin, bounds.min);
			sceneMax = glm::max(sceneMax, bounds.max);

			foundActor = true;
		};

	for (const auto& character : gm.characters)
		if (character) includeActor(*character);

	for (const auto& track : gm.tracks)
		if (track) includeActor(*track);

	for (const auto& obj : gm.trackObjects)
		if (obj) includeActor(*obj);

	for (const auto& bonus : gm.bonusObjects)
		if (bonus) includeActor(*bonus);

	for (const auto& obs : gm.obstacles)
		if (obs) includeActor(*obs);

	for (const auto& player : gm.players)
		if (player) includeActor(*player);

	for (const auto& bot : gm.bots)
		if (bot) includeActor(*bot);

	if (gm.goal)
		includeActor(*gm.goal);

	if (!foundActor)
		return glm::vec3(0.0f);

	return (sceneMin + sceneMax) * 0.5f;
}
