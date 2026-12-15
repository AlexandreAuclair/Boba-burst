// UI RENDERER - BOBA BURST
// Implémentation du rendu UI et de la gestion des textures Vulkan.

#include "UIRenderer.h"
#include "../UILayout.h"
#include <array>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <utility>

//#define STB_IMAGE_IMPLEMENTATION
#include "../../stb_image.h"


#include "../Elements/UIImage.h"
#include "../Elements/UIText.h"


namespace
{
    // Capacité initiale du pool : un Descriptor Set par texture.
    constexpr uint32_t kMaxUITextures = 64;
}


/// @brief Initialise les ressources Vulkan nécessaires au rendu des interfaces 2D
/// @param context Contexte Vulkan donnant accès au device, à la queue et à la mémoire
/// @param renderpass Render pass dans lequel le pipeline UI sera utilisé
/// @note L'ordre de création est important : le pipeline dépend du layout, et les descriptor sets dépendent des textures et du layout
UIRenderer::UIRenderer(
	VulkanContext& context,
	vk::RenderPass renderpass) : 
	m_context{ context } {

	// Définir la disposition des ressources
    CreateUIDescriptorSetLayout();

	// Créer la réserve de descriptor sets
	CreateUIDescriptorPool(kMaxUITextures);

	// 3. Creer graphique pipeline 2D
	CreateUIPipeline(renderpass);

	// Charger les textures nécessaires
	LoadTexture("pause", "assets/images/menu_pause_version_2.png");
    LoadTexture("victory", "assets/images/victory_screen.png");
	LoadTexture("honey", "assets/images/honey_jar_cartoon_boost.png");
	LoadTexture("button_bg", "assets/images/button_reference.png");


	// Charger l'atlas PNG sur le GPU
	LoadTexture("verdana", "assets/fonts/verdana_police.png");

	// Charger les informations typographiques en RAM (ID doit être celui de l'ATLAS chargée avec LoadTexture() !!!!)
	if (!m_verdanaFont.Load(
		"assets/fonts/verdana_police.fnt",
		"verdana"))
	{
		throw std::runtime_error("Impossible de charger Verdana");
	}

	// Test bouton (pas destiné à rester ici)
	m_testButton = std::make_unique<UIButton>("Reprendre_test", UIRect{500,500,500,200}, "button_bg", "Reprendre", m_verdanaFont, 64.0f);
}


// ======================================================
// CHARGEMENT DES TEXTURES
// ======================================================

// Charge une texture et conserve ses ressources dans le conteneur UI.
void UIRenderer::LoadTexture(
    const std::string& id,
    const std::string& path)
{
    // Un identifiant déjà utilisé ne doit pas déclencher de nouvel upload.
    if (m_textures.contains(id))
    {
        return;
    }

    // 1. Charger l'image et créer les ressources GPU.
    VulkanTexture texture = CreateTexture(path);

    // 2. Allouer et configurer le Descriptor Set associé.
    AllocateDescriptorSet(texture);

    // 3. Transférer la propriété des ressources Unique dans la map.
    m_textures.emplace(id, std::move(texture));
}


/// @brief Charge une image et crée les ressources Vulkan nécessaires à sa lecture
/// @param path Chemin du fichier image à charger (PNG dans notre UI)
/// @return Texture contenant ses dimensions, son image GPU, sa mémoire, son image view et son sampler
UIRenderer::VulkanTexture UIRenderer::CreateTexture(const std::string& path){
   
    VulkanTexture tex;

	// ---------- 1. Charger les fichiers sur CPU avec stb_image (4 canaux RGBA, 8 bits chacun) ----------
	int width = 0, height = 0, channels = 0;
	stbi_uc* pixels = stbi_load(path.c_str(), &width, &height, &channels, STBI_rgb_alpha);
	if (!pixels)
		throw std::runtime_error("Impossible de charger la texture : " + path);

	// -- Chargement reussi, stocker dimensions textures -- // 
	tex.width = static_cast<uint32_t>(width);
	tex.height = static_cast<uint32_t>(height);

	// Taille des données en octets : largeur × hauteur × 4 canaux de 1 octet
	vk::DeviceSize imageSize = static_cast<vk::DeviceSize>(width) * height * 4;
	auto device = m_context.GetDevice();

	// ---------- 2. Buffer intermédiaire (staging) visible par le CPU, source du transfert GPU----------
	auto stagingInfo = vk::BufferCreateInfo{};
	stagingInfo.setSize(imageSize);
	stagingInfo.setUsage(vk::BufferUsageFlagBits::eTransferSrc);
	auto stagingBuffer = device.createBufferUnique(stagingInfo);

	// Allouer une mémoire compatible avec le buffer, accessible au CPU
	auto stagingReqs = device.getBufferMemoryRequirements(*stagingBuffer);
	auto stagingAlloc = vk::MemoryAllocateInfo{};
	stagingAlloc.setAllocationSize(stagingReqs.size);
	stagingAlloc.setMemoryTypeIndex(m_context.GetMemoryTypeIndex(
		stagingReqs.memoryTypeBits,
		vk::MemoryPropertyFlagBits::eHostVisible |
		vk::MemoryPropertyFlagBits::eHostCoherent));
	auto stagingMemory = device.allocateMemoryUnique(stagingAlloc);
	device.bindBufferMemory(*stagingBuffer, *stagingMemory, 0);

	// Mapper la mémoire Vulkan dans l’espace d’adressage CPU, copier les pixels,
    // puis libérer le tableau alloué par stb_image (la copie est conservée)
	void* data = device.mapMemory(*stagingMemory, 0, imageSize);
	std::memcpy(data, pixels, static_cast<size_t>(imageSize));
	device.unmapMemory(*stagingMemory);
	stbi_image_free(pixels);

	// ---------- 3. Créer l’image finale, optimisée pour être utilisée par le GPU ----------

	// Format sRGB : le GPU convertit en linéaire à la lecture, ce qui est correct avec une swapchain sRGB.
	auto imageInfo = vk::ImageCreateInfo{};
	imageInfo.setImageType(vk::ImageType::e2D);
	imageInfo.setFormat(vk::Format::eR8G8B8A8Srgb);
	imageInfo.setExtent({ static_cast<uint32_t>(width), static_cast<uint32_t>(height), 1 });
	imageInfo.setMipLevels(1);
	imageInfo.setArrayLayers(1);
	imageInfo.setSamples(vk::SampleCountFlagBits::e1);
	imageInfo.setTiling(vk::ImageTiling::eOptimal);
	imageInfo.setUsage(vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eSampled);
	imageInfo.setInitialLayout(vk::ImageLayout::eUndefined);
	tex.m_uiImage = device.createImageUnique(imageInfo);

	auto imageReqs = device.getImageMemoryRequirements(*(tex.m_uiImage));
	auto imageAlloc = vk::MemoryAllocateInfo{};
	imageAlloc.setAllocationSize(imageReqs.size);
	imageAlloc.setMemoryTypeIndex(m_context.GetMemoryTypeIndex(
		imageReqs.memoryTypeBits, vk::MemoryPropertyFlagBits::eDeviceLocal));
	tex.m_uiImageMemory = device.allocateMemoryUnique(imageAlloc);
	device.bindImageMemory(*(tex.m_uiImage), *(tex.m_uiImageMemory), 0);

	// ---------- 4. Enregistrer le transfert du staging buffer vers l’image GPU ----------
	auto cmdAlloc = vk::CommandBufferAllocateInfo{};
	cmdAlloc.setCommandPool(m_context.GetCommandPool());
	cmdAlloc.setLevel(vk::CommandBufferLevel::ePrimary);
	cmdAlloc.setCommandBufferCount(1);
	auto cmdBuffers = device.allocateCommandBuffersUnique(cmdAlloc);
	auto& cmd = cmdBuffers[0];

	auto beginInfo = vk::CommandBufferBeginInfo{};
	beginInfo.setFlags(vk::CommandBufferUsageFlagBits::eOneTimeSubmit);
	cmd->begin(beginInfo);

	auto range = vk::ImageSubresourceRange{ vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1 };

	// Undefined -> TransferDst
	auto toTransfer = vk::ImageMemoryBarrier{};
	toTransfer.setOldLayout(vk::ImageLayout::eUndefined);
	toTransfer.setNewLayout(vk::ImageLayout::eTransferDstOptimal);
	toTransfer.setSrcQueueFamilyIndex(vk::QueueFamilyIgnored);
	toTransfer.setDstQueueFamilyIndex(vk::QueueFamilyIgnored);
	toTransfer.setImage(*tex.m_uiImage);
	toTransfer.setSubresourceRange(range);
	toTransfer.setSrcAccessMask({});
	toTransfer.setDstAccessMask(vk::AccessFlagBits::eTransferWrite);
	cmd->pipelineBarrier(
		vk::PipelineStageFlagBits::eTopOfPipe,
		vk::PipelineStageFlagBits::eTransfer,
		{}, {}, {}, toTransfer);

	auto region = vk::BufferImageCopy{};
	region.setImageSubresource({ vk::ImageAspectFlagBits::eColor, 0, 0, 1 });
	region.setImageExtent({ static_cast<uint32_t>(width), static_cast<uint32_t>(height), 1 });
	cmd->copyBufferToImage(
		*stagingBuffer, *(tex.m_uiImage),
		vk::ImageLayout::eTransferDstOptimal, region);

	// TransferDst -> ShaderReadOnly
	auto toShader = toTransfer;
	toShader.setOldLayout(vk::ImageLayout::eTransferDstOptimal);
	toShader.setNewLayout(vk::ImageLayout::eShaderReadOnlyOptimal);
	toShader.setSrcAccessMask(vk::AccessFlagBits::eTransferWrite);
	toShader.setDstAccessMask(vk::AccessFlagBits::eShaderRead);
	cmd->pipelineBarrier(
		vk::PipelineStageFlagBits::eTransfer,
		vk::PipelineStageFlagBits::eFragmentShader,
		{}, {}, {}, toShader);

	cmd->end();

	// Soumettre les commandes enregistrées à la queue : le GPU exécute le transfert
	vk::CommandBuffer cmdHandle = *cmd;
	auto submitInfo = vk::SubmitInfo{};
	submitInfo.setCommandBuffers(cmdHandle);
	m_context.GetQueue().submit(submitInfo);
	m_context.GetQueue().waitIdle(); // Attendre la fin du transfert avant la destruction des ressources temporaires


	// ---------- 5. Créer l’image view : décrit comment le shader accède à l’image ----------
	auto viewInfo = vk::ImageViewCreateInfo{};
	viewInfo.setImage(*(tex.m_uiImage));
	viewInfo.setViewType(vk::ImageViewType::e2D);
	viewInfo.setFormat(vk::Format::eR8G8B8A8Srgb);
	viewInfo.setSubresourceRange(range);
	tex.m_uiImageView = device.createImageViewUnique(viewInfo);

	// ---------- 6. Créer le sampler : définit le filtrage et le comportement aux bords de la texture ----------
    // Filtrage linéaire : interpolation des texels voisins à l’agrandissement/réduction
    // ClampToEdge : éviter la répétition de la texture hors de ses bords
	auto samplerInfo = vk::SamplerCreateInfo{};
	samplerInfo.setMagFilter(vk::Filter::eLinear);
	samplerInfo.setMinFilter(vk::Filter::eLinear);
	samplerInfo.setMipmapMode(vk::SamplerMipmapMode::eLinear);
	samplerInfo.setAddressModeU(vk::SamplerAddressMode::eClampToEdge);			// pour arreter la texture aux limites du PNG
	samplerInfo.setAddressModeV(vk::SamplerAddressMode::eClampToEdge);
	samplerInfo.setAddressModeW(vk::SamplerAddressMode::eClampToEdge);
	tex.m_uiSampler = device.createSamplerUnique(samplerInfo);

	// Print debug pour dire que la texture est chargee + dimensions en pixels (à supprimer quand le dev sera fini)
	std::cout << "Texture UI chargee : " << tex.width << " x " << tex.height << std::endl;

    return tex;

}


// ======================================================
// COMPATIBILITE AVEC L'ANCIENNE UI (TEMPORAIRE)
// ======================================================

// Retourner les demi-dimensions de la texture en NDC
UIPushConstants UIRenderer::GetPauseMenuSize(
	uint32_t framebufferWidth,
	uint32_t framebufferHeight) 
	const {
	const VulkanTexture& texture = m_textures.at("pause");

	return CalculateTextureSize(
		texture.width,
		texture.height,
		framebufferWidth,
		framebufferHeight);
}


// ======================================================
// RENDU UI
// ======================================================

void UIRenderer::Draw(
    vk::CommandBuffer commandBuffer,
    vk::Extent2D extent,
    UIScreen screen,
	const UIInput& input)
{
    // Pas de rendu UI en mode Default pour ce prototype
    if (screen == UIScreen::Default ||
        extent.width == 0 || extent.height == 0)
    {
        return;
    }

	// // Test si input est bien capté - Ok
	// if (screen == UIScreen::Pause && input.leftPressed)
	// {
	// 	std::cout << "Clic souris : "
	// 			<< input.mouseX << ", "
	// 			<< input.mouseY << '\n';
	// }

    // 1. Activer le pipeline UI commun à tous les dessins
    commandBuffer.bindPipeline(
        vk::PipelineBindPoint::eGraphics, *m_ui_pipeline);

    // 2. Configurer le viewport (Zone où on VEUT dessiner)
    vk::Viewport viewport{};
    viewport.setX(0.0f);
    viewport.setY(0.0f);
    viewport.setWidth(static_cast<float>(extent.width));
    viewport.setHeight(static_cast<float>(extent.height));
    viewport.setMinDepth(0.0f);
    viewport.setMaxDepth(1.0f);
    commandBuffer.setViewport(0, { viewport });

    // 3. Configurer le scissor (Zone où on PEUT dessiner)
    vk::Rect2D scissor{};
    scissor.setOffset({ 0, 0 });
    scissor.setExtent(extent);
    commandBuffer.setScissor(0, { scissor });


	// Test bouton cliquable
	if (screen == UIScreen::Pause && m_testButton)
	{
		// Récupérer les coordonnées logiques de la souris.
		const UIPoint mouse = CalculateCanvasMousePosition(
			input,
			extent.width,
			extent.height
		);
		
		// Actualiser l'état du bouton.
		if (m_testButton->Update(
			mouse.x,
			mouse.y,
			input.leftDown,
			input.leftPressed))
			{
				std::cout << "Bouton Reprendre clique !\n";
			}
			
			// Dessiner le bouton avec son apparence actualisée.
			m_testButton->Draw(*this, commandBuffer, extent);
	}

    // 4. Test temporaire : trois textures indépendantes
    UIImage pause(
		"menu_pause",
		{100.0f, 100.0f, 300.0f, 300.0f},
		"pause"
	);
	
	UIImage victory(
		"menu_victoire",
		{1100.0f, 500.0f, 500.0f, 500.0f},
		"victory"
	);
	
	UIImage honey(
		"icone_bonus",
		{200.0f, 800.0f, 200.0f, 200.0f},
		"honey"
	);

	const UIRect rec{100, 100, 400, 400};
	// Devrait afficher le quart supérieur gauche
	const UVRect uv{0.0f, 0.0f, 0.5f,0.5f};

	DrawImage(commandBuffer, extent, rec, "victory", uv);

	////////////////////////////////
	// Test d'affichage d'un texte

	// Doit être en rouge
	UIText titre(
		"titre_test",
		{960.0f, 50.0f, 800.0f, 100.0f},
		"BOBA BURST",
		m_verdanaFont,
		128.0f,
		{255,0,0,255}
	);

	// Doit être en vert transparent
	UIText texte1(
		"test1",
		{1600.0f, 900.0f, 800, 100},
		"Vitesse : 120 km/h",
		m_verdanaFont,
		24.0f,
		{0,255,0,100}
	);

	// Doit être en bleu opaque
	UIText texte2(
		"test2",
		{960.0f, 150.0f, 800, 100},
		"Temps : 01:24",
		m_verdanaFont,
		48.0f,
		{0,0,255}
	);

	texte2.SetColor(UIColor{255,255,255});

		// Compteur temporaire pour tester le texte dynamique.
	static unsigned int frameCounter = 0;

	UIText compteur(
		"compteur",
		{100, 700, 800, 100},
		"",
		m_verdanaFont,
		48.0f
	);

	compteur.SetText(
		"Frame : " + std::to_string(++frameCounter)
	);

	compteur.Draw(*this, commandBuffer, extent);

	// Commandes de dessin
	titre.Draw(*this, commandBuffer, extent);
	texte1.Draw(*this, commandBuffer, extent);
	texte2.Draw(*this, commandBuffer, extent);
	///////////////////////////////////////

	// //honey.SetVisible(false);
	// victory.SetPosition(800,400);
	// honey.SetSize(200,200);
	// honey.SetTexture("victory");
	
	// // Dessiner nos trois objets UI.
	// pause.Draw(*this, commandBuffer, extent);
	// victory.Draw(*this, commandBuffer, extent);
	// honey.Draw(*this, commandBuffer, extent);
}


void UIRenderer::DrawImage(
    vk::CommandBuffer commandBuffer,
    vk::Extent2D extent,
    const UIRect& rect,
    const std::string& textureId,
	const UVRect& uvRect,
	const UIColor& color)
{
    // 1. Calculer et vérifier la transformation du rectangle.
    UIPushConstants pushConstant =
        CalculateUITransform(rect, extent.width, extent.height);

    if (pushConstant.halfWidth <= 0.0f ||
        pushConstant.halfHeight <= 0.0f)
    {
        return;
    }

	// 1.1. Définir la région de texture à échantillonner
	pushConstant.uMin = uvRect.uMin;
	pushConstant.vMin = uvRect.vMin;
	pushConstant.uMax = uvRect.uMax;
	pushConstant.vMax = uvRect.vMax;

	// 1.2. Définir la région de texture à échantillonner (valeur entre 0 et 1 à passer au fragment shader)
	pushConstant.rouge = color.GetRed() / 255.0f;
	pushConstant.vert = color.GetGreen() / 255.0f;
	pushConstant.bleu = color.GetBlue() / 255.0f;
	pushConstant.alpha = color.GetAlpha() / 255.0f;

    // 2. Rechercher la texture sans la copier
    const auto it = m_textures.find(textureId);
    if (it == m_textures.end())
    {
        std::cerr << "Texture UI introuvable : "
                  << textureId << std::endl;
        return;
    }

    const VulkanTexture& texture = it->second;

    // 3. Sélectionner les ressources de la texture.
    commandBuffer.bindDescriptorSets(
        vk::PipelineBindPoint::eGraphics,
        *m_ui_pipelineLayout,
        0,
        texture.m_descriptorSet,
        {}
    );

    // 4. Transmettre la transformation au Vertex Shader.
    commandBuffer.pushConstants(
        *m_ui_pipelineLayout,
        vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment,
        0,
        sizeof(UIPushConstants),
        &pushConstant
    );

    // 5. Dessiner les deux triangles du rectangle.
    commandBuffer.draw(6, 1, 0, 0);
}


// ======================================================
// CREATION DU PIPELINE UI
// ======================================================

// Creation pipeline 2D pour UI au-dessus de la 3D
void UIRenderer::CreateUIPipeline(vk::RenderPass renderPass) {

    // Déclaration des shaders
    auto vsModule = m_context.CreateShaderModuleFromFile("./shaders_out/ui.vert.spv");
    auto psModule = m_context.CreateShaderModuleFromFile("./shaders_out/ui.frag.spv");

    std::array<vk::PipelineShaderStageCreateInfo, 2> shaderStages;
    shaderStages[0].setModule(*vsModule);
    shaderStages[0].setStage(vk::ShaderStageFlagBits::eVertex);
    shaderStages[0].setPName("main");

    shaderStages[1].setModule(*psModule);
    shaderStages[1].setStage(vk::ShaderStageFlagBits::eFragment);
    shaderStages[1].setPName("main");


    // Pas de vertex buffer car le vertex shader cree les sommets direct
    vk::PipelineVertexInputStateCreateInfo vertexInputState{};

    auto inputAssemblyState = vk::PipelineInputAssemblyStateCreateInfo{};
    inputAssemblyState.setTopology(vk::PrimitiveTopology::eTriangleList);

    // Désactiver test de profondeur pour 2D
    auto depthStencilState = vk::PipelineDepthStencilStateCreateInfo{};
    depthStencilState.setDepthWriteEnable(VK_FALSE);
    depthStencilState.setDepthTestEnable(VK_FALSE);


    // Gérer la rasterization
    auto rasterizationState = vk::PipelineRasterizationStateCreateInfo{};
    rasterizationState.setLineWidth(1.0f);

    // DESACTIVER le culling car ça sert à rien
    rasterizationState.setCullMode(vk::CullModeFlagBits::eNone);

    // Remplir les triangles
    rasterizationState.setPolygonMode(vk::PolygonMode::eFill);

    // Viewport et scissor
    auto viewportState = vk::PipelineViewportStateCreateInfo{};
    viewportState.viewportCount = 1;
    viewportState.scissorCount = 1;

	// Descriptor Set Layout déjà créé dans le constructeur avec CreateUIDescriptorSetLayout();
	vk::DescriptorSetLayout setLayout = *m_uiDescriptorSetLayout;

	// Création du Pipeline Layout
	vk::PipelineLayoutCreateInfo layoutInfo{};
	layoutInfo.setSetLayouts(setLayout);


	// Ajout du push constant pour avoir bon dimensionnement UI
	//////////////
	vk::PushConstantRange pushConstantRange{};

	// Vertex Shader aura accès aux infos + Fragment shader
	pushConstantRange.setStageFlags(
		vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment
	);

	pushConstantRange.setOffset(0);

	// Taille que l'on pousse
	pushConstantRange.setSize(
		sizeof(UIPushConstants)
	);

	// Ajouter les infos du push constant au layout
	layoutInfo.setPushConstantRanges(pushConstantRange);
	/////////////////////

	m_ui_pipelineLayout =
		m_context.GetDevice().createPipelineLayoutUnique(layoutInfo);

    // Color attachement
    auto colorAttachmentBlendState = vk::PipelineColorBlendAttachmentState{};

	// Alpha blending activé (maintenant on doit définir comme faire le mélange : C_finale = C_source * Alpha_source + C_dest * (1 - Alpha_source)
	colorAttachmentBlendState.setBlendEnable(VK_TRUE);

	// ==================================================
	// Mélange des composantes RGB
	// ==================================================

	// Couleur source multipliée par son alpha
	colorAttachmentBlendState.setSrcColorBlendFactor(vk::BlendFactor::eSrcAlpha);

	// Couleur destination multipliée par (1 - alpha)
	colorAttachmentBlendState.setDstColorBlendFactor(vk::BlendFactor::eOneMinusSrcAlpha);

	// Additionner les deux contributions
	colorAttachmentBlendState.setColorBlendOp(vk::BlendOp::eAdd);
	

	// ==================================================
	// Mélange de la composante Alpha
	// ==================================================

	colorAttachmentBlendState.setSrcAlphaBlendFactor(
		vk::BlendFactor::eOne
	);
	
	colorAttachmentBlendState.setDstAlphaBlendFactor(
		vk::BlendFactor::eOneMinusSrcAlpha
	);
	
	colorAttachmentBlendState.setAlphaBlendOp(
		vk::BlendOp::eAdd
	);

	// Autoriser l'écriture des quatre composantes RGBA
    colorAttachmentBlendState.colorWriteMask =
        vk::ColorComponentFlagBits::eR |
        vk::ColorComponentFlagBits::eG |
        vk::ColorComponentFlagBits::eB |
        vk::ColorComponentFlagBits::eA;

    std::array<vk::PipelineColorBlendAttachmentState, 1> colorAttachmentBlendStates = { colorAttachmentBlendState };
   
	auto colorBlendState = vk::PipelineColorBlendStateCreateInfo{};
    colorBlendState.setAttachments(colorAttachmentBlendStates);


    std::array<vk::DynamicState, 2> dynamicStates = { vk::DynamicState::eViewport, vk::DynamicState::eScissor };
    auto dynamicState = vk::PipelineDynamicStateCreateInfo{};
    dynamicState.setDynamicStates(dynamicStates);

    auto multisampleState = vk::PipelineMultisampleStateCreateInfo{};
    multisampleState.rasterizationSamples = vk::SampleCountFlagBits::e1;

    vk::GraphicsPipelineCreateInfo createInfo = {};
    createInfo.setStages(shaderStages);
    createInfo.setRenderPass(renderPass);
    createInfo.setLayout(*m_ui_pipelineLayout);
    createInfo.setSubpass(0);
    createInfo.setPVertexInputState(&vertexInputState);
    createInfo.setPInputAssemblyState(&inputAssemblyState);
    createInfo.setPRasterizationState(&rasterizationState);
    createInfo.setPDepthStencilState(&depthStencilState);
    createInfo.setPViewportState(&viewportState);
    createInfo.setPDynamicState(&dynamicState);
    createInfo.setPColorBlendState(&colorBlendState);
    createInfo.setPMultisampleState(&multisampleState);

    auto result = m_context.GetDevice().createGraphicsPipelineUnique({}, createInfo);
    m_ui_pipeline = std::move(result.value);
}


// ======================================================
// GESTION DES DESCRIPTOR SETS
// ======================================================

// Creation de la disposition du descriptor set
// Descriptor set 0 et binding 0 <= texture du menu
void UIRenderer::CreateUIDescriptorSetLayout() {
	auto device = m_context.GetDevice();

	// Une seule ressource : notre texture PNG
	vk::DescriptorSetLayoutBinding binding{};

	// Ressource est au binding 0 dans le fragment shader
	binding.setBinding(0);
	binding.setDescriptorType(
		vk::DescriptorType::eCombinedImageSampler
	);

	// DescriptorCount = 1 => 1 seule texture declaree
	binding.setDescriptorCount(1);
	binding.setStageFlags(
		vk::ShaderStageFlagBits::eFragment
	);

	auto layoutInfo = vk::DescriptorSetLayoutCreateInfo{};
	layoutInfo.setBindings(binding);

	// On met toutes les infos sur le descriptor set dans ce parametre
	m_uiDescriptorSetLayout =
		device.createDescriptorSetLayoutUnique(layoutInfo);
}


void UIRenderer::CreateUIDescriptorPool(uint32_t maxTextures){

	auto device = m_context.GetDevice();

	// Creation du descriptor pool avec maxTextures DescriptorSets disponibles dans le pool
	vk::DescriptorPoolSize poolSize{};
	poolSize.setType(vk::DescriptorType::eCombinedImageSampler);
	poolSize.setDescriptorCount(maxTextures);

	// Nombre maximal de Descriptor Sets pouvant être alloués
	auto poolInfo = vk::DescriptorPoolCreateInfo{};
	poolInfo.setMaxSets(maxTextures);
	poolInfo.setPoolSizes(poolSize);

	m_uiDescriptorPool = device.createDescriptorPoolUnique(poolInfo);
}


void UIRenderer::AllocateDescriptorSet(VulkanTexture& texture)
{
    auto device = m_context.GetDevice();

    // ==================================================
    // 1. Allouer un seul Descriptor Set depuis le pool
    // ==================================================

    vk::DescriptorSetLayout layout = *m_uiDescriptorSetLayout;

    vk::DescriptorSetAllocateInfo allocateInfo{};
    allocateInfo.setDescriptorPool(*m_uiDescriptorPool);
    allocateInfo.setSetLayouts(layout);

    auto sets = device.allocateDescriptorSets(allocateInfo);

    // Associer le Descriptor Set à notre texture.
    texture.m_descriptorSet = sets[0];

    // ==================================================
    // 2. Décrire la texture accessible par le shader
    // ==================================================

    vk::DescriptorImageInfo textureInfo{};
    textureInfo.setSampler(*texture.m_uiSampler);
    textureInfo.setImageView(*texture.m_uiImageView);
    textureInfo.setImageLayout(
        vk::ImageLayout::eShaderReadOnlyOptimal
    );

    // ==================================================
    // 3. Configurer le binding 0 du Descriptor Set
    // ==================================================

    vk::WriteDescriptorSet write{};
    write.setDstSet(texture.m_descriptorSet);
    write.setDstBinding(0);
    write.setDstArrayElement(0);
    write.setDescriptorType(
        vk::DescriptorType::eCombinedImageSampler
    );
    write.setImageInfo(textureInfo);
    write.setDescriptorCount(1);

    device.updateDescriptorSets(write, {});
}
