
#include "Global.h"

/**
 * Canvas constructor.
 */
Canvas::Canvas(Window window) {
    mWindow = window;

    createAllWindowButtons();

    srand(static_cast<unsigned int>(time(nullptr)));
}

/**
 * Canvas destructor.
 */
Canvas::~Canvas() {
    uninitCanvas();
}

/**
 * Init method for Vulkan graphics tools.
 */
bool
Canvas::initCanvas() {
    if (mInitialized) {
        return true;
    }

    mCanvasWidth = mSettingsHelper->getCanvasWidth();
    mCanvasHeight = mSettingsHelper->getCanvasHeight();

    const XRenderColor FLAKE_COLOR_ONE = mSettingsHelper->
        getColorSetting(SettingsHelper::SNOW_FLAKES_COLOR_ONE);
    mFlakeColors[0] = FLAKE_COLOR_ONE;

    const XRenderColor FLAKE_COLOR_TWO = mSettingsHelper->
        getColorSetting(SettingsHelper::SNOW_FLAKES_COLOR_TWO);
    mFlakeColors[1] = FLAKE_COLOR_TWO;

    const XRenderColor FLAKE_COLOR_THREE = mSettingsHelper->
        getColorSetting(SettingsHelper::SNOW_FLAKES_COLOR_THREE);
    mFlakeColors[2] = FLAKE_COLOR_THREE;

    const XRenderColor FLAKE_COLOR_FOUR = mSettingsHelper->
        getColorSetting(SettingsHelper::SNOW_FLAKES_COLOR_FOUR);
    mFlakeColors[3] = FLAKE_COLOR_FOUR;

    mStormItemCount = (float) mSettingsHelper->getIntSetting(
        SettingsHelper::SNOW_FLAKES_COUNT);

    try {
        // Vulkan Instance.
        VkApplicationInfo appInfo{};
        appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        appInfo.apiVersion = VK_API_VERSION_1_3;

        const char* instanceExtensions[] = {
            VK_KHR_SURFACE_EXTENSION_NAME,
            VK_KHR_XLIB_SURFACE_EXTENSION_NAME
        };

        VkInstanceCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        createInfo.pApplicationInfo = &appInfo;
        createInfo.enabledExtensionCount = 2;
        createInfo.ppEnabledExtensionNames = instanceExtensions;

        if (vkCreateInstance(&createInfo, nullptr, &mInstance) !=
            VK_SUCCESS) {
            cout << XCOLOR_RED << "Failed to create instance! Ensure "
                "your drivers support Vulkan 1.3" << XCOLOR_NORMAL << endl;
            uninitCanvas();
            return false;
        }

        // Window Surface.
        VkXlibSurfaceCreateInfoKHR surfaceCreateInfo{};
        surfaceCreateInfo.sType =
            VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
        surfaceCreateInfo.dpy = mDisplay;
        surfaceCreateInfo.window = mWindow;

        if (vkCreateXlibSurfaceKHR(mInstance, &surfaceCreateInfo,
            nullptr, &mSurface) != VK_SUCCESS) {
            cout << XCOLOR_RED << "Failed to create X11 "
                "Vulkan surface!" << XCOLOR_NORMAL << endl;
            uninitCanvas();
            return false;
        }

        // Physical Device & Queue Family.
        uint32_t deviceCount = 0;
        vkEnumeratePhysicalDevices(mInstance, &deviceCount, nullptr);
        if (deviceCount == 0) {
            cout << XCOLOR_RED << "Failed to find GPUs with "
                "Vulkan support!" << XCOLOR_NORMAL << endl;
            uninitCanvas();
            return false;
        }
        vector<VkPhysicalDevice> devices(deviceCount);
        vkEnumeratePhysicalDevices(mInstance, &deviceCount,
            devices.data());
        mPhysicalDevice = devices[0];

        uint32_t queueFamilyCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(mPhysicalDevice,
            &queueFamilyCount, nullptr);
        vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
        vkGetPhysicalDeviceQueueFamilyProperties(mPhysicalDevice,
            &queueFamilyCount, queueFamilies.data());

        mGraphicsQueueFamilyIndex = -1;
        for (int i = 0; i < static_cast<int>(queueFamilyCount); i++) {
            if (queueFamilies[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
                mGraphicsQueueFamilyIndex = i;
                break;
            }
        }

        if (mGraphicsQueueFamilyIndex == -1) {
            cout << XCOLOR_RED << "Failed to find a graphics "
                "queue family!" << XCOLOR_NORMAL << endl;
            uninitCanvas();
            return false;
        }

        // Logical Device.
        float queuePriority = 1.0f;
        VkDeviceQueueCreateInfo queueCreateInfo{};
        queueCreateInfo.sType =
            VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        queueCreateInfo.queueFamilyIndex = static_cast<uint32_t>(
            mGraphicsQueueFamilyIndex);
        queueCreateInfo.queueCount = 1;
        queueCreateInfo.pQueuePriorities = &queuePriority;

        VkPhysicalDeviceDynamicRenderingFeatures
            dynamicRenderingFeatures{};
        dynamicRenderingFeatures.sType =
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES;
        dynamicRenderingFeatures.dynamicRendering = VK_TRUE;

        const vector<const char*> deviceExtensions = {
            VK_KHR_SWAPCHAIN_EXTENSION_NAME };

        VkDeviceCreateInfo deviceCreateInfo{};
        deviceCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        deviceCreateInfo.pNext = &dynamicRenderingFeatures;
        deviceCreateInfo.queueCreateInfoCount = 1;
        deviceCreateInfo.pQueueCreateInfos = &queueCreateInfo;
        deviceCreateInfo.enabledExtensionCount = static_cast<uint32_t>(
            deviceExtensions.size());
        deviceCreateInfo.ppEnabledExtensionNames =
            deviceExtensions.data();

        VkResult result = vkCreateDevice(mPhysicalDevice,
            &deviceCreateInfo, nullptr, &mDevice);
        if (result != VK_SUCCESS) {
            cout << XCOLOR_RED << "Failed to create logical device! "
                "Error code: " << result << "." << XCOLOR_NORMAL << endl;
            uninitCanvas();
            return false;
        }

        vkGetDeviceQueue(mDevice, static_cast<uint32_t>(
            mGraphicsQueueFamilyIndex), 0, &mGraphicsQueue);

        // Swapchain.
        VkSwapchainCreateInfoKHR swapchainCreateInfo{};
        swapchainCreateInfo.sType =
            VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        swapchainCreateInfo.surface = mSurface;
        swapchainCreateInfo.minImageCount = 2;
        swapchainCreateInfo.imageFormat = VK_FORMAT_B8G8R8A8_UNORM;
        swapchainCreateInfo.imageColorSpace =
            VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
        swapchainCreateInfo.imageExtent = {
            mCanvasWidth, mCanvasHeight };
        swapchainCreateInfo.imageArrayLayers = 1;
        swapchainCreateInfo.imageUsage =
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        swapchainCreateInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        swapchainCreateInfo.preTransform =
            VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
        swapchainCreateInfo.compositeAlpha =
            VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR;
        swapchainCreateInfo.presentMode = VK_PRESENT_MODE_FIFO_KHR;
        swapchainCreateInfo.clipped = VK_TRUE;

        if (vkCreateSwapchainKHR(mDevice, &swapchainCreateInfo,
            nullptr, &mSwapchain) != VK_SUCCESS) {
            cout << XCOLOR_RED << "Failed to create "
                "swapchain!\n" << XCOLOR_NORMAL << endl;
            uninitCanvas();
            return false;
        }

        uint32_t imageCount = 0;
        vkGetSwapchainImagesKHR(mDevice, mSwapchain, &imageCount,
            nullptr);
        mSwapchainImages.resize(imageCount);
        vkGetSwapchainImagesKHR(mDevice, mSwapchain, &imageCount,
            mSwapchainImages.data());

        // Swapchain Image Views.
        mSwapchainImageViews.resize(imageCount, VK_NULL_HANDLE);
        for (size_t i = 0; i < mSwapchainImages.size(); i++) {
            VkImageViewCreateInfo viewInfo{};
            viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            viewInfo.image = mSwapchainImages[i];
            viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
            viewInfo.format = VK_FORMAT_B8G8R8A8_UNORM;
            viewInfo.components = { VK_COMPONENT_SWIZZLE_IDENTITY,
                VK_COMPONENT_SWIZZLE_IDENTITY,
                VK_COMPONENT_SWIZZLE_IDENTITY,
                VK_COMPONENT_SWIZZLE_IDENTITY
            };
            viewInfo.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT,
                0, 1, 0, 1 };

            if (vkCreateImageView(mDevice, &viewInfo, nullptr,
                &mSwapchainImageViews[i]) != VK_SUCCESS) {
                cout << XCOLOR_RED << "Failed to create swapchain "
                    "image view " << i << "!" << XCOLOR_NORMAL << endl;
                uninitCanvas();
                return false;
            }
        }

        // Pipeline Layout & Shaders.
        VkPushConstantRange pushConstantRange{};
        pushConstantRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
        pushConstantRange.offset = 0;
        pushConstantRange.size = sizeof(PushConstants);

        VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
        pipelineLayoutInfo.sType =
            VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipelineLayoutInfo.pushConstantRangeCount = 1;
        pipelineLayoutInfo.pPushConstantRanges = &pushConstantRange;

        if (vkCreatePipelineLayout(mDevice, &pipelineLayoutInfo,
            nullptr, &mPipelineLayout) != VK_SUCCESS) {
            cout << XCOLOR_RED << "Failed to create graphics "
                "pipeline layout!" << XCOLOR_NORMAL << endl;
            uninitCanvas();
            return false;
        }

        mVertShaderModule = getShaderModule(getShaderFile(
            "flakeShader.vert.spv"));
        mFragShaderModule = getShaderModule(getShaderFile(
            "flakeShader.frag.spv"));

        // Graphics Pipeline.
        VkPipelineShaderStageCreateInfo vertShaderStageInfo{};
        vertShaderStageInfo.sType =
            VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        vertShaderStageInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
        vertShaderStageInfo.module = mVertShaderModule;
        vertShaderStageInfo.pName = "main";

        VkPipelineShaderStageCreateInfo fragShaderStageInfo{};
        fragShaderStageInfo.sType =
            VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        fragShaderStageInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        fragShaderStageInfo.module = mFragShaderModule;
        fragShaderStageInfo.pName = "main";

        VkPipelineShaderStageCreateInfo shaderStages[] = {
            vertShaderStageInfo, fragShaderStageInfo };

        VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
        vertexInputInfo.sType =
            VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

        VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
        inputAssembly.sType =
            VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;

        VkViewport viewport{ 0.0f, 0.0f, static_cast<float>(mCanvasWidth),
            static_cast<float>(mCanvasHeight), 0.0f, 1.0f };
        VkRect2D scissor{ {0, 0}, {mCanvasWidth, mCanvasHeight} };

        VkPipelineViewportStateCreateInfo viewportState{};
        viewportState.sType =
            VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewportState.viewportCount = 1;
        viewportState.pViewports = &viewport;
        viewportState.scissorCount = 1;
        viewportState.pScissors = &scissor;

        VkPipelineRasterizationStateCreateInfo rasterizer{};
        rasterizer.sType =
            VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        rasterizer.lineWidth = 1.0f;

        VkPipelineMultisampleStateCreateInfo multisampling{};
        multisampling.sType =
            VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        VkPipelineColorBlendAttachmentState colorBlendAttachment{};
        colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT |
            VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT |
            VK_COLOR_COMPONENT_A_BIT;
        colorBlendAttachment.blendEnable = VK_TRUE;
        colorBlendAttachment.srcColorBlendFactor =
            VK_BLEND_FACTOR_SRC_ALPHA;
        colorBlendAttachment.dstColorBlendFactor =
            VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
        colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
        colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;

        VkPipelineColorBlendStateCreateInfo colorBlending{};
        colorBlending.sType =
            VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        colorBlending.logicOp = VK_LOGIC_OP_COPY;
        colorBlending.attachmentCount = 1;
        colorBlending.pAttachments = &colorBlendAttachment;

        VkPipelineRenderingCreateInfo pipelineRenderingCreateInfo{};
        pipelineRenderingCreateInfo.sType =
            VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
        pipelineRenderingCreateInfo.colorAttachmentCount = 1;
        VkFormat colorFormat = VK_FORMAT_B8G8R8A8_UNORM;
        pipelineRenderingCreateInfo.pColorAttachmentFormats =
            &colorFormat;

        VkGraphicsPipelineCreateInfo pipelineInfo{};
        pipelineInfo.sType =
            VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        pipelineInfo.pNext = &pipelineRenderingCreateInfo;
        pipelineInfo.stageCount = 2;
        pipelineInfo.pStages = shaderStages;
        pipelineInfo.pVertexInputState = &vertexInputInfo;
        pipelineInfo.pInputAssemblyState = &inputAssembly;
        pipelineInfo.pViewportState = &viewportState;
        pipelineInfo.pRasterizationState = &rasterizer;
        pipelineInfo.pMultisampleState = &multisampling;
        pipelineInfo.pColorBlendState = &colorBlending;
        pipelineInfo.layout = mPipelineLayout;

        if (vkCreateGraphicsPipelines(mDevice, VK_NULL_HANDLE, 1,
            &pipelineInfo, nullptr, &mGraphicsPipeline) != VK_SUCCESS) {
            cout << XCOLOR_RED << "Failed to create "
                "graphics pipeline!" << XCOLOR_NORMAL << endl;
            uninitCanvas();
            return false;
        }

        // Buttons Pipeline.
        if (!createButtonPipeline()) {
            uninitCanvas();
            return false;
        }

        // Command Pool & Command Buffer.
        VkCommandPoolCreateInfo poolInfo{};
        poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        poolInfo.queueFamilyIndex = static_cast<uint32_t>(
            mGraphicsQueueFamilyIndex);

        if (vkCreateCommandPool(mDevice, &poolInfo, nullptr,
            &mCommandPool) != VK_SUCCESS) {
            cout << XCOLOR_RED << "Failed to create "
                "command pool!" << XCOLOR_NORMAL << endl;
            uninitCanvas();
            return false;
        }

        VkCommandBufferAllocateInfo allocInfo{};
        allocInfo.sType =
            VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocInfo.commandPool = mCommandPool;
        allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocInfo.commandBufferCount = 1;

        if (vkAllocateCommandBuffers(mDevice, &allocInfo,
            &mCommandBuffer) != VK_SUCCESS) {
            cout << XCOLOR_RED << "Failed to allocate "
                "command buffer!" << XCOLOR_NORMAL << endl;
            uninitCanvas();
            return false;
        }

        // Synchronization Primitives.
        VkSemaphoreCreateInfo semaphoreInfo{};
        semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        VkFenceCreateInfo fenceInfo{};
        fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

        if (vkCreateSemaphore(mDevice, &semaphoreInfo, nullptr,
                &mImageAvailableSemaphore) != VK_SUCCESS ||
            vkCreateSemaphore(mDevice, &semaphoreInfo, nullptr,
                &mRenderFinishedSemaphore) != VK_SUCCESS ||
            vkCreateFence(mDevice, &fenceInfo, nullptr,
                &mInFlightFence) != VK_SUCCESS) {
            cout << XCOLOR_RED << "Failed to create "
                "synchronization objects!" << XCOLOR_NORMAL << endl;
            uninitCanvas();
            return false;
        }

        // Custom domain objects.
        initStormItems();

    } catch (const exception& e) {
        cout << XCOLOR_RED << "error: " << e.what() << 
            "." << XCOLOR_NORMAL << endl;
        uninitCanvas();
        return false;
    }

    mInitialized = true;
    return true;
}

/**
 * Init Canvas & its storm items array.
 */
void
Canvas::initStormItems() {
    mWindBlowing = false;

    mWindDirection = rand() % 2 ? 1 : -1;
    const int WIND_LENGTH = mSettingsHelper->getIntSetting(
        SettingsHelper::WIND_LENGTH);
    mWindDuration = WIND_LENGTH;

    const int WIND_STRENGTH = mSettingsHelper->getIntSetting(
        SettingsHelper::WIND_STRENGTH);
    mWhirlVelocity = WIND_STRENGTH * WHIRL_VELOCITY_FACTOR;
    mWindVelocity = mWhirlVelocity * 0.6f * mWindDirection;

    mUpdateWindVelocityTimer = 0.0;
    mUpdateWindDirAndDurTimer = 0.0;

    mPrevWindTime = 0.0;
    mPrevWindTimeInited = false;
    mRollingWindXVelocity = 0.0f;

    mFlakeX.resize(mStormItemCount);
    mFlakeY.resize(mStormItemCount);
    mFlakeRadiusX.resize(mStormItemCount);
    mFlakeRadiusY.resize(mStormItemCount);
    mSpeedX.resize(mStormItemCount);
    mSpeedY.resize(mStormItemCount);
    mInitialSpeedY.resize(mStormItemCount);

    mFlakeColor.resize(mStormItemCount);
    mFlakeRotation.resize(mStormItemCount);
    mSpinSpeed.resize(mStormItemCount);
    mFlakeVariation.resize(mStormItemCount);

    mFlakeMass.resize(mStormItemCount);
    mWindSensitivity.resize(mStormItemCount);

    for (int i = 0; i < mStormItemCount; i++) {
        updateStormItem(i, true);
    }
}

/**
 * Update each storm items position, etc during the storm.
 */
void
Canvas::updateStormItem(int particle, bool randomY) {
    // Randomize individual flake size.
    const int MIN_FLAKE_SIZE = mSettingsHelper->
        getSettingsIntRangeMinimum(SettingsHelper::SNOW_FLAKES_SIZE);
    const int MAX_FLAKE_SIZE = mSettingsHelper->
        getIntSetting(SettingsHelper::SNOW_FLAKES_SIZE);

    const int FLAKE_SIZE = MIN_FLAKE_SIZE +
        (rand() % (MAX_FLAKE_SIZE - MIN_FLAKE_SIZE + 1));

    mFlakeRadiusX[particle] = (FLAKE_SIZE + 1) /
         static_cast<float>(mCanvasWidth);
    mFlakeRadiusY[particle] = (FLAKE_SIZE + 1) /
         static_cast<float>(mCanvasHeight);

    mFlakeX[particle] = -1.0f + static_cast<float>(rand()) /
        (static_cast<float>(RAND_MAX / 2.0f));
    if (randomY) {
        mFlakeY[particle] = -1.0f + static_cast<float>(rand()) /
            (static_cast<float>(RAND_MAX / 2.0f));
    } else {
        mFlakeY[particle] = -1.0f - mFlakeRadiusY[particle];
    }

    mFlakeColor[particle] = mFlakeColors[rand() % 4];
    mFlakeVariation[particle] = static_cast<float>(rand()) /
        (static_cast<float>(RAND_MAX / 10.0f));
    mSpinSpeed[particle] = -0.01f + static_cast<float>(rand()) /
        (static_cast<float>(RAND_MAX / 0.02f));
    mFlakeRotation[particle] = static_cast<float>(rand()) /
        (static_cast<float>(RAND_MAX / 6.28318f));

    const float minMass = 0.4f;
    const float maxMass = 2.8f;
    mFlakeMass[particle] = minMass + static_cast<float>(rand()) /
        (static_cast<float>(RAND_MAX / (maxMass - minMass)));

    const float minSensitivity =  0.3f;
    const float maxSensitivity = 2.0f;
    mWindSensitivity[particle] = minSensitivity + static_cast<float>(
        rand()) / (static_cast<float>(RAND_MAX /
            (maxSensitivity - minSensitivity)));

    const float minBaseSpeed = 0.008f;
    const float maxBaseSpeed = 0.012f;
    const float baseSpeed = minBaseSpeed + static_cast<float>(rand()) /
        (static_cast<float>(RAND_MAX / (maxBaseSpeed - minBaseSpeed)));

    mSpeedX[particle] = 0.0f;
    mSpeedY[particle] = baseSpeed;
    mInitialSpeedY[particle] = baseSpeed;
}

/**
 * Uninit method for Vulkan graphics tools.
 */
void
Canvas::uninitCanvas() {
    if (mDevice != VK_NULL_HANDLE) {
        // Wait for GPU work to complete.
        if (mInFlightFence != VK_NULL_HANDLE) {
            vkWaitForFences(mDevice, 1, &mInFlightFence, VK_TRUE,
                UINT64_MAX);
        }
        vkDeviceWaitIdle(mDevice);

        // Synchronization primitives.
        if (mRenderFinishedSemaphore != VK_NULL_HANDLE) {
            vkDestroySemaphore(mDevice, mRenderFinishedSemaphore,
                nullptr);
            mRenderFinishedSemaphore = VK_NULL_HANDLE;
        }
        if (mImageAvailableSemaphore != VK_NULL_HANDLE) {
            vkDestroySemaphore(mDevice, mImageAvailableSemaphore,
                nullptr);
            mImageAvailableSemaphore = VK_NULL_HANDLE;
        }
        if (mInFlightFence != VK_NULL_HANDLE) {
            vkDestroyFence(mDevice, mInFlightFence, nullptr);
            mInFlightFence = VK_NULL_HANDLE;
        }

        // Command Pool (automatically frees mCommandBuffer).
        if (mCommandPool != VK_NULL_HANDLE) {
            vkDestroyCommandPool(mDevice, mCommandPool, nullptr);
            mCommandPool = VK_NULL_HANDLE;
            mCommandBuffer = VK_NULL_HANDLE;
        }

        // Pipeline & Layout & Shaders.
        if (mGraphicsPipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(mDevice, mGraphicsPipeline, nullptr);
            mGraphicsPipeline = VK_NULL_HANDLE;
        }
        if (mPipelineLayout != VK_NULL_HANDLE) {
            vkDestroyPipelineLayout(mDevice, mPipelineLayout, nullptr);
            mPipelineLayout = VK_NULL_HANDLE;
        }
        if (mVertShaderModule != VK_NULL_HANDLE) {
            vkDestroyShaderModule(mDevice, mVertShaderModule, nullptr);
            mVertShaderModule = VK_NULL_HANDLE;
        }
        if (mFragShaderModule != VK_NULL_HANDLE) {
            vkDestroyShaderModule(mDevice, mFragShaderModule, nullptr);
            mFragShaderModule = VK_NULL_HANDLE;
        }

        // Swapchain Image Views & Swapchain.
        for (VkImageView imageView : mSwapchainImageViews) {
            if (imageView != VK_NULL_HANDLE) {
                vkDestroyImageView(mDevice, imageView, nullptr);
            }
        }
        mSwapchainImageViews.clear();
        mSwapchainImages.clear();

        if (mSwapchain != VK_NULL_HANDLE) {
            vkDestroySwapchainKHR(mDevice, mSwapchain, nullptr);
            mSwapchain = VK_NULL_HANDLE;
        }

        // Free custom sub-system resources.
        uninitStormItems();

        // Button Pipeline.
        if (mButtonPipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(mDevice, mButtonPipeline, nullptr);
            mButtonPipeline = VK_NULL_HANDLE;
        }
        if (mButtonPipelineLayout != VK_NULL_HANDLE) {
            vkDestroyPipelineLayout(mDevice, mButtonPipelineLayout,
                nullptr);
            mButtonPipelineLayout = VK_NULL_HANDLE;
        }
        if (mButtonVertShaderModule != VK_NULL_HANDLE) {
            vkDestroyShaderModule(mDevice, mButtonVertShaderModule,
                nullptr);
            mButtonVertShaderModule = VK_NULL_HANDLE;
        }
        if (mButtonFragShaderModule != VK_NULL_HANDLE) {
            vkDestroyShaderModule(mDevice, mButtonFragShaderModule,
                nullptr);
            mButtonFragShaderModule = VK_NULL_HANDLE;
        }

        // Logical Device.
        vkDestroyDevice(mDevice, nullptr);
        mDevice = VK_NULL_HANDLE;
        mGraphicsQueue = VK_NULL_HANDLE;
    }

    // Surface & Instance.
    if (mInstance != VK_NULL_HANDLE) {
        if (mSurface != VK_NULL_HANDLE) {
            vkDestroySurfaceKHR(mInstance, mSurface, nullptr);
            mSurface = VK_NULL_HANDLE;
        }
        vkDestroyInstance(mInstance, nullptr);
        mInstance = VK_NULL_HANDLE;
    }

    mInitialized = false;
}

/**
 *
 */
int
Canvas::getButtonCount() const {
    return mButtons.size();
}

/**
 *
 */
Button*
Canvas::getButton(const int index) const {
    return mButtons[index];
}

/**
 * This method defines the Control buttons.
 */
void
Canvas::createAllWindowButtons() {

    mPinButton = new PinButton(mSettingsHelper->getWindowWidth() - 2 *
        Button::BUTTON_WIDTH, 0);

    mQuitButton = new QuitButton(mSettingsHelper->getWindowWidth() -
        Button::BUTTON_WIDTH, 0);

    mConfigButton = new ConfigButton(0, mSettingsHelper->
        getWindowHeight() - Button::BUTTON_HEIGHT);

    mMoveButton = new MoveButton(0, 0);

    mSizeButton = new SizeButton(mSettingsHelper->
        getWindowWidth() - Button::BUTTON_WIDTH, mSettingsHelper->
        getWindowHeight() - Button::BUTTON_HEIGHT);

    // Pin Button First.
    mButtons.push_back(mPinButton);

    // All others.
    mButtons.push_back(mQuitButton);
    mButtons.push_back(mConfigButton);
    mButtons.push_back(mMoveButton);
    mButtons.push_back(mSizeButton);
}

/**
 * This method updates the defined Control buttons.
 */
void
Canvas::updateAllWindowButtons() {
    mPinButton->setX(mSettingsHelper->
        getWindowWidth() - 2 * Button::BUTTON_WIDTH);
    mPinButton->setY(0);

    mQuitButton->setX(mSettingsHelper->
        getWindowWidth() - Button::BUTTON_WIDTH);
    mQuitButton->setY(0);

    mConfigButton->setX(0);
    mConfigButton->setY(mSettingsHelper->getWindowHeight() -
        Button::BUTTON_HEIGHT);

    mMoveButton->setX(0);
    mMoveButton->setY(0);

    mSizeButton->setX(mSettingsHelper-> getWindowWidth() -
        Button::BUTTON_WIDTH);
    mSizeButton->setY(mSettingsHelper->getWindowHeight() -
        Button::BUTTON_HEIGHT);
}

/**
 * Uninit Storm Items.
 */
void
Canvas::uninitStormItems() {
    mFlakeX.clear();
    mFlakeY.clear();
    mFlakeRadiusX.clear();
    mFlakeRadiusY.clear();
    mSpeedX.clear();
    mSpeedY.clear();
    mFlakeColor.clear();
    mFlakeRotation.clear();
    mSpinSpeed.clear();
    mFlakeVariation.clear();
    mFlakeMass.clear();
    mWindSensitivity.clear();
}

/**
 * Draw Canvas control buttons.
 */
void
Canvas::drawButtons() {
    vkCmdBindPipeline(mCommandBuffer,
        VK_PIPELINE_BIND_POINT_GRAPHICS, mButtonPipeline);

    const int BUTTONS_COUNT = mButtons.size();
    const int CONFIG_MODE = mSettingsHelper->getConfigMode() ? 1 : 0;

    for (int i = 0; i < BUTTONS_COUNT; i++) {
        Button* button = mButtons[i];

        if (!button->isVisible()) {
            continue;
        }

        const ButtonPushConstants PUSH_CONSTANTS {
            static_cast<float>(mCanvasWidth),
            static_cast<float>(mCanvasHeight),
            static_cast<float>(button->getX()),
            static_cast<float>(button->getY()),
            static_cast<float>(button->getWidth()),
            static_cast<float>(button->getHeight()),
            i,
            button->isPressed() ? 1 : 0,
            CONFIG_MODE
        };

        vkCmdPushConstants(mCommandBuffer, mButtonPipelineLayout,
            VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
            0, sizeof(ButtonPushConstants), &PUSH_CONSTANTS);

        vkCmdDraw(mCommandBuffer, 6, 1, 0, 0);
    }
}

/**
 * Draw the canvas and all storm items.
 */
bool
Canvas::drawCanvas() {
    // Init on first draw. Careful, it can fail.
    if (!mInitialized) {
        initCanvas();
        if (!mInitialized) {
            // Terminate.
            cout << TIMESTAMP << " : " << APP_NAME << " : Fatal, Vulkan "
                "failed initialization." << XCOLOR_NORMAL << endl;
            return false;
        }
    }

    // Update storm physics.
    updateStormPhysics();

    // Render frame, after wait for timeout value of 5 seconds.
    const unsigned long long FENCE_TIMEOUT_NS = 5'000'000'000ULL;
    const VkResult WAIT_FENCE_RESULT = vkWaitForFences(mDevice, 1,
        &mInFlightFence, VK_TRUE, FENCE_TIMEOUT_NS);
    if (WAIT_FENCE_RESULT == VK_TIMEOUT) {
        // Ignore.
        return true;
    }
    if (WAIT_FENCE_RESULT != VK_SUCCESS) {
        // Warn.
        cout << TIMESTAMP << " : " << APP_NAME << " : vkWaitForFences "
            "failed: " << WAIT_FENCE_RESULT << "." << endl;
        return true;
    }

    // Acquire a swapchain image, with a finite timeout.
    uint32_t imageIndex = 0;
    const VkResult ACQUIRE_RESULT = vkAcquireNextImageKHR(mDevice,
        mSwapchain, FENCE_TIMEOUT_NS, mImageAvailableSemaphore,
        VK_NULL_HANDLE, &imageIndex);
    if (ACQUIRE_RESULT == VK_TIMEOUT) {
        // Ignore.
        return true;
    }
    if (ACQUIRE_RESULT == VK_ERROR_SURFACE_LOST_KHR ||
        ACQUIRE_RESULT == VK_ERROR_OUT_OF_DATE_KHR) {
        // Terminate.
        cout << TIMESTAMP << " : " << APP_NAME << " : Fatal, Vulkan "
            "surface lost or swapchain needs recreation." << endl;
        return false;
    }
    if (ACQUIRE_RESULT != VK_SUCCESS &&
        ACQUIRE_RESULT != VK_SUBOPTIMAL_KHR) {
        // Warn.
        cout << TIMESTAMP << " : " << APP_NAME <<
            " : vkAcquireNextImageKHR failed: " << ACQUIRE_RESULT <<
            "." << endl;
        return true;
    }

    // Reset only after acquisition succeeds.
    const VkResult RESET_FENCE_RESULT = vkResetFences(mDevice, 1,
        &mInFlightFence);
    if (RESET_FENCE_RESULT != VK_SUCCESS) {
        // Warn.
        cout << TIMESTAMP << " : " << APP_NAME <<
            " : vkResetFences failed: " << RESET_FENCE_RESULT <<
            "." << endl;
        return true;
    }

    // After render frame.
    vkResetCommandBuffer(mCommandBuffer, 0);

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

    vkBeginCommandBuffer(mCommandBuffer, &beginInfo);

    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    barrier.srcAccessMask = 0;
    barrier.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    barrier.image = mSwapchainImages[imageIndex];
    barrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };

    vkCmdPipelineBarrier(mCommandBuffer,
        VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        0, 0, nullptr, 0, nullptr, 1, &barrier);

    // Define rendering attachment info & color attachment,
    // set background.
    VkRenderingAttachmentInfo colorAttachment{};
    colorAttachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    colorAttachment.imageView = mSwapchainImageViews[imageIndex];
    colorAttachment.imageLayout =
        VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;

    // Background Colors.
    const int VISIBLE_DESKTOP = mXHelper->getVisibleDesktop();
    const int PREFERRED_DESKTOP = mSettingsHelper->
        getIntSetting(SettingsHelper::PREFERRED_DESKTOP);
    const bool IS_DESKTOP_VISIBLE = (VISIBLE_DESKTOP == -1) ||
        (PREFERRED_DESKTOP == -1) ||
        (VISIBLE_DESKTOP == PREFERRED_DESKTOP);

    XRenderColor blendedBackgroundColor{};
    if (IS_DESKTOP_VISIBLE) {
        const XRenderColor BACKGROUND_COLOR = mSettingsHelper->
            getColorSetting(SettingsHelper::BACKGROUND_COLOR);
        const int BACKGROUND_OPACITY = mSettingsHelper->
            getIntSetting(SettingsHelper::BACKGROUND_OPACITY);
        blendedBackgroundColor = newRenderColor(
            BACKGROUND_COLOR.red, BACKGROUND_COLOR.green,
            BACKGROUND_COLOR.blue, BACKGROUND_OPACITY);
    }
    colorAttachment.clearValue.color = {
        static_cast<float>(blendedBackgroundColor.red) / 65535.0f,
        static_cast<float>(blendedBackgroundColor.green) / 65535.0f,
        static_cast<float>(blendedBackgroundColor.blue) / 65535.0f,
        static_cast<float>(blendedBackgroundColor.alpha) / 65535.0f
    };

    VkRenderingInfo renderingInfo{};
    renderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    renderingInfo.renderArea = {{0, 0}, {mCanvasWidth, mCanvasHeight}};
    renderingInfo.layerCount = 1;
    renderingInfo.colorAttachmentCount = 1;
    renderingInfo.pColorAttachments = &colorAttachment;

    vkCmdBeginRendering(mCommandBuffer, &renderingInfo);

    vkCmdBindPipeline(mCommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
        mGraphicsPipeline);

    // Draw storm items only on the preferred desktop.
    if (IS_DESKTOP_VISIBLE) {
        for (int i = 0; i < mStormItemCount; i++) {
            PushConstants constants{
                mFlakeX[i], mFlakeY[i],
                mFlakeRadiusX[i], mFlakeRadiusY[i],
                static_cast<float>(mFlakeColor[i].red) / 65535.0f,
                static_cast<float>(mFlakeColor[i].green) / 65535.0f,
                static_cast<float>(mFlakeColor[i].blue) / 65535.0f,
                static_cast<float>(mFlakeColor[i].alpha) / 65535.0f,
                mFlakeRotation[i],
                mFlakeVariation[i]
            };
            vkCmdPushConstants(mCommandBuffer, mPipelineLayout,
                VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(PushConstants),
                &constants);
            vkCmdDraw(mCommandBuffer, 4, 1, 0, 0);
        }
    }

    // Control Buttons.
    if (IS_DESKTOP_VISIBLE) {
        drawButtons();
    }

    // End rendering.
    vkCmdEndRendering(mCommandBuffer);

    barrier.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    barrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    barrier.dstAccessMask = 0;
    vkCmdPipelineBarrier(mCommandBuffer,
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0,
        nullptr, 0, nullptr, 1, &barrier);

    vkEndCommandBuffer(mCommandBuffer);

    VkSemaphore waitSemaphores[] = {mImageAvailableSemaphore};
    VkPipelineStageFlags waitStages[] = {
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT
    };
    VkSemaphore signalSemaphores[] = {mRenderFinishedSemaphore};

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = waitSemaphores;
    submitInfo.pWaitDstStageMask = waitStages;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &mCommandBuffer;
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = signalSemaphores;

    vkQueueSubmit(mGraphicsQueue, 1, &submitInfo, mInFlightFence);

    VkSwapchainKHR swapchains[] = {mSwapchain};

    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = signalSemaphores;
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = swapchains;
    presentInfo.pImageIndices = &imageIndex;

    vkQueuePresentKHR(mGraphicsQueue, &presentInfo);
    return true; // Success.
}

/**
 * Updates storm physics.
 */
void
Canvas::updateStormPhysics() {
    // Track app total frame time.
    // Assuming ~60 FPS (FRAME_TIME ≈ 0.0166s).
    mTotalAppTime += FRAME_TIME;

    // Update wind gust direction & duration.
    mUpdateWindDirAndDurTimer += FRAME_TIME;
    if (mUpdateWindDirAndDurTimer >= 0.1) {
        updateWindGustDirAndDur(mTotalAppTime);
        mUpdateWindDirAndDurTimer -= 0.1;
    }

    // Update wind gust strength.
    mUpdateWindVelocityTimer += FRAME_TIME;
    if (mUpdateWindVelocityTimer >= 1.0) {
        updateWindGustVelocity();
        mUpdateWindVelocityTimer -= 1.0;
    }

    // Physics Constants.
    const float GRAVITY = 1.2f;
    const float DRAG_MULTIPLIER = 4.0f;

    // Set target wind, smooth global wind transition to it.
    const float TGT_X_VEL = mWindVelocity * 0.000015f;
    mRollingWindXVelocity += (TGT_X_VEL -
        mRollingWindXVelocity) * 0.015f;

    // Particle Update Loop.
    for (int i = 0; i < mStormItemCount; i++) {
        updateStormItemPhysics(i);
    }
}

/**
 * Updates an individual storm item's physics.
 */
void
Canvas::updateStormItemPhysics(int index) {
    // Per-Flake Wind Variation. Mutate the global wind
    // slightly for this specific flake using its unique
    // mFlakeVariation so no two flakes experience the exact
    // same wind strength. Varies between 0.7x and 1.3x.
    float flakeWindMod = 0.7f + (mFlakeVariation[index] * 0.6f);
    float airVelX = (mRollingWindXVelocity *
        flakeWindMod) * 60.0f;

    float currentVelX = mSpeedX[index] * 60.0f;
    float currentVelY = mSpeedY[index] * 60.0f;

    // Relative velocity.
    float relVelX = airVelX - currentVelX;
    float relVelY = 0.0f - currentVelY;

    // Aerodynamic drag scaled by each wind sens & mass.
    const float DRAG_MULTIPLIER = 4.0f;
    float dragCoeff = mWindSensitivity[index] * DRAG_MULTIPLIER;
    float dragForceX = dragCoeff * relVelX;
    float dragForceY = dragCoeff * relVelY;

    // Gravity.
    const float GRAVITY = 1.2f;
    float gravForceY = mFlakeMass[index] * GRAVITY;

    // Acceleration = Force / Mass.
    float accelX = dragForceX / mFlakeMass[index];
    float accelY = (gravForceY + dragForceY) / mFlakeMass[index];

    // Integrate velocity.
    const float FRAME_TIME_FLOAT =
        static_cast<float>(FRAME_TIME);
    currentVelX += accelX * FRAME_TIME_FLOAT;
    currentVelY += accelY * FRAME_TIME_FLOAT;

    // Damping when air is calm.
    if (abs(airVelX) < 0.1f) {
        currentVelX *= 0.92f;
    }

    // Independent Micro-Turbulence. Give each flake
    // its own jitter tied to its rotation.
    const float NOISE_X = (static_cast<float>(rand()) /
        RAND_MAX - 0.5f) * 0.4f;
    const float NOISE_Y = (static_cast<float>(rand()) /
        RAND_MAX - 0.5f) * 0.4f;

    currentVelX += NOISE_X * (2.0f / mFlakeMass[index]) *
        FRAME_TIME_FLOAT;
    currentVelY += (mInitialSpeedY[index] * 60.0f +
        NOISE_Y) * 0.2f * FRAME_TIME_FLOAT;

    // Convert back to per-frame step increments.
    mSpeedX[index] = currentVelX * FRAME_TIME_FLOAT;
    mSpeedY[index] = currentVelY * FRAME_TIME_FLOAT;

    // Apply Positions & Rotation.
    mFlakeX[index] += mSpeedX[index];
    mFlakeY[index] += mSpeedY[index];

    // Rotation driven by horizontal acceleration
    // & speed differential.
    mFlakeRotation[index] += mSpinSpeed[index] +
        (mSpeedX[index] * 3.0f * mFlakeVariation[index]);

    // Respawn & Edge Wrapping.
    if (mFlakeY[index] - mFlakeRadiusY[index] >= 1.0f) {
        updateStormItem(index, false);
    }

    // Horizontal Screen Wrap.
    if (mFlakeX[index] + mFlakeRadiusX[index] <= -1.0f) {
        mFlakeX[index] = 1.0f + mFlakeRadiusX[index];
    } else if (mFlakeX[index] - mFlakeRadiusX[index] >= 1.0f) {
        mFlakeX[index] = -1.0f - mFlakeRadiusX[index];
    }
}

/**
 * Routinely updates wind gust state (on / off), &
 * direction & duration.
 */
void
Canvas::updateWindGustDirAndDur(double currentTimeSeconds) {
    // Guard ELAPSED_TIME calculation.
    if (!mPrevWindTimeInited) {
        mPrevWindTimeInited = true;
        mPrevWindTime = currentTimeSeconds;
        if (mAboutDialog) {
            mWindStatus = "Initialized";
            mAboutDialog->setWindStatus(mWindStatus, mWindVelocity);
        }
        return;
    }

    // Maintain wind for its duration.
    const double ELAPSED_TIME = currentTimeSeconds -
        mPrevWindTime;
    if (ELAPSED_TIME < mWindDuration) {
        return;
    }

    // After that, there's a 35% chance to start a new gust.
    if ((static_cast<double>(rand()) / RAND_MAX) > 0.65) {
        mWindBlowing = true;
        mWindDirection = rand() % 2 ? 1 : -1;
        const int WIND_BURST_LENGTH = mSettingsHelper->getIntSetting(
            SettingsHelper::WIND_BURST_LENGTH);
        mWindDuration = WIND_BURST_LENGTH;
    } else {
        // Else, ambient wind continues to decay.
        mWindBlowing = false;
        const int WIND_LENGTH = mSettingsHelper->getIntSetting(
            SettingsHelper::WIND_LENGTH);
        mWindDuration = WIND_LENGTH;
    }

    // Randomize duration between 1x and 2x duration, &
    // Start timing the new wind state.
    mWindDuration += mWindDuration * (static_cast<double>
        (rand()) / RAND_MAX);
    mPrevWindTime = currentTimeSeconds;
}

/**
 * Routinely updates wind gust velocity.
 */
void
Canvas::updateWindGustVelocity() {
    // Grab speed before gust update.
    const float START_WIND_SPEED = std::abs(mWindVelocity);

    // Sustained directional gust.
    if (mWindBlowing) {
        mWindVelocity = mWhirlVelocity * 0.6f * mWindDirection;
    } else {
        const float RESULT = (static_cast<float>
            (rand()) / RAND_MAX) * mWhirlVelocity;
        mWindVelocity += RESULT - (mWhirlVelocity / 2.0f);
        // Dampen strongly, Pull wind toward 0 so it dies down.
        mWindVelocity *= 0.75f;
        // Kill it when close to 0, allowing dead calms.
        if (mWindVelocity > -5.0f && mWindVelocity < 5.0f) {
            mWindVelocity = 0.0f;
        }
    }

    // Clamp wind velocity for both gust and ambient wind.
    mWindVelocity = clampToRange(-MAX_WIND_VELOCITY,
        mWindVelocity, MAX_WIND_VELOCITY);

    // Update AboutConfig wind velocity & status.
    if (mAboutDialog) {
        if (mWindBlowing) {
            mWindStatus = "Blowing more";
            mAboutDialog->setWindStatus(mWindStatus, mWindVelocity);
            return;
        }
        const float END_WIND_SPEED = std::abs(mWindVelocity);
        if (END_WIND_SPEED == 0.0f) {
            mWindStatus = "Calm";
            mAboutDialog->setWindStatus(mWindStatus, mWindVelocity);
            return;
        }
        if (END_WIND_SPEED < START_WIND_SPEED) {
            mWindStatus = "Calming";
            mAboutDialog->setWindStatus(mWindStatus, mWindVelocity);
            return;
        }
        mWindStatus = "Blowing";
        mAboutDialog->setWindStatus(mWindStatus, mWindVelocity);
    }
}

/**
 * Create method for Vulkan button pipeline.
 */
bool
Canvas::createButtonPipeline() {

    // Pipeline Layout.
    VkPushConstantRange pushConstantRange{};
    pushConstantRange.stageFlags =
        VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    pushConstantRange.offset = 0;
    pushConstantRange.size = sizeof(ButtonPushConstants);

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType =
        VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.pushConstantRangeCount = 1;
    pipelineLayoutInfo.pPushConstantRanges = &pushConstantRange;

    if (vkCreatePipelineLayout(mDevice, &pipelineLayoutInfo, nullptr,
        &mButtonPipelineLayout) != VK_SUCCESS) {
        cout << "Failed to create button pipeline layout." << endl;
        return false;
    }

    // Shader Modules.
    mButtonVertShaderModule = getShaderModule(
        getShaderFile("buttons.vert.spv"));

    mButtonFragShaderModule = getShaderModule(
        getShaderFile("buttons.frag.spv"));

    if (mButtonVertShaderModule == VK_NULL_HANDLE ||
        mButtonFragShaderModule == VK_NULL_HANDLE) {
        cout << "Failed to create button shader modules." << endl;
        return false;
    }

    // Shader Stages.
    VkPipelineShaderStageCreateInfo shaderStages[2]{};

    shaderStages[0].sType =
        VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    shaderStages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    shaderStages[0].module = mButtonVertShaderModule;
    shaderStages[0].pName = "main";

    shaderStages[1].sType =
        VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    shaderStages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    shaderStages[1].module = mButtonFragShaderModule;
    shaderStages[1].pName = "main";

    // Vertex Input.
    VkPipelineVertexInputStateCreateInfo vertexInput{};
    vertexInput.sType =
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    // Input Assembly.
    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType =
        VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    // Viewport.
    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType =
        VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.scissorCount = 1;

    // Dynamic State.
    VkDynamicState dynamicStates[] = {
        VK_DYNAMIC_STATE_VIEWPORT,
        VK_DYNAMIC_STATE_SCISSOR
    };

    VkPipelineDynamicStateCreateInfo dynamicState{};
    dynamicState.sType =
        VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount = 2;
    dynamicState.pDynamicStates = dynamicStates;

    // Rasterization.
    VkPipelineRasterizationStateCreateInfo rasterizer{};
    rasterizer.sType =
        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.cullMode = VK_CULL_MODE_NONE;
    rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rasterizer.lineWidth = 1.0f;

    // Multisampling.
    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType =
        VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    // Color Blending.
    VkPipelineColorBlendAttachmentState colorBlendAttachment{};
    colorBlendAttachment.blendEnable = true;
    colorBlendAttachment.srcColorBlendFactor =
        VK_BLEND_FACTOR_SRC_ALPHA;
    colorBlendAttachment.dstColorBlendFactor =
        VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
    colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    colorBlendAttachment.dstAlphaBlendFactor =
        VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
    colorBlendAttachment.colorWriteMask =
        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

    VkPipelineColorBlendStateCreateInfo colorBlending{};
    colorBlending.sType =
        VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colorBlending.attachmentCount = 1;
    colorBlending.pAttachments = &colorBlendAttachment;

    // Dynamic Rendering.
    VkPipelineRenderingCreateInfo pipelineRendering{};
    pipelineRendering.sType =
        VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    pipelineRendering.colorAttachmentCount = 1;
    VkFormat colorFormat = VK_FORMAT_B8G8R8A8_UNORM;
    pipelineRendering.pColorAttachmentFormats = &colorFormat;

    // Graphics Pipeline.
    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType =
        VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.pNext = &pipelineRendering;
    pipelineInfo.stageCount = 2;
    pipelineInfo.pStages = shaderStages;
    pipelineInfo.pVertexInputState = &vertexInput;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisampling;
    pipelineInfo.pColorBlendState = &colorBlending;
    pipelineInfo.pDynamicState = &dynamicState;
    pipelineInfo.layout = mButtonPipelineLayout;

    if (vkCreateGraphicsPipelines(mDevice, VK_NULL_HANDLE, 1,
        &pipelineInfo, nullptr, &mButtonPipeline) != VK_SUCCESS) {
        cout << "Failed to create button graphics pipeline." << endl;
        return false;
    }

    return true;
}

/**
 * Provides a binary shader from app resources folder.
 */
vector<char>
Canvas::getShaderFile(const string& filename) {
    const string FILEPATH = string(SHADER_DIR) + filename;
    ifstream file(FILEPATH, ios::ate | ios::binary);
    if (!file.is_open()) {
        throw runtime_error("failed to open shader file: " + FILEPATH);
    }

    const size_t FILE_SIZE = static_cast<size_t>(file.tellg());
    vector<char> buffer(FILE_SIZE);

    file.seekg(0);
    file.read(buffer.data(), FILE_SIZE);
    file.close();

    return buffer;
}

/**
 * Instantiates a ShaderModule from a binary shader.
 */
VkShaderModule
Canvas::getShaderModule(const vector<char>& code) {
    VkShaderModuleCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = code.size();
    createInfo.pCode = reinterpret_cast<const uint32_t*>(code.data());

    VkShaderModule shaderModule;
    if (vkCreateShaderModule(mDevice, &createInfo, nullptr,
        &shaderModule) != VK_SUCCESS) {
        throw runtime_error("failed to create shader module!");
    }

    return shaderModule;
}
