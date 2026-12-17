#include "bb_gameScene.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <stdexcept>

// Include de debug pour connaître le répertoire de travail courant
#include <filesystem>
#include <iostream>

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <cmath>
#include <limits>
#include <vector>

GameScene::GameScene(
    VulkanContext &context)
    : m_context(context)
{
    CreateVertexBuffer();
    CreateIndexBuffer();

    CreateTextureResources();

    for (auto &[name, tex] : GameManager::get().textures)
    {
        SendTextureToGPU(*tex);
    }
    CreatePipelineLayout();
}

GameScene::~GameScene() {}

void GameScene::Update(double dt)
{
    Scene::Update(dt);
}

void GameScene::EnsureBillboardQuadMesh()
{
    if (m_billboardQuadMesh && m_billboardVertexBuffer && m_billboardIndexBuffer && m_billboardIndexCount > 0)
    {
        return;
    }

    // Match this vertex layout to the struct used by actor.mesh->vertexBuffer
    std::vector<Sommet> vertices = {
        {{-0.5f, -0.5f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f}},
        {{ 0.5f, -0.5f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 1.0f}},
        {{ 0.5f,  0.5f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f}},
        {{-0.5f,  0.5f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f}},
    };

    std::vector<uint32_t> indices = {
        0, 1, 2,
        2, 3, 0,
    };

    m_billboardIndexCount = static_cast<uint32_t>(indices.size());

    CreateAndUploadBuffer(
        vertices.data(),
        sizeof(Sommet) * vertices.size(),
        vk::BufferUsageFlagBits::eVertexBuffer,
        m_billboardVertexBuffer,
        m_billboardVertexBufferMemory);

    CreateAndUploadBuffer(
        indices.data(),
        sizeof(uint32_t) * indices.size(),
        vk::BufferUsageFlagBits::eIndexBuffer,
        m_billboardIndexBuffer,
        m_billboardIndexBufferMemory);

    m_billboardQuadMesh = std::make_shared<Mesh>();
    m_billboardQuadMesh->indexes = indices;
    m_billboardQuadMesh->localBounds.min = glm::vec3(-0.5f, -0.5f, -0.01f);
    m_billboardQuadMesh->localBounds.max = glm::vec3( 0.5f,  0.5f,  0.01f);
}

void GameScene::DrawBillboard(
    const std::unique_ptr<Billboard>& billboard,
    const vk::CommandBuffer &cmd,
    const glm::mat4 &viewProjMat,
    const glm::mat4 &cameraWorldMat,
    const Frustum &frustum,
    vk::DescriptorSet fallbackDescriptorSet)
{
    EnsureBillboardQuadMesh();
    if (!billboard || !m_billboardQuadMesh || !m_billboardVertexBuffer || !m_billboardIndexBuffer || m_billboardIndexCount == 0)
    {
        return;
    }

    const auto &tr = billboard->GetTransform();

    glm::mat4 billboardRot(1.0f);
    billboardRot[0] = glm::vec4(glm::normalize(glm::vec3(cameraWorldMat[0])), 0.0f);
    billboardRot[1] = glm::vec4(glm::normalize(glm::vec3(cameraWorldMat[1])), 0.0f);
    billboardRot[2] = glm::vec4(glm::normalize(glm::vec3(cameraWorldMat[2])), 0.0f);

    glm::mat4 worldMat = glm::translate(glm::mat4(1.0f), tr.position)
                       * billboardRot
                       * glm::scale(glm::mat4(1.0f), tr.scale);

    AABB worldBounds = AABB::TransformBounds(m_billboardQuadMesh->localBounds, worldMat);
    if (!frustum.Intersects(worldBounds))
    {
        return;
    }

    vk::DescriptorSet descriptorSet = (billboard->texture && billboard->texture->descriptorSet)
                                            ? billboard->texture->descriptorSet
                                            : fallbackDescriptorSet;
    if (!descriptorSet)
    {
        return;
    }

    cmd.bindDescriptorSets(
        vk::PipelineBindPoint::eGraphics,
        *m_pipelineLayout,
        0,
        {descriptorSet},
        {});

    cmd.bindVertexBuffers(0, {*m_billboardVertexBuffer}, {0});
    cmd.bindIndexBuffer(*m_billboardIndexBuffer, 0, vk::IndexType::eUint32);

    Matrices pushMatrices{};
    pushMatrices.worldMatrix = worldMat;
    // Utiliser viewProjMat pour la caméra (et non lightViewProjMat)
    pushMatrices.worldViewProjMatrix = viewProjMat * worldMat;

    cmd.pushConstants(
        *m_pipelineLayout,
        vk::ShaderStageFlagBits::eVertex,
        0,
        sizeof(Matrices),
        &pushMatrices);

    cmd.drawIndexed(m_billboardIndexCount, 1, 0, 0, 0);
}

void GameScene::Draw(const DrawInfo &drawInfo)
{
    if (drawInfo.phase != RenderPhase::GBuffer && drawInfo.phase != RenderPhase::ForwardUnlit && drawInfo.phase != RenderPhase::ShadowMap)
    {
        return;
    }

    auto surfaceExtents = m_context.GetSurfaceExtents();
    if (surfaceExtents.width == 0 || surfaceExtents.height == 0)
    {
        return;
    }

    auto &cmd = drawInfo.commandBuffer;
    auto &gm = GameManager::get();

    // 1. Calcul des matrices caméra et du frustum
    float aspectRatio = static_cast<float>(surfaceExtents.width) / static_cast<float>(surfaceExtents.height);
    glm::mat4 projMat;
    glm::mat4 viewMat;

    if (!gm.players.empty() && gm.players[0])
    {
        const Camera &cam = gm.players[0]->cam;
        projMat = cam.GetProjectionMatrix(aspectRatio);
        viewMat = cam.GetViewMatrix();
    }
    else
    {
        projMat = glm::perspective(glm::pi<float>() * 0.25f, aspectRatio, 0.1f, 1000.f);
        viewMat = glm::lookAt(glm::vec3(0.0f, 2.0f, 5.0f), glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    }

    //Billboard mats
    glm::mat4 cameraWorldMat = glm::inverse(viewMat);
    glm::mat3 cameraRotation = glm::transpose(glm::mat3(viewMat));
    glm::vec3 cameraPosition = glm::vec3(cameraWorldMat[3]);

    glm::mat4 viewProjMat = projMat * viewMat;

    Frustum frustum;
    frustum.Update(viewProjMat);

    // 2. Fonction d'aide commune pour dessiner un Actor
    auto drawActor = [&](const Actor &actor)
    {
        if (!actor.mesh || actor.mesh->indexes.empty())
            return;

        // Vérifier que la texture ET son descriptorSet existent avant de dessiner !
        if (!actor.texture || !actor.texture->descriptorSet)
        {
            return;
        }

        // Calcul de la matrice monde et test de visibilité (frustum culling)
        glm::mat4 worldMat = glm::mat4(1.0f);

        worldMat = glm::translate(worldMat, actor.GetTransform().position);
        worldMat = glm::rotate(worldMat, glm::radians(actor.GetTransform().rotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
        worldMat = glm::rotate(worldMat, glm::radians(actor.GetTransform().rotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
        worldMat = glm::rotate(worldMat, glm::radians(actor.GetTransform().rotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
        worldMat = glm::scale(worldMat, actor.GetTransform().scale);
        

        if (drawInfo.phase != RenderPhase::ShadowMap)
        {
            AABB worldBounds = AABB::TransformBounds(actor.mesh->localBounds, worldMat);
            if (!frustum.Intersects(worldBounds) && drawInfo.phase != RenderPhase::ShadowMap)
            {
                return;
            }
        }

        if (drawInfo.phase != RenderPhase::ShadowMap)
        {
            // Liaison du descriptor set (texture de l'acteur ou fallback sur la première texture chargée)
            vk::DescriptorSet descriptorSet = (actor.texture && actor.texture->descriptorSet)
                                                  ? actor.texture->descriptorSet
                                                  : ((!gm.textures.empty() && gm.textures.begin()->second) ? gm.textures.begin()->second->descriptorSet : vk::DescriptorSet{});

            if (!descriptorSet)
            {
                Logger::Warn("Actor ignoré au rendu : aucune texture disponible.");
                return;
            }

            if (!actor.texture || !actor.texture->descriptorSet)
            {
                Logger::Warn("Actor : texture ou descriptorSet manquant, utilisation de la texture par défaut.");
            }

            cmd.bindDescriptorSets(
                vk::PipelineBindPoint::eGraphics,
                *m_pipelineLayout,
                0,
                {descriptorSet},
                {});
        }

        cmd.bindVertexBuffers(0, {*actor.mesh->vertexBuffer}, {0});
        cmd.bindIndexBuffer(*actor.mesh->indexBuffer, 0, vk::IndexType::eUint32);

        Matrices pushMatrices;
        pushMatrices.worldMatrix = worldMat;

        if (drawInfo.phase == RenderPhase::ShadowMap)
        {
            pushMatrices.worldViewProjMatrix = drawInfo.lightProjectionMatrix * drawInfo.lightViewMatrix * worldMat;
        }
        else
        {
            pushMatrices.worldViewProjMatrix = viewProjMat * worldMat;
        }

        cmd.pushConstants(
            *m_pipelineLayout,
            vk::ShaderStageFlagBits::eVertex,
            0,
            sizeof(Matrices),
            &pushMatrices);

        cmd.drawIndexed(
            static_cast<uint32_t>(actor.mesh->indexes.size()),
            1, 0, 0, 0);
    };

    // Shadow Map
    if (drawInfo.phase == RenderPhase::ShadowMap)
    {
        if (!m_shadowMapPipeLine)
        {
            CreatePipeline(
                drawInfo.renderPass,
                m_shadowMapPipeLine,
                //"./shaders_out/shadows.vert.spv",
                "./shaders_out/shadow.vert.spv",
                "",
                true,
                true,
                vk::FrontFace::eClockwise,
                0);
        }

        cmd.bindPipeline(
            vk::PipelineBindPoint::eGraphics,
            *m_shadowMapPipeLine);

        // for (const auto &character : gm.characters)
        //{
        //     if (character)
        //         drawActor(*character);
        // }
        for (const auto &track : gm.tracks)
        {
            if (track)
                drawActor(*track);
        }

        for (const auto &bonus : gm.bonusObjects)
        {
            if (bonus && bonus->IsVisible())
                drawActor(*bonus);
        }
        for (const auto &obs : gm.obstacles)
        {
            if (obs)
                drawActor(*obs);
        }
        for (const auto &player : gm.players)
        {
            if (player)
                drawActor(*player);
        }
        for (const auto &bot : gm.bots)
        {
            if (bot)
                drawActor(*bot);
        }
        if (gm.goal)
        {
            drawActor(*gm.goal);
        }

        return;
    }

    // 3. Phase G-Buffer : géométrie éclairée par la passe deferred
    if (drawInfo.phase == RenderPhase::GBuffer)
    {
        if (!m_gBufferPipeline)
        {
            CreatePipeline(
                drawInfo.renderPass,
                m_gBufferPipeline,
                "./shaders_out/global.vert.spv",
                "./shaders_out/gbuffer.frag.spv",
                true,
                false,
                vk::FrontFace::eClockwise,
                3);
        }

        cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *m_gBufferPipeline);

        for (const auto &character : gm.characters)
        {
            if (character)
                drawActor(*character);
        }
        for (const auto &track : gm.tracks)
        {
            if (track)
                drawActor(*track);
        }
        for (const auto &obj : gm.trackObjects)
        {
            if (obj)
                drawActor(*obj);
        }
        for (const auto &bonus : gm.bonusObjects)
        {
            if (bonus && bonus->IsVisible())
                drawActor(*bonus);
        }
        for (const auto &obs : gm.obstacles)
        {
            if (obs)
                drawActor(*obs);
        }
        for (const auto &player : gm.players)
        {
            if (player)
                drawActor(*player);
        }
        for (const auto &bot : gm.bots)
        {
            if (bot)
                drawActor(*bot);
        }
        if (gm.goal)
        {
            drawActor(*gm.goal);
        }
        
        for (const auto& billboard : gm.billboards)
        {
            if (billboard)
                DrawBillboard(billboard, cmd, viewProjMat, cameraWorldMat, frustum, gm.GetTexture("bugsBunny")->descriptorSet);
        }


        return;
    }

    // 4. Phase ForwardUnlit : éléments non éclairés après la passe d'éclairage (ex. skybox)
    if (drawInfo.phase == RenderPhase::ForwardUnlit)
    {
        if (!m_skyboxPipeline)
        {
            CreatePipeline(
                drawInfo.renderPass,
                m_skyboxPipeline,
                "./shaders_out/global.vert.spv",
                "./shaders_out/skybox.frag.spv",
                false,
                false,
                vk::FrontFace::eCounterClockwise,
                1);
        }

        if (!gm.characters.empty())
        {
            cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *m_skyboxPipeline);
            for (const auto &character : gm.characters)
            {
                if (character)
                {
                    drawActor(*character);
                }
                
            }
        }
    }
}

void GameScene::CreateAndUploadBuffer(
    const void *srcData,
    vk::DeviceSize size,
    vk::BufferUsageFlags usage,
    vk::UniqueBuffer &outBuffer,
    vk::UniqueDeviceMemory &outMemory)
{
    auto bufferCreateInfo = vk::BufferCreateInfo{};
    bufferCreateInfo.setSize(size);
    bufferCreateInfo.setUsage(usage);

    outBuffer = m_context.GetDevice().createBufferUnique(bufferCreateInfo);

    auto memoryReqs = m_context.GetDevice().getBufferMemoryRequirements(*outBuffer);

    uint32_t memoryTypeIndex = m_context.GetMemoryTypeIndex(
        memoryReqs.memoryTypeBits,
        vk::MemoryPropertyFlagBits::eHostVisible |
            vk::MemoryPropertyFlagBits::eDeviceLocal);
    assert(memoryTypeIndex != static_cast<uint32_t>(-1));

    auto memoryAllocateInfo = vk::MemoryAllocateInfo{};
    memoryAllocateInfo.setAllocationSize(memoryReqs.size);
    memoryAllocateInfo.setMemoryTypeIndex(memoryTypeIndex);

    outMemory = m_context.GetDevice().allocateMemoryUnique(memoryAllocateInfo);

    m_context.GetDevice().bindBufferMemory(*outBuffer, *outMemory, 0);

    void *bufferPtr = m_context.GetDevice().mapMemory(*outMemory, 0, size);
    std::memcpy(bufferPtr, srcData, static_cast<size_t>(size));
    m_context.GetDevice().unmapMemory(*outMemory);
}

void GameScene::CreateVertexBuffer()
{
    auto &gm = GameManager::get();

    for (auto &[modelName, mesh] : gm.models)
    {
        if (!mesh || mesh->sommets.empty())
            continue;

        mesh->CalculateBounds();

        vk::DeviceSize taille = mesh->sommets.size() * sizeof(Sommet);

        CreateAndUploadBuffer(
            mesh->sommets.data(),
            taille,
            vk::BufferUsageFlagBits::eVertexBuffer,
            mesh->vertexBuffer,
            mesh->vertexBufferMemory);
    }
}

void GameScene::CreateIndexBuffer()
{
    auto &gm = GameManager::get();

    for (auto &[modelName, mesh] : gm.models)
    {
        if (!mesh || mesh->indexes.empty())
            continue;

        vk::DeviceSize taille = mesh->indexes.size() * sizeof(uint32_t);

        CreateAndUploadBuffer(
            mesh->indexes.data(),
            taille,
            vk::BufferUsageFlagBits::eIndexBuffer,
            mesh->indexBuffer,
            mesh->indexBufferMemory);
    }
}

void GameScene::CreatePipelineLayout()
{
    auto pushConstantRange = vk::PushConstantRange{};
    pushConstantRange.setSize(sizeof(Matrices));
    pushConstantRange.setStageFlags(vk::ShaderStageFlagBits::eVertex);

    auto pipelineLayoutCreateInfo = vk::PipelineLayoutCreateInfo{};
    pipelineLayoutCreateInfo.setSetLayouts({*m_textureDescriptorSetLayout});
    pipelineLayoutCreateInfo.setPushConstantRanges({pushConstantRange});

    m_pipelineLayout =
        m_context.GetDevice().createPipelineLayoutUnique(pipelineLayoutCreateInfo);
}

void GameScene::SendTextureToGPU(Texture &tex)
{
    vk::DeviceSize imageSize = static_cast<vk::DeviceSize>(tex.width) * tex.height * 4;
    auto device = m_context.GetDevice();

    // ---------- 1. Staging buffer ----------
    auto stagingInfo = vk::BufferCreateInfo{};
    stagingInfo.setSize(imageSize);
    stagingInfo.setUsage(vk::BufferUsageFlagBits::eTransferSrc);
    auto stagingBuffer = device.createBufferUnique(stagingInfo);

    auto stagingReqs = device.getBufferMemoryRequirements(*stagingBuffer);
    auto stagingAlloc = vk::MemoryAllocateInfo{};
    stagingAlloc.setAllocationSize(stagingReqs.size);
    stagingAlloc.setMemoryTypeIndex(m_context.GetMemoryTypeIndex(
        stagingReqs.memoryTypeBits,
        vk::MemoryPropertyFlagBits::eHostVisible |
            vk::MemoryPropertyFlagBits::eHostCoherent));
    auto stagingMemory = device.allocateMemoryUnique(stagingAlloc);
    device.bindBufferMemory(*stagingBuffer, *stagingMemory, 0);

    void *data = device.mapMemory(*stagingMemory, 0, imageSize);
    std::memcpy(data, tex.pixels, static_cast<size_t>(imageSize));
    device.unmapMemory(*stagingMemory);

    // ---------- 2. Image GPU ----------
    auto imageInfo = vk::ImageCreateInfo{};
    imageInfo.setImageType(vk::ImageType::e2D);
    imageInfo.setFormat(vk::Format::eR8G8B8A8Srgb);
    imageInfo.setExtent({static_cast<uint32_t>(tex.width), static_cast<uint32_t>(tex.height), 1});
    imageInfo.setMipLevels(1);
    imageInfo.setArrayLayers(1);
    imageInfo.setSamples(vk::SampleCountFlagBits::e1);
    imageInfo.setTiling(vk::ImageTiling::eOptimal);
    imageInfo.setUsage(vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eSampled);
    imageInfo.setInitialLayout(vk::ImageLayout::eUndefined);
    tex.image = device.createImageUnique(imageInfo);

    auto imageReqs = device.getImageMemoryRequirements(*(tex.image));
    auto imageAlloc = vk::MemoryAllocateInfo{};
    imageAlloc.setAllocationSize(imageReqs.size);
    imageAlloc.setMemoryTypeIndex(m_context.GetMemoryTypeIndex(
        imageReqs.memoryTypeBits, vk::MemoryPropertyFlagBits::eDeviceLocal));
    tex.memory = device.allocateMemoryUnique(imageAlloc);
    device.bindImageMemory(*(tex.image), *(tex.memory), 0);

    // ---------- 3. Copie staging -> image ----------
    auto cmdAlloc = vk::CommandBufferAllocateInfo{};
    cmdAlloc.setCommandPool(m_context.GetCommandPool());
    cmdAlloc.setLevel(vk::CommandBufferLevel::ePrimary);
    cmdAlloc.setCommandBufferCount(1);
    auto cmdBuffers = device.allocateCommandBuffersUnique(cmdAlloc);
    auto &cmd = cmdBuffers[0];

    auto beginInfo = vk::CommandBufferBeginInfo{};
    beginInfo.setFlags(vk::CommandBufferUsageFlagBits::eOneTimeSubmit);
    cmd->begin(beginInfo);

    auto range = vk::ImageSubresourceRange{vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1};

    auto toTransfer = vk::ImageMemoryBarrier{};
    toTransfer.setOldLayout(vk::ImageLayout::eUndefined);
    toTransfer.setNewLayout(vk::ImageLayout::eTransferDstOptimal);
    toTransfer.setSrcQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED);
    toTransfer.setDstQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED);
    toTransfer.setImage(*tex.image);
    toTransfer.setSubresourceRange(range);
    toTransfer.setSrcAccessMask({});
    toTransfer.setDstAccessMask(vk::AccessFlagBits::eTransferWrite);
    cmd->pipelineBarrier(
        vk::PipelineStageFlagBits::eTopOfPipe,
        vk::PipelineStageFlagBits::eTransfer,
        {}, {}, {}, toTransfer);

    auto region = vk::BufferImageCopy{};
    region.setImageSubresource({vk::ImageAspectFlagBits::eColor, 0, 0, 1});
    region.setImageExtent({static_cast<uint32_t>(tex.width), static_cast<uint32_t>(tex.height), 1});
    cmd->copyBufferToImage(
        *stagingBuffer, *(tex.image),
        vk::ImageLayout::eTransferDstOptimal, region);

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

    vk::CommandBuffer cmdHandle = *cmd;
    auto submitInfo = vk::SubmitInfo{};
    submitInfo.setCommandBuffers(cmdHandle);
    m_context.GetQueue().submit(submitInfo);
    m_context.GetQueue().waitIdle();

    // ---------- 4. Image view ----------
    auto viewInfo = vk::ImageViewCreateInfo{};
    viewInfo.setImage(*(tex.image));
    viewInfo.setViewType(vk::ImageViewType::e2D);
    viewInfo.setFormat(vk::Format::eR8G8B8A8Srgb);
    viewInfo.setSubresourceRange(range);
    tex.view = device.createImageViewUnique(viewInfo);

    // ---------- 5. Sampler ----------
    auto samplerInfo = vk::SamplerCreateInfo{};
    samplerInfo.setMagFilter(vk::Filter::eLinear);
    samplerInfo.setMinFilter(vk::Filter::eLinear);
    samplerInfo.setMipmapMode(vk::SamplerMipmapMode::eLinear);
    samplerInfo.setAddressModeU(vk::SamplerAddressMode::eRepeat);
    samplerInfo.setAddressModeV(vk::SamplerAddressMode::eRepeat);
    samplerInfo.setAddressModeW(vk::SamplerAddressMode::eRepeat);
    tex.sampler = device.createSamplerUnique(samplerInfo);

    // ---------- 6. Descriptor Set : uniquement la texture (binding 1) ----------
    auto descAllocInfo = vk::DescriptorSetAllocateInfo{};
    descAllocInfo.setDescriptorPool(*m_textureDescriptorPool);
    descAllocInfo.setSetLayouts(*m_textureDescriptorSetLayout);
    tex.descriptorSet = device.allocateDescriptorSets(descAllocInfo)[0];

    auto textureInfo = vk::DescriptorImageInfo{};
    textureInfo.setSampler(*tex.sampler);
    textureInfo.setImageView(*tex.view);
    textureInfo.setImageLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

    auto writeTexture = vk::WriteDescriptorSet{};
    writeTexture.setDstSet(tex.descriptorSet);
    writeTexture.setDstBinding(1); // correspond à binding = 1 dans gbuffer.frag et skybox.frag
    writeTexture.setDstArrayElement(0);
    writeTexture.setDescriptorType(vk::DescriptorType::eCombinedImageSampler);
    writeTexture.setImageInfo(textureInfo);

    device.updateDescriptorSets({writeTexture}, {});
}

namespace
{
    enum VERTEX_ATTRIBUTES
    {
        POSITION,
        NORMAL,
        UV_COORDS,
    };
}

void GameScene::CreatePipeline(
    vk::RenderPass renderPass,
    vk::UniquePipeline &pipeline,
    const std::string &vertPath,
    const std::string &fragPath,
    bool depthWrite,
    bool depthOnly,
    vk::FrontFace frontFace,
    uint32_t colorAttachmentCount)
{
    std::vector<vk::PipelineShaderStageCreateInfo> shaderStages;

    auto vsModule = m_context.CreateShaderModuleFromFile(vertPath.c_str());
    vk::PipelineShaderStageCreateInfo vertexStage{};
    vertexStage.setModule(*vsModule);
    vertexStage.setStage(vk::ShaderStageFlagBits::eVertex);
    vertexStage.setPName("main");
    shaderStages.push_back(vertexStage);

    vk::UniqueShaderModule psModule{};

    if (!depthOnly)
    {
        psModule = m_context.CreateShaderModuleFromFile(fragPath.c_str());
        vk::PipelineShaderStageCreateInfo fragmentStage{};
        fragmentStage.setModule(*psModule);
        fragmentStage.setStage(vk::ShaderStageFlagBits::eFragment);
        fragmentStage.setPName("main");
        shaderStages.push_back(fragmentStage);
    }

    std::vector<vk::VertexInputAttributeDescription> vertexAttributes;

    {
        auto attribute = vk::VertexInputAttributeDescription{};
        attribute.setBinding(0);
        attribute.setLocation(POSITION);
        attribute.setFormat(vk::Format::eR32G32B32Sfloat);
        attribute.setOffset(offsetof(Sommet, position));
        vertexAttributes.push_back(attribute);
    }

    {
        auto attribute = vk::VertexInputAttributeDescription{};
        attribute.setBinding(0);
        attribute.setLocation(NORMAL);
        attribute.setFormat(vk::Format::eR32G32B32Sfloat);
        attribute.setOffset(offsetof(Sommet, normal));
        vertexAttributes.push_back(attribute);
    }

    {
        auto attribute = vk::VertexInputAttributeDescription{};
        attribute.setBinding(0);
        attribute.setLocation(UV_COORDS);
        attribute.setFormat(vk::Format::eR32G32Sfloat);
        attribute.setOffset(offsetof(Sommet, UVcoord));
        vertexAttributes.push_back(attribute);
    }

    auto vertexBinding = vk::VertexInputBindingDescription{};
    vertexBinding.setInputRate(vk::VertexInputRate::eVertex);
    vertexBinding.setStride(sizeof(Sommet));

    auto vertexInputState = vk::PipelineVertexInputStateCreateInfo{};
    vertexInputState.setVertexAttributeDescriptions(vertexAttributes);
    vertexInputState.setVertexBindingDescriptions(vertexBinding);

    auto inputAssemblyState = vk::PipelineInputAssemblyStateCreateInfo{};
    inputAssemblyState.setTopology(vk::PrimitiveTopology::eTriangleList);

    auto rasterizationState = vk::PipelineRasterizationStateCreateInfo{};
    rasterizationState.setLineWidth(1.0f);
    rasterizationState.setFrontFace(frontFace);
    rasterizationState.setCullMode(vk::CullModeFlagBits::eBack);

    auto viewportState = vk::PipelineViewportStateCreateInfo{};
    viewportState.viewportCount = 1;
    viewportState.scissorCount = 1;

    auto depthStencilState = vk::PipelineDepthStencilStateCreateInfo{};
    depthStencilState.setDepthWriteEnable(depthWrite);
    depthStencilState.setDepthTestEnable(depthWrite);
    depthStencilState.setDepthCompareOp(vk::CompareOp::eLessOrEqual);

    vk::PipelineColorBlendAttachmentState colorAttachmentBlendState{};
    colorAttachmentBlendState.colorWriteMask =
        vk::ColorComponentFlagBits::eR |
        vk::ColorComponentFlagBits::eG |
        vk::ColorComponentFlagBits::eB |
        vk::ColorComponentFlagBits::eA;
    colorAttachmentBlendState.setBlendEnable(VK_TRUE);
    colorAttachmentBlendState.setSrcColorBlendFactor(vk::BlendFactor::eSrcAlpha);
    colorAttachmentBlendState.setDstColorBlendFactor(vk::BlendFactor::eOneMinusSrcAlpha);
    colorAttachmentBlendState.setColorBlendOp(vk::BlendOp::eAdd);
    colorAttachmentBlendState.setSrcAlphaBlendFactor(vk::BlendFactor::eOne);
    colorAttachmentBlendState.setDstAlphaBlendFactor(vk::BlendFactor::eZero);
    colorAttachmentBlendState.setAlphaBlendOp(vk::BlendOp::eAdd);

    std::vector<vk::PipelineColorBlendAttachmentState> colorAttachmentBlendStates(
        colorAttachmentCount,
        colorAttachmentBlendState);

    auto colorBlendState = vk::PipelineColorBlendStateCreateInfo{};
    if (!depthOnly)
    {
        colorBlendState.setAttachments(colorAttachmentBlendStates);
    }

    std::array<vk::DynamicState, 2> dynamicStates = {vk::DynamicState::eViewport, vk::DynamicState::eScissor};
    auto dynamicState = vk::PipelineDynamicStateCreateInfo{};
    dynamicState.setDynamicStates(dynamicStates);

    auto multisampleState = vk::PipelineMultisampleStateCreateInfo{};
    multisampleState.rasterizationSamples = vk::SampleCountFlagBits::e1;

    vk::GraphicsPipelineCreateInfo createInfo = {};
    createInfo.setStages(shaderStages);
    createInfo.setRenderPass(renderPass);
    createInfo.setLayout(*m_pipelineLayout);
    createInfo.setPVertexInputState(&vertexInputState);
    createInfo.setPInputAssemblyState(&inputAssemblyState);
    createInfo.setPRasterizationState(&rasterizationState);
    createInfo.setPDepthStencilState(&depthStencilState);
    createInfo.setPViewportState(&viewportState);
    createInfo.setPDynamicState(&dynamicState);
    createInfo.setPColorBlendState(&colorBlendState);
    createInfo.setPMultisampleState(&multisampleState);

    auto result = m_context.GetDevice().createGraphicsPipelineUnique({}, createInfo);
    pipeline = std::move(result.value);
}

void GameScene::CreateTextureResources() // remplace CreateLightResources() dans GameScene
{
    vk::DescriptorSetLayoutBinding texBinding{};
    texBinding.setBinding(1);
    texBinding.setDescriptorType(vk::DescriptorType::eCombinedImageSampler);
    texBinding.setDescriptorCount(1);
    texBinding.setStageFlags(vk::ShaderStageFlagBits::eFragment);

    vk::DescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.setBindings(texBinding);
    m_textureDescriptorSetLayout = m_context.GetDevice().createDescriptorSetLayoutUnique(layoutInfo);

    uint32_t maxTextures = std::max<uint32_t>(1, static_cast<uint32_t>(GameManager::get().textures.size()));

    vk::DescriptorPoolSize poolSize{};
    poolSize.setType(vk::DescriptorType::eCombinedImageSampler);
    poolSize.setDescriptorCount(maxTextures);

    vk::DescriptorPoolCreateInfo poolInfo{};
    poolInfo.setMaxSets(maxTextures);
    poolInfo.setPoolSizes(poolSize);
    m_textureDescriptorPool = m_context.GetDevice().createDescriptorPoolUnique(poolInfo);
}