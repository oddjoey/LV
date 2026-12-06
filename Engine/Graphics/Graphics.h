#pragma once

#include <stb_image.h>

#ifdef _WIN32
#define VK_USE_PLATFORM_WIN32_KHR
#endif
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#ifdef _WIN32
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#endif

#define VULKAN_HPP_NO_CONSTRUCTORS
#define VULKAN_HPP_DISPATCH_LOADER_DYNAMIC 1
#include <vulkan/vulkan.hpp>

#include <iostream>		// std::cout
#include <vector>		// std::vector
#include <memory>		// std::shared_ptr, std::unique_ptr
#include <set>			// std::set
#include <algorithm>	// std::clamp
#include <array>		// std::array
#include <chrono>		// std::chrono

#include "../Utility/Utility.h"
#include "../Utility/Logger.h"
#include "../Utility/Settings.h"
#include "Models/Model.h"
#include "DLSS.h"

// Vulkan Graphics API: rendering
// GLFW: window management & input handling
// GLM: linear algebra

/*
	Steps to draw a triangle:

	[done!] 1. Initialize Vulkan, create a Vulkan instance, if debugging, enable for vulkan.

	[done!] 2. Get available physical devices (GPUs/etc) and select the best one.
		
			- Possible to use multiple devices at once, but for now just one. :P

			- Best is subjective, but we have a few messures to go off:

				- Availible queue families (commands availible to submit to the device)

				- Availible features and versions

				- Type of device (GPU or something else?)

				- Limitations of the device (memory, etc)

			- Physical devices are cleaned up when Vulkan's instance is destroyed

	[done!] 3. Create a logical device to interface with the physical device.

	[done!] 4. Create a graphics queue to submit rendering commands.

	 		- Operations in Vulkan are asynchronously (one by one) executed on the queue

	[done!] 5. Create a window using GLFW.

	[done!] 6. Create a surface for rendering.

	 		- Surface is cross-platform abstraction for rendering to a window or other displayable area

	[done!] 7. Create a swap chain with settings to manage the images that will be presented to the surface.
		
			- Involves checking for swap chain support on the GPU
			
				- Supported surface color formats (color channels and types) and surface color space (sRGB, linear, etc.)

					- We will use VK_FORMAT_B8G8R8A8_SRGB for color format and VK_COLOR_SPACE_SRGB_NONLINEAR_KHR for color space, 
					if they are available

						- VK_FORMAT_B8G8R8A8_SRGB is a common format for swap chain images, it has 8 bits per channel and is sRGB encoded

						- VK_COLOR_SPACE_SRGB_NONLINEAR_KHR is a common color space for swap chain images, it is non-linear and sRGB encoded

				- Supported presentation modes (e.g. FIFO, mailbox, etc.) aka VSync

					- We will use VSync settings provided by settings, if available, if not, 
					we will use VK_PRESENT_MODE_FIFO_KHR (guaranteed to be supported)

				- Supported swap extent (min/max image dimensions of swap chain) and image count (min/max number of images in the swap chain)

					- We will use the min/max image dimensions and image count provided by the GPU, if available, 
					if not, we will use the default values

			- We specify swap chain image count aswell.

	[done!] 8. Create image views for the swap chain images.

	 		- Wrap the swap chain into image views to be drawn to the screen.

	 		- Image views specify what part of the image to use.

				- e.g 2D texture, mipmap, cube map, etc.

	[done!] 9 Create a render pass to define how the images will be rendered.

	 		- A collection of rendering operations on attachments (like color and depth),
			defined in stages. It sets the structure for what happens each frame.

			- Subdivisions within a render pass that allow rendering in stages (like shadow pass, then lighting).
			They help optimize memory access.

	[done!] 10. Create a graphics pipeline to define how the triangle will be drawn.

			- The full configuration of shaders, states (blend, rasterization, etc.),
			and input/output formats that define how rendering happens

	 		- Describes config of GPU, e.g. viewport size, shaders to use, input assembly, rasterization, etc.

	 		- Different shaders/vertlex layout require different pipelines.

	[done!] 11. Create a framebuffer.

	 		- A collection of attachments (image views) that are used during a render pass to store output (color, depth, etc.).

	[done!] 12. Create a command pool to manage command buffers.

	 		- Command pool is used to allocate and free command buffers.

			- A memory manager for command buffers. It ensures allocation is efficient and thread-safe.

	[done!] 13. Create command buffers to record the drawing commands.

			- Sequences of GPU instructions (draw calls, binding resources) recorded once and submitted many times.

	 		- Queue operations are recordered first into command buffers, which are then submitted to the queue for execution.

		[done!] 14. Create synchronization objects (semaphores and fences) to synchronize the rendering process.

			- GPU-GPU sync primitives used to control the order of operations—e.g.,
			waiting until image acquisition is complete before rendering starts.

			- CPU-GPU sync tools—used to wait for GPU work to finish (like finishing a frame before starting the next).

	[done!] 15. Submit the command buffers to the graphics queue for execution.

	[done!] 16. Present the rendered images to the surface.

	[done!] 17. Cleanup resources when done.
*/

class Graphics
{
	friend class Renderer;
	friend class IMGUIManager;
	CLASS_SINGLETON_HEADER(Graphics)
public:
	// (Into the buffer from dstOffset on.)
	void CopyDataToBuffer(void* data, vk::DeviceSize size, vk::Buffer& buffer, vk::DeviceSize dstOffset = 0);
	vk::Buffer CreateBuffer(vk::DeviceSize bufferSize, vk::BufferUsageFlags bufferUsageFlags, vk::MemoryPropertyFlags memoryPropertyFlags,
		vk::DeviceMemory& deviceMemory, bool cleanup = false);
	void CopyBufferToBuffer(vk::Buffer srcBuffer, vk::Buffer dstBuffer, vk::DeviceSize bufferSize, vk::DeviceSize dstOffset = 0);

	vk::Image CreateImage(uint32_t imageWidth, uint32_t imageHeight, uint32_t mipLevels, vk::SampleCountFlagBits sampleCount,
		vk::Format imageFormat, vk::ImageTiling imageTiling, vk::ImageUsageFlags imageUsage, vk::MemoryPropertyFlags memoryProperties,
		vk::DeviceMemory& deviceMemory, bool cleanup = false);
	vk::ImageView CreateImageView(vk::Image image, vk::Format format, vk::ImageAspectFlags aspectFlags, uint32_t mipLevels, bool cleanup = false);
	void TransitionImageLayout(vk::Image image, vk::Format format, vk::ImageLayout oldLayout, vk::ImageLayout newLayout,
		uint32_t mipLevels, const vk::CommandBuffer* inCommandBuffer = nullptr);
	void CopyDataToImage(void* data, vk::DeviceSize size, vk::Image& image, uint32_t imageWidth, uint32_t imageHeight);
	// Waits for the GPU to finish everything it was given, e.g. before changing a texture it may be reading.
	void WaitIdle() { m_logicalDevice.waitIdle(); }
	// New pixels (RGBA8, the image's size) for images already in use, mips and all: recorded together and sent
	// to the GPU without waiting for it. Ordered on the graphics queue, so frames after see the new pixels.
	struct ImageUpload
	{
		vk::Image image = {};
		uint32_t width = 0;
		uint32_t height = 0;
		uint32_t mipLevels = 1;
		const uint8_t* pixels = nullptr;
		// What it holds now: Undefined for a new image, which has nothing worth keeping.
		vk::ImageLayout from = vk::ImageLayout::eShaderReadOnlyOptimal;
	};
	void UploadImages(const std::vector<ImageUpload>& uploads);
	// Points texture slots (by texture index, from 1) at new images once the renderer is running. Slots a frame
	// still on the GPU may be drawing with have to wait for it, unless the GPU can take updates while they draw.
	void WriteTextureDescriptors(const std::vector<std::pair<uint32_t, vk::DescriptorImageInfo>>& writes);
	void CopyBufferToImage(vk::Buffer buffer, vk::Image image, uint32_t imageWidth, uint32_t imageHeight);
	// clampToEdge: the texture's edge texels go on past its edges, instead of it repeating.
	vk::Sampler CreateSampler(bool cleanup = false, bool clampToEdge = false);
	void GenerateMipmaps(const vk::Image& image, const int32_t& width, const int32_t& height, const uint32_t& mipLevels);
	std::vector<vk::CommandBuffer> CreateCommandBuffers(const uint32_t& count);
	void BeginCommandBuffer(vk::CommandBuffer& commandBuffer, vk::CommandBufferUsageFlags usageFlags);

	// Video options that can change while running. Both rebuild the swap chain on the next frame.
	void SetVSync(VSyncOptions vsync);
	void SetDisplayMode(DisplayMode mode, uint32_t width, uint32_t height);
	DisplayMode GetDisplayMode() const;
	// Resolutions the primary monitor supports, smallest first, without duplicates.
	std::vector<std::pair<uint32_t, uint32_t>> GetDisplayResolutions() const;
	vk::SampleCountFlagBits GetMaxMSAA() const;

	// DLSS: the scene renders smaller and is upscaled to the window; OFF draws straight to it.
	// Changing the mode rebuilds the render targets, so only call it when the setting changes.
	bool IsDLSSAvailable() const;
	const std::string& GetDLSSStatus() const;
	void SetDLSSMode(DLSSMode mode);
	DLSSMode GetDLSSMode() const;
	bool IsUpscaling() const;
	// The size the scene is drawn at: the window's, or smaller with DLSS.
	vk::Extent2D GetRenderExtent() const;

	// Motion blur: while on, the targets the scene can be drawn into off screen (with motion vectors) are kept at
	// the window's size, for the renderer to blur from when it's asked to (Renderer::SetMotionBlur). With DLSS, its
	// own targets are blurred from instead. Turning it on or off rebuilds them.
	void SetMotionBlurEnabled(bool enabled);
	bool IsMotionBlurEnabled() const;

	~Graphics();

	// delete move/copy
	Graphics(const Graphics&) = delete;
	Graphics operator=(const Graphics& r) = delete;
private:
	Graphics();
	// Create GLFW window
	void InitializeWindow();

	// Create a Vulkan instance, specifying Vulkan API version, which extensions and layers we want to use, debug settings
	void GetVulkanData();
	void CreateVulkanInstance();
	void CleanupVulkan();

	// Check if cRequiredValidationLayers layers are present in Vulkan's instance layers for debugging purposes
	bool IsDebugSupported();
	// Start Vulkan debugger
	void InitializeDebugger();
	// Cleanup Vulkan debugger
	void CleanupDebugger();
	// Debug messages sent here to be printed to console
	static VKAPI_ATTR vk::Bool32 VKAPI_CALL VulkanDebugCallback(vk::DebugUtilsMessageSeverityFlagBitsEXT messageSeverity, vk::DebugUtilsMessageTypeFlagsEXT messageType, const vk::DebugUtilsMessengerCallbackDataEXT* pCallbackData, void* pUserData);
	static void GLFWErrorCallback(int error, const char* description);

	// Create a Vulkan surface from our GLFW window
	void CreateWindowSurface();
	// Window/framebuffer resizes are sent here
	static void FramebufferResizeCallback(GLFWwindow* window, int width, int height);

	// Physical device
	void PickPhysicalDevice();
	bool IsDeviceSuitable(const vk::PhysicalDevice& device);
	void CreateLogicalDevice();

	// Swap chain
	void CreateSwapChain();
	void RecreateSwapChain();
	void CreateImageViews();
	void CleanupSwapChain();

	// Render pass
	void CreateRenderPass();

	// Pipeline
	void CreateGraphicsPipeline();
	// The solid and glass pipelines for one scene pass. A pass with a second colour attachment
	// (motion vectors) gets it written by solid objects only.
	void CreateScenePipelines(vk::RenderPass renderPass, vk::SampleCountFlagBits samples, const char* vertexPath, const char* fragmentPath,
		uint32_t colorAttachments, vk::Pipeline& opaque, vk::Pipeline& transparent, vk::Pipeline& outline);
	vk::ShaderModule LoadShaderModule(const char* path);

	// Frame buffers
	void CreateFrameBuffers();

	// Command buffers
	void CreateCommandPools();
	void CreateMainCommandBuffers();
	vk::CommandBuffer BeginSingleTimeCommands();
	void EndSingleTimeCommands(vk::CommandBuffer commandBuffer);

	// Buffer helper functions
	uint32_t FindMemoryTypeIndex(uint32_t memoryType, vk::MemoryPropertyFlags memoryProperties);

	// Every object's instance data, and the lists of objects each pass draws (one of each per frame in
	// flight): what the scene and shadow shaders read.
	void CreateInstanceBuffers();

	// Descriptors
	void CreateDescriptorSetLayout(const uint32_t& numOfTextures);
	void CreateDescriptorPool(const uint32_t& numOfTextures);
	void CreateDescriptorSets(const std::vector<vk::DescriptorImageInfo>& textureDescriptors);

	// Sync
	void CreateSyncObjects();

	// Image helper functions
	bool HasStencilComponent(vk::Format format);

	// Depth
	void CreateDepthResources();

	// MSAA
	void CreateMSAAResources();

	// Scene lighting and sun shadows (GraphicsLighting.cpp)
	void CreateSceneResources();
	void CreateShadowRenderPass();
	void CreateShadowPipeline();
	void CreateShadowMap(uint32_t resolution);
	void CleanupShadowMap();
	// A square depth array for shadows, one framebuffer per layer, bound at binding in set 2.
	void CreateDepthLayers(uint32_t resolution, uint32_t layers, uint32_t binding, vk::Image& image, vk::DeviceMemory& memory,
		vk::ImageView& arrayView, std::vector<vk::ImageView>& layerViews, std::vector<vk::Framebuffer>& framebuffers);
	void DestroyDepthLayers(vk::Image& image, vk::DeviceMemory& memory, vk::ImageView& arrayView, std::vector<vk::ImageView>& layerViews,
		std::vector<vk::Framebuffer>& framebuffers);
	// One layer per shadowed point light, at its own resolution (0 or 1: off).
	void CreateLightShadowMaps(uint32_t resolution);
	void CleanupLightShadowMaps();
	void CleanupSceneResources();

	// DLSS upscaling (GraphicsUpscaling.cpp)
	void CreateUpscaleResources();
	void CreateUpscaleRenderPass();
	void CreateCompositePipeline();
	void CreateUpscaleTargets();
	void CleanupUpscaleTargets();
	void CleanupUpscaleResources();

	// Motion blur without DLSS (GraphicsMotionBlur.cpp)
	void CreateBlurResources();
	void CreateBlurTargets();
	void CleanupBlurTargets();
	void CleanupBlurResources();

	friend class Lordi;
	friend class Renderer;
	friend class ModelManager;
	friend class InputManager;
	
	// Parameters
	std::vector<const char*> m_requiredValidationLayerNames = {
		"VK_LAYER_KHRONOS_validation"
	};
	std::vector<const char*> m_requiredDeviceExtensionNames = { 
		VK_KHR_SWAPCHAIN_EXTENSION_NAME,
		VK_EXT_DESCRIPTOR_INDEXING_EXTENSION_NAME
	};

	// Window/surface
	bool m_framebufferResized = false;
	GLFWwindow* m_window = nullptr;
	vk::SurfaceKHR m_windowSurface = {};

	// Vulkan instance
	vk::ApplicationInfo applicationInfo = {};
	vk::Instance m_vulkanInstance = {};
	std::vector<vk::ExtensionProperties> m_vulkanExtensionProps = {};
	std::vector<vk::LayerProperties> m_vulkanLayerProps = {};

	// Debug
	vk::DebugUtilsMessengerCreateInfoEXT m_debugCreateInfo = {};
	vk::DebugUtilsMessengerEXT m_debugMessenger = {};

	// Physical device
	vk::PhysicalDevice m_physicalDevice = {};
	std::vector<vk::QueueFamilyProperties> m_physicalDeviceQueueFamiliesProps = {};
	uint32_t m_physicalDeviceGraphicsIndex = 0;
	uint32_t m_physicalDevicePresentIndex = 0;
	uint32_t m_physicalDeviceTransferIndex = 0;
	vk::PhysicalDeviceFeatures m_physicalDeviceFeatures = {};
	//vk::PhysicalDeviceFeatures2 m_physicalDeviceFeatures2 = {};
	//vk::PhysicalDeviceVulkan12Features m_physicalDeviceVK12Features = {};
	vk::PhysicalDeviceProperties m_physicalDeviceProps = {};
	vk::PhysicalDeviceMemoryProperties m_physicalDeviceMemoryProps = {};
	vk::FormatProperties m_physicalDeviceFormatProps = {};
	std::vector<vk::ExtensionProperties> m_physicalDeviceExtensions = {};

	// Logical device
	vk::Device m_logicalDevice = {};

	// Device queues
	vk::Queue m_queueGraphics = {};
	vk::Queue m_queuePresent = {};
	vk::Queue m_queueTransfer = {};

	// Swap chain
	vk::SwapchainKHR m_swapChain = {};
	vk::SwapchainCreateInfoKHR m_swapChainInfo = {};
	std::vector<vk::Image> m_swapChainImages = {};
	std::vector<vk::ImageView> m_swapChainImageViews = {};
	vk::SurfaceCapabilitiesKHR m_windowSurfaceCapabilities = {};
	std::vector<vk::SurfaceFormatKHR> m_swapChainFormats = {};
	vk::SurfaceFormatKHR m_swapChainFormat = {};
	std::vector<vk::PresentModeKHR> m_swapChainPresentModes = {};
	vk::PresentModeKHR m_swapChainRequestedPresentMode = vk::PresentModeKHR::eFifo;
	vk::PresentModeKHR m_swapChainPresentMode = vk::PresentModeKHR::eFifo;
	uint32_t m_swapChainImageCount = 0;

	// Shaders
	vk::ShaderModule m_shaderModuleVertex = {};
	vk::ShaderModule m_shaderModuleFragment = {};

	// Render pass
	vk::RenderPass m_renderPass = {};

	// Pipeline
	vk::PipelineLayout m_pipelineLayout = {};
	vk::Pipeline m_pipelineGraphics = {};
	vk::PipelineCache m_pipelineCache = {};

	// Command pools
	vk::CommandPool m_commandPoolDraw = {};
	// UploadImages' work still on the GPU: what to free once its fence is signalled.
	struct PendingUpload
	{
		vk::Fence fence = {};
		vk::CommandBuffer commandBuffer = {};
		vk::Buffer buffer = {};
		vk::DeviceMemory memory = {};
	};
	std::vector<PendingUpload> m_pendingUploads = {};
	vk::CommandPool m_commandPoolTransfer = {};

	// Sync objects
	const int m_maxFramesInFlight = 2;
	std::vector<vk::Semaphore> m_imageAvailableSemaphores = {};
	std::vector<vk::Semaphore> m_mainRenderFinishedSemaphores = {};
	std::vector<vk::Semaphore> m_imguiRenderFinishedSemaphores = {};
	std::vector<vk::Fence> m_frameInFlightFences = {};
	uint32_t m_frameInFlightIndex = 0;

	// Frame buffers
	std::vector<vk::Framebuffer> m_frameBuffers = {};

	// Command buffers
	std::vector<vk::CommandBuffer> m_commandBuffers = {};

	// Instance data (InstanceData, MAX_OBJECTS slots) and draw lists (MAX_DRAW_ENTRIES slot numbers)
	std::vector<vk::Buffer> m_instanceBuffers = {};
	std::vector<vk::DeviceMemory> m_instanceBuffersMemory = {};
	std::vector<void*> m_instanceBuffersMapped = {};
	std::vector<vk::Buffer> m_drawListBuffers = {};
	std::vector<vk::DeviceMemory> m_drawListBuffersMemory = {};
	std::vector<void*> m_drawListBuffersMapped = {};

	// Descriptor sets
	vk::DescriptorPool m_graphicsDescriptorPool = {};
	vk::DescriptorSetLayout m_instanceDescriptorSetLayout = {};
	vk::DescriptorSetLayout m_samplerDescriptorSetLayout = {};
	std::vector<vk::DescriptorSet> m_instanceDescriptorSets = {};
	vk::DescriptorSet m_samplerDescriptorSet = {};

	// Depth
	vk::Image m_depthImage = {};
	vk::DeviceMemory m_depthImageMemory = {};
	vk::ImageView m_depthImageView = {};
	vk::Format m_depthImageFormat = {};

	// Multisampling
	vk::SampleCountFlagBits m_MSAAMax = vk::SampleCountFlagBits::e1;
	vk::SampleCountFlagBits m_MSAALevel = vk::SampleCountFlagBits::e1;
	vk::Image m_MSAAImage = {};
	vk::DeviceMemory m_MSAAImageMemory = {};
	vk::ImageView m_MSAAImageView = {};

	// Blended pass for see-through objects (glass)
	vk::Pipeline m_pipelineTransparent = {};
	vk::Pipeline m_pipelineOutline = {};

	// Scene lighting: one uniform block per frame in flight, plus the shadow map
	vk::DescriptorSetLayout m_sceneDescriptorSetLayout = {};
	std::vector<vk::DescriptorSet> m_sceneDescriptorSets = {};
	std::vector<vk::Buffer> m_sceneUniformBuffers = {};
	std::vector<vk::DeviceMemory> m_sceneUniformBuffersMemory = {};
	std::vector<void*> m_sceneUniformBuffersMapped = {};

	// Sun shadows: one depth layer per cascade
	vk::RenderPass m_shadowRenderPass = {};
	vk::PipelineLayout m_shadowPipelineLayout = {};
	vk::Pipeline m_shadowPipeline = {};
	vk::Format m_shadowFormat = vk::Format::eD32Sfloat;
	uint32_t m_shadowResolution = 0;
	vk::Image m_shadowImage = {};
	vk::DeviceMemory m_shadowImageMemory = {};
	vk::ImageView m_shadowArrayView = {};
	std::vector<vk::ImageView> m_shadowLayerViews = {};
	std::vector<vk::Framebuffer> m_shadowFramebuffers = {};
	vk::Sampler m_shadowSampler = {};

	// Shadowed point lights: one depth layer each
	uint32_t m_lightShadowResolution = 0;
	vk::Image m_lightShadowImage = {};
	vk::DeviceMemory m_lightShadowImageMemory = {};
	vk::ImageView m_lightShadowArrayView = {};
	std::vector<vk::ImageView> m_lightShadowLayerViews = {};
	std::vector<vk::Framebuffer> m_lightShadowFramebuffers = {};
	bool m_depthClampSupported = false;
	// Texture slots not drawn with can be rewritten while frames using the set are still on the GPU.
	bool m_textureUpdateAfterBind = false;

	// DLSS: the scene renders into the colour, motion and depth targets at the render size, DLSS
	// upscales into the output and a full-screen pass copies that to the swap chain under the UI.
	struct UpscaleImage
	{
		vk::Image image = {};
		vk::DeviceMemory memory = {};
		vk::ImageView view = {};
	};
	DLSS m_dlss = {};
	DLSSMode m_dlssMode = DLSSMode::OFF;
	bool m_upscaling = false;
	bool m_upscaleHistoryLost = true;	// new targets: DLSS starts without history
	vk::Extent2D m_renderExtent = {};
	const vk::Format m_upscaleColorFormat = vk::Format::eR16G16B16A16Sfloat;
	const vk::Format m_upscaleMotionFormat = vk::Format::eR16G16Sfloat;
	const vk::Format m_upscaleDepthFormat = vk::Format::eD32Sfloat;
	vk::RenderPass m_upscaleRenderPass = {};
	vk::Pipeline m_upscalePipeline = {};
	vk::Pipeline m_upscaleTransparentPipeline = {};
	vk::Pipeline m_upscaleOutlinePipeline = {};
	UpscaleImage m_upscaleColor = {};
	UpscaleImage m_upscaleMotion = {};
	UpscaleImage m_upscaleDepth = {};
	UpscaleImage m_upscaleOutput = {};
	vk::Framebuffer m_upscaleFramebuffer = {};
	vk::DescriptorSetLayout m_compositeSetLayout = {};
	vk::DescriptorPool m_compositeDescriptorPool = {};
	vk::DescriptorSet m_compositeDescriptorSet = {};
	vk::DescriptorSet m_blurDescriptorSet = {};
	vk::Sampler m_compositeSampler = {};
	vk::PipelineLayout m_compositePipelineLayout = {};
	vk::Pipeline m_compositePipeline = {};

	// Motion blur without DLSS: the scene drawn at the window's size into multisampled colour (the swap chain pass's
	// own, which that pass clears again after), motion and depth (the swap chain pass's) targets, the colour and motion
	// resolved for the composite pass to blur from. Without multisampling, drawn into those straight.
	bool m_blurEnabled = false;
	vk::RenderPass m_blurRenderPass = {};
	vk::Pipeline m_blurPipeline = {};
	vk::Pipeline m_blurTransparentPipeline = {};
	vk::Pipeline m_blurOutlinePipeline = {};
	UpscaleImage m_blurMotionSamples = {};	// multisampled: only with MSAA
	UpscaleImage m_blurColor = {};
	UpscaleImage m_blurMotion = {};
	vk::Framebuffer m_blurFramebuffer = {};

	// Display mode, and where the window was before going fullscreen
	DisplayMode m_displayMode = DisplayMode::WINDOWED;
	int m_windowedX = 100;
	int m_windowedY = 100;

	// Memory managment
	std::vector<vk::Buffer>					m_manageBuffers = {};
	std::vector<vk::Image>					m_manageImages = {};
	std::vector<vk::ImageView>				m_manageImageViews = {};
	std::vector<vk::Sampler>				m_manageSamplers = {};
	std::vector<vk::DeviceMemory>			m_manageMemories = {};
};