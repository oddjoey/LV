#include "Graphics.h"

// Motion blur without DLSS: the scene drawn off screen at the window's size, with its motion vectors,
// for the composite pass to put on the swap chain smeared along them (composite.frag). With MSAA the
// colour and depth are drawn into the swap chain pass's own multisampled targets (it clears them again
// after), so only the motion vectors need multisampled memory of their own.

void Graphics::CreateBlurResources()
{
	const bool multisampled = m_MSAALevel != vk::SampleCountFlagBits::e1;
	const vk::Format colorFormat = m_swapChainInfo.imageFormat;

	auto attachment = [](vk::Format format, vk::SampleCountFlagBits samples, vk::AttachmentLoadOp load, vk::AttachmentStoreOp store,
		vk::ImageLayout finalLayout) {
		return vk::AttachmentDescription {
			.flags = {},
			.format = format,
			.samples = samples,
			.loadOp = load,
			.storeOp = store,
			.stencilLoadOp = vk::AttachmentLoadOp::eDontCare,
			.stencilStoreOp = vk::AttachmentStoreOp::eDontCare,
			.initialLayout = vk::ImageLayout::eUndefined,
			.finalLayout = finalLayout
		};
	};
	const auto clear = vk::AttachmentLoadOp::eClear;
	const auto readable = vk::ImageLayout::eShaderReadOnlyOptimal;
	// Multisampled: drawn, then only what's resolved out of them is kept.
	const vk::AttachmentStoreOp drawnStore = multisampled ? vk::AttachmentStoreOp::eDontCare : vk::AttachmentStoreOp::eStore;
	const vk::ImageLayout drawnLayout = multisampled ? vk::ImageLayout::eColorAttachmentOptimal : readable;
	std::vector<vk::AttachmentDescription> attachments = {
		attachment(colorFormat, m_MSAALevel, clear, drawnStore, drawnLayout),
		attachment(m_upscaleMotionFormat, m_MSAALevel, clear, drawnStore, drawnLayout),
		attachment(m_depthImageFormat, m_MSAALevel, clear, vk::AttachmentStoreOp::eDontCare, vk::ImageLayout::eDepthStencilAttachmentOptimal)
	};
	if (multisampled)
	{
		attachments.push_back(attachment(colorFormat, vk::SampleCountFlagBits::e1, vk::AttachmentLoadOp::eDontCare, vk::AttachmentStoreOp::eStore, readable));
		attachments.push_back(attachment(m_upscaleMotionFormat, vk::SampleCountFlagBits::e1, vk::AttachmentLoadOp::eDontCare, vk::AttachmentStoreOp::eStore,
			readable));
	}

	std::array<vk::AttachmentReference, 2> colorRefs = { {
		{ .attachment = 0, .layout = vk::ImageLayout::eColorAttachmentOptimal },
		{ .attachment = 1, .layout = vk::ImageLayout::eColorAttachmentOptimal }
	} };
	std::array<vk::AttachmentReference, 2> resolveRefs = { {
		{ .attachment = 3, .layout = vk::ImageLayout::eColorAttachmentOptimal },
		{ .attachment = 4, .layout = vk::ImageLayout::eColorAttachmentOptimal }
	} };
	vk::AttachmentReference depthRef {
		.attachment = 2,
		.layout = vk::ImageLayout::eDepthStencilAttachmentOptimal
	};
	vk::SubpassDescription subpass {
		.pipelineBindPoint = vk::PipelineBindPoint::eGraphics,
		.colorAttachmentCount = static_cast<uint32_t>(colorRefs.size()),
		.pColorAttachments = colorRefs.data(),
		.pResolveAttachments = multisampled ? resolveRefs.data() : nullptr,
		.pDepthStencilAttachment = &depthRef
	};

	// Last frame's swap chain pass has to be done with the shared targets, and its composite with the
	// resolved ones, before they're drawn over; and this frame's scene has to land before the composite
	// reads it and the swap chain pass draws over the shared targets again.
	std::array<vk::SubpassDependency, 2> dependencies = { {
		{
			.srcSubpass = VK_SUBPASS_EXTERNAL,
			.dstSubpass = 0,
			.srcStageMask = vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eEarlyFragmentTests
				| vk::PipelineStageFlagBits::eLateFragmentTests | vk::PipelineStageFlagBits::eFragmentShader,
			.dstStageMask = vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eEarlyFragmentTests
				| vk::PipelineStageFlagBits::eLateFragmentTests,
			.srcAccessMask = vk::AccessFlagBits::eColorAttachmentWrite | vk::AccessFlagBits::eDepthStencilAttachmentWrite,
			.dstAccessMask = vk::AccessFlagBits::eColorAttachmentWrite | vk::AccessFlagBits::eDepthStencilAttachmentWrite
				| vk::AccessFlagBits::eDepthStencilAttachmentRead
		},
		{
			.srcSubpass = 0,
			.dstSubpass = VK_SUBPASS_EXTERNAL,
			.srcStageMask = vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eLateFragmentTests,
			.dstStageMask = vk::PipelineStageFlagBits::eFragmentShader | vk::PipelineStageFlagBits::eColorAttachmentOutput
				| vk::PipelineStageFlagBits::eEarlyFragmentTests,
			.srcAccessMask = vk::AccessFlagBits::eColorAttachmentWrite | vk::AccessFlagBits::eDepthStencilAttachmentWrite,
			.dstAccessMask = vk::AccessFlagBits::eShaderRead | vk::AccessFlagBits::eColorAttachmentWrite
				| vk::AccessFlagBits::eDepthStencilAttachmentWrite | vk::AccessFlagBits::eDepthStencilAttachmentRead
		}
	} };

	vk::RenderPassCreateInfo renderPassInfo {
		.attachmentCount = static_cast<uint32_t>(attachments.size()),
		.pAttachments = attachments.data(),
		.subpassCount = 1,
		.pSubpasses = &subpass,
		.dependencyCount = static_cast<uint32_t>(dependencies.size()),
		.pDependencies = dependencies.data()
	};
	if (m_logicalDevice.createRenderPass(&renderPassInfo, nullptr, &m_blurRenderPass) != vk::Result::eSuccess)
		throw std::runtime_error("Failed to create the motion blur render pass!");

	CreateScenePipelines(m_blurRenderPass, m_MSAALevel, "Engine/Graphics/Shaders/Compiled/vert_mv.spv",
		"Engine/Graphics/Shaders/Compiled/frag_mv.spv", 2, m_blurPipeline, m_blurTransparentPipeline, m_blurOutlinePipeline);
}

void Graphics::CreateBlurTargets()
{
	// The old targets may still be in use by a frame in flight.
	m_logicalDevice.waitIdle();
	CleanupBlurTargets();
	if (!m_blurEnabled || !m_blurRenderPass)
		return;

	const bool multisampled = m_MSAALevel != vk::SampleCountFlagBits::e1;
	const vk::Extent2D extent = m_swapChainInfo.imageExtent;
	const vk::Format colorFormat = m_swapChainInfo.imageFormat;
	auto createTarget = [&](UpscaleImage& target, vk::SampleCountFlagBits samples, vk::Format format, vk::ImageUsageFlags usage) {
		target.image = CreateImage(extent.width, extent.height, 1, samples, format, vk::ImageTiling::eOptimal, usage,
			vk::MemoryPropertyFlagBits::eDeviceLocal, target.memory);
		target.view = CreateImageView(target.image, format, vk::ImageAspectFlagBits::eColor, 1);
	};
	const auto readable = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled;
	if (multisampled)
		createTarget(m_blurMotionSamples, m_MSAALevel, m_upscaleMotionFormat,
			vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eTransientAttachment);
	createTarget(m_blurColor, vk::SampleCountFlagBits::e1, colorFormat, readable);
	createTarget(m_blurMotion, vk::SampleCountFlagBits::e1, m_upscaleMotionFormat, readable);

	std::vector<vk::ImageView> attachments = multisampled
		? std::vector<vk::ImageView> { m_MSAAImageView, m_blurMotionSamples.view, m_depthImageView, m_blurColor.view, m_blurMotion.view }
		: std::vector<vk::ImageView> { m_blurColor.view, m_blurMotion.view, m_depthImageView };
	vk::FramebufferCreateInfo framebufferInfo {
		.renderPass = m_blurRenderPass,
		.attachmentCount = static_cast<uint32_t>(attachments.size()),
		.pAttachments = attachments.data(),
		.width = extent.width,
		.height = extent.height,
		.layers = 1
	};
	if (m_logicalDevice.createFramebuffer(&framebufferInfo, nullptr, &m_blurFramebuffer) != vk::Result::eSuccess)
		throw std::runtime_error("Failed to create the motion blur framebuffer!");

	std::array<vk::DescriptorImageInfo, 2> imageInfos = { {
		{ .sampler = m_compositeSampler, .imageView = m_blurColor.view, .imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal },
		{ .sampler = m_compositeSampler, .imageView = m_blurMotion.view, .imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal }
	} };
	std::array<vk::WriteDescriptorSet, 2> writes;
	for (uint32_t i = 0; i < writes.size(); i++)
		writes[i] = {
			.dstSet = m_blurDescriptorSet,
			.dstBinding = i,
			.dstArrayElement = 0,
			.descriptorCount = 1,
			.descriptorType = vk::DescriptorType::eCombinedImageSampler,
			.pImageInfo = &imageInfos[i]
		};
	m_logicalDevice.updateDescriptorSets(static_cast<uint32_t>(writes.size()), writes.data(), 0, nullptr);
}

void Graphics::CleanupBlurTargets()
{
	if (m_blurFramebuffer)
		m_logicalDevice.destroyFramebuffer(m_blurFramebuffer, nullptr);
	m_blurFramebuffer = nullptr;

	for (UpscaleImage* target : { &m_blurMotionSamples, &m_blurColor, &m_blurMotion })
	{
		if (target->view)
			m_logicalDevice.destroyImageView(target->view, nullptr);
		if (target->image)
			m_logicalDevice.destroyImage(target->image, nullptr);
		if (target->memory)
			m_logicalDevice.freeMemory(target->memory, nullptr);
		*target = {};
	}
}

void Graphics::CleanupBlurResources()
{
	CleanupBlurTargets();
	m_logicalDevice.destroyPipeline(m_blurPipeline, nullptr);
	m_logicalDevice.destroyPipeline(m_blurTransparentPipeline, nullptr);
	m_logicalDevice.destroyPipeline(m_blurOutlinePipeline, nullptr);
	m_logicalDevice.destroyRenderPass(m_blurRenderPass, nullptr);
	m_blurPipeline = m_blurTransparentPipeline = m_blurOutlinePipeline = nullptr;
	m_blurRenderPass = nullptr;
}

void Graphics::SetMotionBlurEnabled(bool enabled)
{
	if (enabled == m_blurEnabled)
		return;

	m_blurEnabled = enabled;
	if (enabled)
		CreateBlurTargets();
	else
	{
		m_logicalDevice.waitIdle();
		CleanupBlurTargets();
	}
}

bool Graphics::IsMotionBlurEnabled() const
{
	return m_blurEnabled;
}
