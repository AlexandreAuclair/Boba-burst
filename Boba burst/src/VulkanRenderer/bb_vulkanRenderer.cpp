#include "bb_vulkanRenderer.h"
#include <cassert>

VulkanRenderer::VulkanRenderer(VulkanContext &context)
	: m_context(context)
{
	CreateDepthbuffer();
	CreateGBuffer();
	CreateRenderPass();
	CreateLightingResources();
	UpdateLightingDescriptorSet();

	// Le render pass d'éclairage (swapchain) existe ici : on peut construire le pipeline UI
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

	createAttachment(m_gBuffer.albedo,   vk::Format::eR8G8B8A8Srgb);
	createAttachment(m_gBuffer.normal,   vk::Format::eR16G16B16A16Sfloat);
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

	// ---------------------------------------------------------------------
	// A. RenderPass G-Buffer (3 Color Attachments + 1 Depth Attachment)
	// ---------------------------------------------------------------------
	{
		std::array<vk::AttachmentDescription, 4> attachments{};

		// Attachment 0 : Albedo
		attachments[0].setFormat(vk::Format::eR8G8B8A8Srgb);
		attachments[0].setSamples(vk::SampleCountFlagBits::e1);
		attachments[0].setLoadOp(vk::AttachmentLoadOp::eClear);
		attachments[0].setStoreOp(vk::AttachmentStoreOp::eStore);
		attachments[0].setInitialLayout(vk::ImageLayout::eUndefined);
		attachments[0].setFinalLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

		// Attachment 1 : Normal
		attachments[1].setFormat(vk::Format::eR16G16B16A16Sfloat);
		attachments[1].setSamples(vk::SampleCountFlagBits::e1);
		attachments[1].setLoadOp(vk::AttachmentLoadOp::eClear);
		attachments[1].setStoreOp(vk::AttachmentStoreOp::eStore);
		attachments[1].setInitialLayout(vk::ImageLayout::eUndefined);
		attachments[1].setFinalLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

		// Attachment 2 : Position
		attachments[2].setFormat(vk::Format::eR16G16B16A16Sfloat);
		attachments[2].setSamples(vk::SampleCountFlagBits::e1);
		attachments[2].setLoadOp(vk::AttachmentLoadOp::eClear);
		attachments[2].setStoreOp(vk::AttachmentStoreOp::eStore);
		attachments[2].setInitialLayout(vk::ImageLayout::eUndefined);
		attachments[2].setFinalLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

		// Attachment 3 : Depth
		attachments[3].setFormat(vk::Format::eD32Sfloat);
		attachments[3].setSamples(vk::SampleCountFlagBits::e1);
		attachments[3].setLoadOp(vk::AttachmentLoadOp::eClear);
		attachments[3].setStoreOp(vk::AttachmentStoreOp::eDontCare);
		attachments[3].setInitialLayout(vk::ImageLayout::eUndefined);
		attachments[3].setFinalLayout(vk::ImageLayout::eDepthStencilAttachmentOptimal);

		std::array<vk::AttachmentReference, 3> colorRefs{{
			{0, vk::ImageLayout::eColorAttachmentOptimal},
			{1, vk::ImageLayout::eColorAttachmentOptimal},
			{2, vk::ImageLayout::eColorAttachmentOptimal},
		}};

		vk::AttachmentReference depthRef{3, vk::ImageLayout::eDepthStencilAttachmentOptimal};

		vk::SubpassDescription subpass{};
		subpass.setPipelineBindPoint(vk::PipelineBindPoint::eGraphics);
		subpass.setColorAttachments(colorRefs);
		subpass.setPDepthStencilAttachment(&depthRef);

		// Dépendance pour garantir que l'écriture dans le G-Buffer est finie avant sa lecture
		vk::SubpassDependency dependency{};
		dependency.setSrcSubpass(0);
		dependency.setDstSubpass(VK_SUBPASS_EXTERNAL);
		dependency.setSrcStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput);
		dependency.setDstStageMask(vk::PipelineStageFlagBits::eFragmentShader);
		dependency.setSrcAccessMask(vk::AccessFlagBits::eColorAttachmentWrite);
		dependency.setDstAccessMask(vk::AccessFlagBits::eShaderRead);

		vk::RenderPassCreateInfo createInfo{};
		createInfo.setAttachments(attachments);
		createInfo.setSubpasses(subpass);
		createInfo.setDependencies(dependency);

		m_gBufferRenderPass = device.createRenderPassUnique(createInfo);
	}

	// ---------------------------------------------------------------------
	// B. RenderPass Lighting + UI (Swapchain Color Attachment)
	// ---------------------------------------------------------------------
	{
		vk::AttachmentReference colorRef{};
		colorRef.setAttachment(0);
		colorRef.setLayout(vk::ImageLayout::eColorAttachmentOptimal);

		vk::SubpassDescription subpass{};
		subpass.setPipelineBindPoint(vk::PipelineBindPoint::eGraphics);
		subpass.setColorAttachments(colorRef);

		vk::AttachmentDescription colorAttachment{};
		colorAttachment.setFormat(m_context.GetSwapChainImageFormat());
		colorAttachment.setSamples(vk::SampleCountFlagBits::e1);
		colorAttachment.setLoadOp(vk::AttachmentLoadOp::eClear);
		colorAttachment.setStoreOp(vk::AttachmentStoreOp::eStore);
		colorAttachment.setInitialLayout(vk::ImageLayout::eUndefined);
		colorAttachment.setFinalLayout(vk::ImageLayout::ePresentSrcKHR);

		vk::RenderPassCreateInfo createInfo{};
		createInfo.setAttachments(colorAttachment);
		createInfo.setSubpasses(subpass);

		m_lightingRenderPass = device.createRenderPassUnique(createInfo);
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
			*m_depthbufferImageView
		};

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

	// --- 2. Descriptor Set Layout (0: Albedo, 1: Normal, 2: Position, 3: LightUBO) ---
	std::array<vk::DescriptorSetLayoutBinding, 4> bindings{};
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

	vk::DescriptorSetLayoutCreateInfo layoutInfo{};
	layoutInfo.setBindings(bindings);
	m_lightingDescriptorSetLayout = device.createDescriptorSetLayoutUnique(layoutInfo);

	// --- 3. Descriptor Pool & Allocation ---
	std::array<vk::DescriptorPoolSize, 2> poolSizes{};
	poolSizes[0].setType(vk::DescriptorType::eCombinedImageSampler);
	poolSizes[0].setDescriptorCount(3);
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
		vk::DynamicState::eScissor
	};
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
	pipelineInfo.setRenderPass(*m_lightingRenderPass);
	pipelineInfo.setSubpass(0);

	m_lightingPipeline = device.createGraphicsPipelineUnique({}, pipelineInfo).value;
}

void VulkanRenderer::UpdateLightingDescriptorSet()
{
	std::array<vk::DescriptorImageInfo, 3> imageInfos{};
	imageInfos[0] = {*m_gBufferSampler, *m_gBuffer.albedo.view,   vk::ImageLayout::eShaderReadOnlyOptimal};
	imageInfos[1] = {*m_gBufferSampler, *m_gBuffer.normal.view,   vk::ImageLayout::eShaderReadOnlyOptimal};
	imageInfos[2] = {*m_gBufferSampler, *m_gBuffer.position.view, vk::ImageLayout::eShaderReadOnlyOptimal};

	vk::DescriptorBufferInfo bufferInfo{*m_lightUniformBuffer, 0, sizeof(DeferredLightUBO)};

	std::array<vk::WriteDescriptorSet, 4> writes{};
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

	m_swapChainFramebuffers.clear();
	m_gBufferFramebuffer.reset();

	m_depthbufferImageView.reset();
	m_depthbufferImage.reset();
	m_depthbufferImageMemory.reset();

	DestroyGBuffer();
	m_context.CleanUpSwapChain();

	m_context.CreateSwapChain();
	CreateDepthbuffer();
	CreateGBuffer();
	UpdateLightingDescriptorSet(); // Re-lier les nouvelles ImageViews du G-Buffer !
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
	SetCameraPosition(GameManager::get().players.front()->cam.GetPosition());
	
	BeginFrame();

	auto surfaceExtents = m_context.GetSurfaceExtents();
	auto &cmd = *m_perFrameInfos[m_currentFrameIndex].commandBuffer;

	vk::Viewport viewport{};
	viewport.setWidth(static_cast<float>(surfaceExtents.width));
	viewport.setHeight(static_cast<float>(surfaceExtents.height));
	viewport.setMinDepth(0.0f);
	viewport.setMaxDepth(1.0f);

	vk::Rect2D scissor{};
	scissor.setExtent(surfaceExtents);

	// ---------------------------------------------------------------------
	// PASSE 1 : G-BUFFER (Remplissage Albedo, Normal, Position + Depth)
	// ---------------------------------------------------------------------
	{
		std::array<vk::ClearValue, 4> clearValues{};
		clearValues[0].setColor({0.0f, 0.0f, 0.0f, 0.0f}); // Albedo
		clearValues[1].setColor({0.0f, 0.0f, 0.0f, 0.0f}); // Normal
		clearValues[2].setColor({0.0f, 0.0f, 0.0f, 0.0f}); // Position
		clearValues[3].setDepthStencil({1.0f, 0});          // Depth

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
	// PASSE 2 : ÉCLAIRAGE DEFERRED + INTERFACE UTILISATEUR (Swapchain)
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

		// 2b. Rendu des éléments non éclairés (skybox) sur la swapchain
		if (m_scene)
		{
			DrawInfo unlitInfo{};
			unlitInfo.commandBuffer = cmd;
			unlitInfo.renderPass = *m_lightingRenderPass;
			unlitInfo.phase = RenderPhase::ForwardUnlit;
			m_scene->Draw(unlitInfo);
		}

		// 2a. Rendu de l'éclairage plein écran à partir du G-Buffer
		cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *m_lightingPipeline);
		cmd.bindDescriptorSets(
			vk::PipelineBindPoint::eGraphics,
			*m_lightingPipelineLayout,
			0,
			{m_lightingDescriptorSet},
			{});
		cmd.draw(3, 1, 0, 0);

		

		// 2c. Rendu de l'interface utilisateur par-dessus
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