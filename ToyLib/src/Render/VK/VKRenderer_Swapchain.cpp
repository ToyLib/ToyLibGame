//======================================================================
// Render/VK/VKRenderer_Swapchain.cpp
//  Vulkan のインスタンス、サーフェス、デバイス、キューを準備する。
//  表示用の画像に合わせて深度バッファ、レンダーパス、フレームバッファを作成する。
//======================================================================
#ifndef VK_ENABLE_BETA_EXTENSIONS
#define VK_ENABLE_BETA_EXTENSIONS // VK_KHR_portability_subset feature declarations
#endif
#include "Utils/Log.h"
#include "Render/VK/VKRenderer.h"

#include "Engine/Core/Application.h"
#include "Render/RenderBackendState.h"
#include "Render/VK/Pipeline/VKPipelinePresets.h"
#include "Render/VK/VKSceneRenderTarget.h"
#include "Render/VK/VKUtil.h"

#include <SDL3/SDL_vulkan.h>
#include <vulkan/vulkan.h>

#include <algorithm>
#include <set>
#include <vector>

namespace toy
{

static const char* kValidationLayers[] = {"VK_LAYER_KHRONOS_validation"};

//--------------------------------------------------------------
// ctor/dtor
//--------------------------------------------------------------
bool VKRenderer::CreateInstance()
{
    Uint32 sdlExtCount = 0;
    const char* const* sdlExts = SDL_Vulkan_GetInstanceExtensions(&sdlExtCount);
    if (!sdlExts || sdlExtCount == 0)
    {
        toy::LogError("[VKRenderer] SDL_Vulkan_GetInstanceExtensions failed: %s", SDL_GetError());
        return false;
    }

    std::vector<const char*> exts;
    exts.reserve((size_t)sdlExtCount + 8);
    for (Uint32 i = 0; i < sdlExtCount; ++i)
    {
        exts.push_back(sdlExts[i]);
    }

    const auto availExts = toy::vkutil::GetInstanceExts();
    const auto availLayers = toy::vkutil::GetInstanceLayers();

#if !defined(NDEBUG)
    mEnableValidation = mEnableValidation && toy::vkutil::HasLayer(kValidationLayers[0], availLayers);

    // 診断用: GPU-Assisted Validationが使えれば、シェーダ内のSSBO/バッファ
    //   範囲外アクセスをクラッシュ前に検知できる（AMD device lost原因の切り分け用）。
    //   robustBufferAccessだけでは検知できないケースがあるため追加する。
    if (mEnableValidation)
    {
        if (toy::vkutil::HasInstanceExt(VK_EXT_DEBUG_UTILS_EXTENSION_NAME, availExts))
        {
            exts.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        }

        // VK_EXT_validation_featuresはローダー本体ではなく
        //   VK_LAYER_KHRONOS_validationレイヤーが提供する拡張なので、
        //   vkEnumerateInstanceExtensionProperties(nullptr, ...)（=availExts）には
        //   出てこない。レイヤー名を指定して問い合わせる必要がある。
        uint32_t layerExtCount = 0;
        vkEnumerateInstanceExtensionProperties(kValidationLayers[0], &layerExtCount, nullptr);
        std::vector<VkExtensionProperties> layerExts(layerExtCount);
        if (layerExtCount)
        {
            vkEnumerateInstanceExtensionProperties(kValidationLayers[0], &layerExtCount, layerExts.data());
        }

        // mEnableGpuAssistedValidationはRenderer_Settings.jsonの
        //   "validation.gpu_assisted"で指定されたユーザーの希望値（既定false）。
        //   実際に対応していない環境なら&&でfalseに落とす。
        mEnableGpuAssistedValidation = mEnableGpuAssistedValidation &&
            toy::vkutil::HasInstanceExt(VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME, layerExts);
        if (mEnableGpuAssistedValidation)
        {
            exts.push_back(VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME);
        }
    }
    else
    {
        mEnableGpuAssistedValidation = false;
    }
#else
    mEnableValidation = false;
    mEnableGpuAssistedValidation = false;
#endif

    const bool hasPortEnum = toy::vkutil::HasInstanceExt(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME, availExts);
    if (hasPortEnum)
    {
        exts.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
    }

    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = SDL_GetWindowTitle(mWindow);
    appInfo.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
    appInfo.pEngineName = "ToyLib";
    appInfo.engineVersion = VK_MAKE_VERSION(0, 1, 0);
    appInfo.apiVersion = VK_API_VERSION_1_2;

    VkInstanceCreateInfo ici{};
    ici.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ici.pApplicationInfo = &appInfo;
    ici.enabledExtensionCount = (uint32_t)exts.size();
    ici.ppEnabledExtensionNames = exts.data();

    if (hasPortEnum)
    {
        ici.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
    }

    std::vector<const char*> layers;
    VkDebugUtilsMessengerCreateInfoEXT dbgCI{};
    VkValidationFeatureEnableEXT gpuAvFeatures[] = {VK_VALIDATION_FEATURE_ENABLE_GPU_ASSISTED_EXT};
    VkValidationFeaturesEXT validationFeatures{};
#if !defined(NDEBUG)
    if (mEnableValidation)
    {
        layers.push_back(kValidationLayers[0]);
        ici.enabledLayerCount = (uint32_t)layers.size();
        ici.ppEnabledLayerNames = layers.data();

        dbgCI.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
        dbgCI.messageSeverity =
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        dbgCI.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                            VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                            VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        dbgCI.pfnUserCallback = toy::vkutil::DebugCallback;

        if (mEnableGpuAssistedValidation)
        {
            validationFeatures.sType = VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT;
            validationFeatures.enabledValidationFeatureCount = 1;
            validationFeatures.pEnabledValidationFeatures = gpuAvFeatures;
            validationFeatures.pNext = &dbgCI;

            ici.pNext = &validationFeatures;
        }
        else
        {
            ici.pNext = &dbgCI;
        }
    }
#endif

    VkResult vr = vkCreateInstance(&ici, nullptr, &mInstance);
    if (vr != VK_SUCCESS || mInstance == VK_NULL_HANDLE)
    {
        toy::LogError("[VKRenderer] vkCreateInstance failed: %d", static_cast<int>(vr));
        return false;
    }

#if !defined(NDEBUG)
    if (mEnableValidation)
    {
        toy::vkutil::CreateDebugUtilsMessengerEXT(mInstance, &dbgCI, &mDebugMessenger);
    }
#endif

    return true;
}

bool VKRenderer::CreateSurface()
{
    if (!SDL_Vulkan_CreateSurface(mWindow, mInstance, nullptr, &mSurface))
    {
        toy::LogError("[VKRenderer] SDL_Vulkan_CreateSurface failed: %s", SDL_GetError());
        return false;
    }
    return true;
}

bool VKRenderer::PickPhysicalDevice()
{
    uint32_t count = 0;
    VkResult vr = vkEnumeratePhysicalDevices(mInstance, &count, nullptr);
    if (vr != VK_SUCCESS || count == 0)
    {
        toy::LogError("[VKRenderer] No Vulkan physical devices. vr=%d", static_cast<int>(vr));
        return false;
    }

    std::vector<VkPhysicalDevice> devs(count);
    vr = vkEnumeratePhysicalDevices(mInstance, &count, devs.data());
    if (vr != VK_SUCCESS)
    {
        toy::LogError("[VKRenderer] vkEnumeratePhysicalDevices(list) failed. vr=%d", static_cast<int>(vr));
        return false;
    }

    for (auto dev : devs)
    {
        const auto q = toy::vkutil::FindQueueFamilies(dev, mSurface);
        if (!q.IsComplete())
        {
            continue;
        }

        const auto de = toy::vkutil::GetDeviceExts(dev);
        if (!toy::vkutil::HasDeviceExt(VK_KHR_SWAPCHAIN_EXTENSION_NAME, de))
        {
            continue;
        }

        const auto sc = toy::vkutil::QuerySwapchainSupport(dev, mSurface);
        if (sc.formats.empty() || sc.presentModes.empty())
        {
            continue;
        }

        mPhysicalDevice = dev;
        mQueueFamilyGraphics = q.graphics.value();
        mQueueFamilyPresent = q.present.value();

        VkPhysicalDeviceProperties props{};
        vkGetPhysicalDeviceProperties(mPhysicalDevice, &props);
        toy::Log("[VKRenderer] GPU: %s", props.deviceName);
        mDeviceName = props.deviceName;

        return true;
    }

    toy::LogError("[VKRenderer] No suitable GPU found.");
    return false;
}

bool VKRenderer::CreateDeviceAndQueues()
{
    if (mPhysicalDevice == VK_NULL_HANDLE)
    {
        toy::LogError("[VKRenderer] CreateDeviceAndQueues failed: physical device is null");
        return false;
    }

    if (mQueueFamilyGraphics == UINT32_MAX || mQueueFamilyPresent == UINT32_MAX)
    {
        toy::LogError("[VKRenderer] CreateDeviceAndQueues failed: invalid queue family (graphics=%u, present=%u)",
                      mQueueFamilyGraphics, mQueueFamilyPresent);
        return false;
    }

    std::set<uint32_t> uniqueFamilies = {mQueueFamilyGraphics, mQueueFamilyPresent};

    const float prio = 1.0f;
    std::vector<VkDeviceQueueCreateInfo> qcis;
    qcis.reserve(uniqueFamilies.size());

    for (uint32_t fam : uniqueFamilies)
    {
        VkDeviceQueueCreateInfo qci{};
        qci.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        qci.queueFamilyIndex = fam;
        qci.queueCount = 1;
        qci.pQueuePriorities = &prio;
        qcis.push_back(qci);
    }

    std::vector<const char*> devExts;
    devExts.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    // Mandatory when advertised by a portability implementation such as MoltenVK.
    constexpr auto portability = VK_KHR_PORTABILITY_SUBSET_EXTENSION_NAME;
    VkPhysicalDevicePortabilitySubsetFeaturesKHR subset{};
    if (vkutil::HasDeviceExt(portability, vkutil::GetDeviceExts(mPhysicalDevice)))
    {
        devExts.push_back(portability);
        subset.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PORTABILITY_SUBSET_FEATURES_KHR;
        VkPhysicalDeviceFeatures2 query{};
        query.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        query.pNext = &subset;
        vkGetPhysicalDeviceFeatures2(mPhysicalDevice, &query);
        // Shadow maps use comparison samplers in descriptor updates.
        const auto comparison = subset.mutableComparisonSamplers;
        subset = {};
        subset.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PORTABILITY_SUBSET_FEATURES_KHR;
        subset.mutableComparisonSamplers = comparison;
    }

    // Skinned palette(set=2)はボーンindexの範囲外アクセスがあると本来UB。
    // robustBufferAccessを有効化しておくと、そのUBがGPUハング(特にAMD)ではなく
    // 単なるゼロ読みに丸められるため、ボーンパレットが大きいモデルでの
    // まれなフリーズに対する保険になる。
    VkPhysicalDeviceFeatures supported{};
    vkGetPhysicalDeviceFeatures(mPhysicalDevice, &supported);

    VkPhysicalDeviceFeatures features{};
    features.robustBufferAccess = supported.robustBufferAccess;

    // GPU-Assisted Validationがバッファ範囲外アクセスを検出するには
    // ストア/アトミック系のシェーダfeatureが要る。診断目的なので対応していれば有効化する。
    if (mEnableGpuAssistedValidation)
    {
        features.vertexPipelineStoresAndAtomics = supported.vertexPipelineStoresAndAtomics;
        features.fragmentStoresAndAtomics = supported.fragmentStoresAndAtomics;
    }

    VkDeviceCreateInfo dci{};
    dci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    dci.queueCreateInfoCount = static_cast<uint32_t>(qcis.size());
    dci.pQueueCreateInfos = qcis.data();
    dci.enabledExtensionCount = static_cast<uint32_t>(devExts.size());
    dci.ppEnabledExtensionNames = devExts.data();
    dci.pEnabledFeatures = &features;
    if (subset.sType) dci.pNext = &subset;

    // VkDeviceCreateInfo::enabledLayerCountはVulkan 1.0時代の名残で、
    //   現在は必ず0でなければならない（インスタンスレイヤーが自動的に
    //   デバイスにも適用されるため）。以前ここでkValidationLayersを
    //   デバイス側にも設定していたが、Validation Layer自体から
    //   「Device Layers have never worked since Vulkan 1.0」と
    //   VUID違反として指摘された。

    VkResult vr = vkCreateDevice(mPhysicalDevice, &dci, nullptr, &mDevice);
    if (vr != VK_SUCCESS || mDevice == VK_NULL_HANDLE)
    {
        toy::LogError("[VKRenderer] vkCreateDevice failed: %d", static_cast<int>(vr));
        mDevice = VK_NULL_HANDLE;
        return false;
    }

    vkGetDeviceQueue(mDevice, mQueueFamilyGraphics, 0, &mQueueGraphics);
    vkGetDeviceQueue(mDevice, mQueueFamilyPresent, 0, &mQueuePresent);

    if (mQueueGraphics == VK_NULL_HANDLE || mQueuePresent == VK_NULL_HANDLE)
    {
        toy::LogError("[VKRenderer] CreateDeviceAndQueues failed: device queues are null");

        vkDestroyDevice(mDevice, nullptr);
        mDevice = VK_NULL_HANDLE;
        mQueueGraphics = VK_NULL_HANDLE;
        mQueuePresent = VK_NULL_HANDLE;
        return false;
    }

    return true;
}

bool VKRenderer::CreateSwapchainAndViews()
{
    if (mDevice == VK_NULL_HANDLE || mPhysicalDevice == VK_NULL_HANDLE || mSurface == VK_NULL_HANDLE || !mWindow)
    {
        toy::LogError("[VKRenderer] CreateSwapchainAndViews failed: invalid state");
        return false;
    }

    int pixelW = 0;
    int pixelH = 0;
    SDL_GetWindowSizeInPixels(mWindow, &pixelW, &pixelH);

    if (pixelW <= 0 || pixelH <= 0)
    {
        toy::LogError("[VKRenderer] CreateSwapchainAndViews: invalid window size %dx%d", pixelW, pixelH);
        return false;
    }

    const auto sc = toy::vkutil::QuerySwapchainSupport(mPhysicalDevice, mSurface);
    if (sc.formats.empty() || sc.presentModes.empty())
    {
        toy::LogError("[VKRenderer] Swapchain support incomplete.");
        return false;
    }

    mSwapchainFormat = toy::vkutil::ChooseSurfaceFormat(sc.formats);
    const VkPresentModeKHR pm = toy::vkutil::ChoosePresentMode(sc.presentModes, /*vsync*/ mVSync);
    mSwapchainExtent = toy::vkutil::ChooseExtent(sc.caps, pixelW, pixelH);

    if (mSwapchainExtent.width == 0 || mSwapchainExtent.height == 0)
    {
        toy::LogError("[VKRenderer] CreateSwapchainAndViews: invalid extent %ux%u (window=%dx%d)",
                      mSwapchainExtent.width, mSwapchainExtent.height, pixelW, pixelH);
        return false;
    }

    // Renderer 側のスクリーンサイズも extent に揃える
    mScreenWidth = static_cast<float>(mSwapchainExtent.width);
    mScreenHeight = static_cast<float>(mSwapchainExtent.height);

    toy::LogDebug("[VKRenderer] CreateSwapchainAndViews: window=%dx%d extent=%ux%u",
                  pixelW, pixelH, mSwapchainExtent.width, mSwapchainExtent.height);

    uint32_t imageCount = sc.caps.minImageCount + 1;
    if (sc.caps.maxImageCount > 0 && imageCount > sc.caps.maxImageCount)
    {
        imageCount = sc.caps.maxImageCount;
    }

    VkSwapchainCreateInfoKHR sci{};
    sci.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    sci.surface = mSurface;
    sci.minImageCount = imageCount;
    sci.imageFormat = mSwapchainFormat.format;
    sci.imageColorSpace = mSwapchainFormat.colorSpace;
    sci.imageExtent = mSwapchainExtent;
    sci.imageArrayLayers = 1;
    sci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;

    const uint32_t qIdx[] = {mQueueFamilyGraphics, mQueueFamilyPresent};
    if (mQueueFamilyGraphics != mQueueFamilyPresent)
    {
        sci.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        sci.queueFamilyIndexCount = 2;
        sci.pQueueFamilyIndices = qIdx;
    }
    else
    {
        sci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        sci.queueFamilyIndexCount = 0;
        sci.pQueueFamilyIndices = nullptr;
    }

    sci.preTransform = sc.caps.currentTransform;
    sci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    sci.presentMode = pm;
    sci.clipped = VK_TRUE;
    sci.oldSwapchain = VK_NULL_HANDLE;

    VkResult vr = vkCreateSwapchainKHR(mDevice, &sci, nullptr, &mSwapchain);
    if (vr != VK_SUCCESS || mSwapchain == VK_NULL_HANDLE)
    {
        toy::LogError("[VKRenderer] vkCreateSwapchainKHR failed: %d", static_cast<int>(vr));
        mSwapchain = VK_NULL_HANDLE;
        return false;
    }

    uint32_t scImgCount = 0;
    vr = vkGetSwapchainImagesKHR(mDevice, mSwapchain, &scImgCount, nullptr);
    if (vr != VK_SUCCESS || scImgCount == 0)
    {
        toy::LogError("[VKRenderer] vkGetSwapchainImagesKHR(count) failed: %d", static_cast<int>(vr));
        vkDestroySwapchainKHR(mDevice, mSwapchain, nullptr);
        mSwapchain = VK_NULL_HANDLE;
        return false;
    }

    mSwapchainImages.assign(scImgCount, VK_NULL_HANDLE);
    vr = vkGetSwapchainImagesKHR(mDevice, mSwapchain, &scImgCount, mSwapchainImages.data());
    if (vr != VK_SUCCESS)
    {
        toy::LogError("[VKRenderer] vkGetSwapchainImagesKHR(list) failed: %d", static_cast<int>(vr));
        mSwapchainImages.clear();
        vkDestroySwapchainKHR(mDevice, mSwapchain, nullptr);
        mSwapchain = VK_NULL_HANDLE;
        return false;
    }

    mImagesInFlight.assign(scImgCount, VK_NULL_HANDLE);

    // renderFinishedはswapchain image単位(EndFrame()参照)。
    mRenderFinishedByImage.assign(scImgCount, VK_NULL_HANDLE);
    for (uint32_t i = 0; i < scImgCount; ++i)
    {
        VkSemaphoreCreateInfo semCI{};
        semCI.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        if (vkCreateSemaphore(mDevice, &semCI, nullptr, &mRenderFinishedByImage[i]) != VK_SUCCESS)
        {
            toy::LogError("[VKRenderer] vkCreateSemaphore(renderFinished) failed (index=%u)", i);

            for (VkSemaphore& s : mRenderFinishedByImage)
            {
                if (s != VK_NULL_HANDLE)
                {
                    vkDestroySemaphore(mDevice, s, nullptr);
                    s = VK_NULL_HANDLE;
                }
            }
            mRenderFinishedByImage.clear();
            mImagesInFlight.clear();
            mSwapchainImages.clear();

            vkDestroySwapchainKHR(mDevice, mSwapchain, nullptr);
            mSwapchain = VK_NULL_HANDLE;
            return false;
        }
    }

    mSwapchainImageViews.assign(scImgCount, VK_NULL_HANDLE);
    for (uint32_t i = 0; i < scImgCount; ++i)
    {
        VkImageViewCreateInfo iv{};
        iv.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        iv.image = mSwapchainImages[i];
        iv.viewType = VK_IMAGE_VIEW_TYPE_2D;
        iv.format = mSwapchainFormat.format;
        iv.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        iv.subresourceRange.baseMipLevel = 0;
        iv.subresourceRange.levelCount = 1;
        iv.subresourceRange.baseArrayLayer = 0;
        iv.subresourceRange.layerCount = 1;

        vr = vkCreateImageView(mDevice, &iv, nullptr, &mSwapchainImageViews[i]);
        if (vr != VK_SUCCESS || mSwapchainImageViews[i] == VK_NULL_HANDLE)
        {
            toy::LogError("[VKRenderer] vkCreateImageView failed: %d (index=%u)", static_cast<int>(vr), i);

            for (VkImageView& view : mSwapchainImageViews)
            {
                if (view != VK_NULL_HANDLE)
                {
                    vkDestroyImageView(mDevice, view, nullptr);
                    view = VK_NULL_HANDLE;
                }
            }
            mSwapchainImageViews.clear();
            mSwapchainImages.clear();
            mImagesInFlight.clear();

            for (VkSemaphore& s : mRenderFinishedByImage)
            {
                if (s != VK_NULL_HANDLE)
                {
                    vkDestroySemaphore(mDevice, s, nullptr);
                    s = VK_NULL_HANDLE;
                }
            }
            mRenderFinishedByImage.clear();

            vkDestroySwapchainKHR(mDevice, mSwapchain, nullptr);
            mSwapchain = VK_NULL_HANDLE;
            return false;
        }
    }

    return true;
}

//--------------------------------------------------------------
// Depth for swapchain (唯一のdepth生成経路)
//--------------------------------------------------------------
bool VKRenderer::CreateDepthForSwapchain()
{
    if (!mPhysicalDevice || !mDevice)
    {
        return false;
    }

    mDepthFormat = toy::vkutil::ChooseDepthFormat(mPhysicalDevice);
    if (mDepthFormat == VK_FORMAT_UNDEFINED)
    {
        toy::LogError("[VKRenderer] ChooseDepthFormat returned UNDEFINED");
        return false;
    }

    DestroyDepthForSwapchain();

    if (!toy::vkutil::CreateImage2D(mPhysicalDevice, mDevice, mSwapchainExtent.width, mSwapchainExtent.height,
                                    mDepthFormat, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                                    VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, mDepthImage, mDepthMemory,
                                    VK_IMAGE_LAYOUT_UNDEFINED))
    {
        toy::LogError("[VKRenderer] CreateImage2D(depth) failed");
        return false;
    }

    VkImageAspectFlags aspect = VK_IMAGE_ASPECT_DEPTH_BIT;
    if (toy::vkutil::HasStencilComponent(mDepthFormat))
    {
        aspect |= VK_IMAGE_ASPECT_STENCIL_BIT;
    }

    mDepthImageView = toy::vkutil::CreateImageView2D(mDevice, mDepthImage, mDepthFormat, aspect);
    if (mDepthImageView == VK_NULL_HANDLE)
    {
        toy::LogError("[VKRenderer] CreateImageView2D(depth) failed");
        return false;
    }

    return true;
}

void VKRenderer::DestroyDepthForSwapchain()
{
    if (!mDevice)
    {
        return;
    }

    if (mDepthImageView)
    {
        vkDestroyImageView(mDevice, mDepthImageView, nullptr);
        mDepthImageView = VK_NULL_HANDLE;
    }
    if (mDepthImage)
    {
        vkDestroyImage(mDevice, mDepthImage, nullptr);
        mDepthImage = VK_NULL_HANDLE;
    }
    if (mDepthMemory)
    {
        vkFreeMemory(mDevice, mDepthMemory, nullptr);
        mDepthMemory = VK_NULL_HANDLE;
    }
}

//--------------------------------------------------------------
// RenderPass (swapchain) : Color + Depth
//--------------------------------------------------------------
bool VKRenderer::CreateRenderPass()
{
    if (mRenderPass != VK_NULL_HANDLE)
    {
        return true;
    }
    if (!mDevice)
    {
        toy::LogError("[VKRenderer] CreateRenderPass: mDevice is null");
        return false;
    }
    if (mDepthFormat == VK_FORMAT_UNDEFINED)
    {
        toy::LogError("[VKRenderer] CreateRenderPass: depth format undefined");
        return false;
    }

    VkAttachmentDescription color{};
    color.format = mSwapchainFormat.format;
    color.samples = VK_SAMPLE_COUNT_1_BIT;
    color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    color.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    color.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    color.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    color.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentDescription depth{};
    depth.format = mDepthFormat;
    depth.samples = VK_SAMPLE_COUNT_1_BIT;
    depth.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depth.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depth.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    depth.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depth.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    depth.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkAttachmentReference colorRef{};
    colorRef.attachment = 0;
    colorRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkAttachmentReference depthRef{};
    depthRef.attachment = 1;
    depthRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorRef;
    subpass.pDepthStencilAttachment = &depthRef;

    const auto dep = vkutil::SceneDependency();

    VkAttachmentDescription atts[2] = {color, depth};

    VkRenderPassCreateInfo rpci{};
    rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpci.attachmentCount = 2;
    rpci.pAttachments = atts;
    rpci.subpassCount = 1;
    rpci.pSubpasses = &subpass;
    rpci.dependencyCount = 1;
    rpci.pDependencies = &dep;

    VkResult vr = vkCreateRenderPass(mDevice, &rpci, nullptr, &mRenderPass);
    if (vr != VK_SUCCESS || mRenderPass == VK_NULL_HANDLE)
    {
        toy::LogError("[VKRenderer] vkCreateRenderPass failed: %d", static_cast<int>(vr));
        return false;
    }

    return true;
}

bool VKRenderer::CreateFramebuffers()
{
    if (!mDevice)
    {
        toy::LogError("[VKRenderer] CreateFramebuffers: mDevice is null");
        return false;
    }
    if (mRenderPass == VK_NULL_HANDLE)
    {
        toy::LogError("[VKRenderer] CreateFramebuffers: mRenderPass is null");
        return false;
    }
    if (mSwapchainImageViews.empty())
    {
        toy::LogError("[VKRenderer] CreateFramebuffers: no swapchain image views");
        return false;
    }
    if (mDepthImageView == VK_NULL_HANDLE)
    {
        toy::LogError("[VKRenderer] CreateFramebuffers: depth view is null");
        return false;
    }

    for (auto fb : mFramebuffers)
    {
        if (fb)
        {
            vkDestroyFramebuffer(mDevice, fb, nullptr);
        }
    }
    mFramebuffers.clear();

    mFramebuffers.resize(mSwapchainImageViews.size(), VK_NULL_HANDLE);

    for (size_t i = 0; i < mSwapchainImageViews.size(); ++i)
    {
        VkImageView attachments[] = {mSwapchainImageViews[i], mDepthImageView};

        VkFramebufferCreateInfo fci{};
        fci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        fci.renderPass = mRenderPass;
        fci.attachmentCount = 2;
        fci.pAttachments = attachments;
        fci.width = mSwapchainExtent.width;
        fci.height = mSwapchainExtent.height;
        fci.layers = 1;

        VkResult vr = vkCreateFramebuffer(mDevice, &fci, nullptr, &mFramebuffers[i]);
        if (vr != VK_SUCCESS || mFramebuffers[i] == VK_NULL_HANDLE)
        {
            toy::LogError("[VKRenderer] vkCreateFramebuffer failed: %d (i=%zu)", static_cast<int>(vr), i);
            return false;
        }
    }

    return true;
}

} // namespace toy
