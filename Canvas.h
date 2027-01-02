#pragma once

// Standard C libraries.
#include <array>
#include <cmath>
#include <cstdlib>
#include <stdexcept>
using namespace std;

// x11 libraries.
#include <X11/Xlib.h>

// Vulkan libraries.
#define VK_USE_PLATFORM_XLIB_KHR
#include <vulkan/vulkan.h>

class Button;
class PinButton;
class QuitButton;
class ConfigButton;
class MoveButton;
class SizeButton;

// Push constant layout.
struct alignas(16) PushConstants {
    float positionX, positionY; // offset  0 -> vec2
    float scaleX, scaleY; // offset  8 -> vec2
    float colorR, colorG, colorB, colorA; // offset 16 -> vec4
    float rotation; // offset 32 -> float
    float variation; // offset 36 -> float
};

/**
 *
 */
class Canvas {

    public:

        /**
         * Button PushConstants.
         */
        struct OverlayPushConstants {
            float canvasWidth;
            float canvasHeight;
            float buttonX;
            float buttonY;
            float buttonWidth;
            float buttonHeight;
            int buttonType;
            int buttonPressed;
            int configMode;
        };

        /**
         * Canvas constructor.
         */
        Canvas(Window window);

        /**
         * Canvas destructor.
         */
        ~Canvas();

        /**
         * Init method for Vulkan graphics tools.
         */
        bool initCanvas();

        /**
         * Uninit method for Vulkan graphics tools.
         */
        void uninitCanvas();

        /**
         * Draw the canvas and all storm items.
         */
        bool drawCanvas();

        /**
         * Return number of control buttons.
         */
        int getButtonCount() const;

        /**
         * Return a control button.
         */
        Button* getButton(const int index) const;

    private:

        /**
         * This method defines the Control buttons.
         */
        void createAllWindowButtons();

    public:

        /**
         * This method updates the defined Control buttons.
         */
        void updateAllWindowButtons();

        /**
         * Setter for resizing Rubberband size.
         */
        void setResizeRubberband(QRect rect);

    private:

        /**
         * Init Storm Items array.
         */
        void initStormItems();

        /**
         * Update each storm items position, etc during the storm.
         */
        void updateStormItem(int index, bool randomY = false);

        /**
         *  Uninit Storm Items.
         */
        void uninitStormItems();

        /**
         * Updates storm physics.
         */
        void updateStormPhysics();

        /**
         * Updates an individual storm item's physics.
         */
        void updateStormItemPhysics(int index);

        /**
         * Routinely updates wind gust state (on / off), &
         * direction & duration.
         */
        void updateWindGustDirAndDur(double currentTimeSeconds);

        /**
          * Routinely starts a new wind gust strength.
         */
        void updateWindGustVelocity();

        /**
         * Create method for Vulkan button pipeline.
         */
        bool createOverlayPipeline();

        /**
         * Draw the Canvas buttons.
         */
        void drawOverlays();

        /**
         * Draw rubberband outline while resizing the window.
         */
        void drawRubberband();

        /**
         * Create method for Vulkan swapchain.
         */
        bool createSwapchain();

        /**
         * Destroy method for Vulkan swapchain.
         */
        void destroySwapchain();

        /**
         * Recreate method for Vulkan swapchain.
         */
        bool recreateSwapchain();

        /**
         * Provides a binary shader from app resources folder.
         */
        vector<char> getShaderFile(const string& filename);

        /**
         * Instantiates a ShaderModule from a binary shader.
         */
        VkShaderModule getShaderModule(const vector<char>& code);

        /**
         * Members.
         */
        Window mWindow{};

        // Storm canvas.
        bool mInitialized{false};

        unsigned mCanvasWidth = -1;
        unsigned mCanvasHeight = -1;

        array<XRenderColor, 4> mFlakeColors;

        int mStormItemCount = -1;

        // Assuming ~60 FPS (FRAME_TIME ≈ 0.0166s).
        // Emulate STARTNEW_WIND_THREAD_TIME (every 1.0s).
        const double FRAME_TIME = 1.0 / 60.0;
        double mTotalAppTime = 0.0;

        // Wind.
        bool mWindBlowing = false;

        int mWindDirection = 0;
        double mWindDuration = 0.0;

        const float MAX_WIND_VELOCITY = 500.0f;
        const float WHIRL_VELOCITY_FACTOR = 1.5f;
        double mWhirlVelocity = 0.0;

        QString mWindStatus;
        float mWindVelocity = 0.0f;

        double mUpdateWindVelocityTimer = 0.0;
        double mUpdateWindDirAndDurTimer = 0.0;

        double mPrevWindTime = 0.0;
        bool mPrevWindTimeInited = false;
        float mRollingWindXVelocity = 0.0f;

        /**
         * Storm canvas item vectors.
         */
        vector<float> mFlakeVariation;
        vector<XRenderColor> mFlakeColor;
        vector<float> mFlakeRotation;
        vector<float> mSpinSpeed;
        vector<float> mFlakeMass;
        vector<float> mWindSensitivity;
        vector<float> mFlakeX;
        vector<float> mFlakeY;
        vector<float> mFlakeRadiusX;
        vector<float> mFlakeRadiusY;
        vector<float> mSpeedX;
        vector<float> mSpeedY;
        vector<float> mInitialSpeedY;

        // Control Buttons.
        vector<Button*> mButtons;

        PinButton* mPinButton = nullptr;
        QuitButton* mQuitButton = nullptr;
        ConfigButton* mConfigButton = nullptr;
        MoveButton* mMoveButton = nullptr;
        SizeButton* mSizeButton = nullptr;

        // Rubberband overlay.
        QRect mResizeRubberband;
        bool mShowResizeRubberband = false;

        // Overlay rendering.
        VkPipelineLayout mOverlayPipelineLayout{VK_NULL_HANDLE};
        VkPipeline mOverlayPipeline{VK_NULL_HANDLE};

        VkShaderModule mOverlayVertShaderModule{VK_NULL_HANDLE};
        VkShaderModule mOverlayFragShaderModule{VK_NULL_HANDLE};

        // Vulkan Canvas Core Objects.
        VkInstance       mInstance{VK_NULL_HANDLE};
        VkSurfaceKHR     mSurface{VK_NULL_HANDLE};
        VkPhysicalDevice mPhysicalDevice{VK_NULL_HANDLE};
        VkDevice         mDevice{VK_NULL_HANDLE};
        VkQueue          mGraphicsQueue{VK_NULL_HANDLE};
        int              mGraphicsQueueFamilyIndex{-1};

        // Vulkan Canvas Swapchain & Pipeline.
        VkSwapchainKHR      mSwapchain{VK_NULL_HANDLE};
        vector<VkImage>     mSwapchainImages;
        vector<VkImageView> mSwapchainImageViews;
        VkPipelineLayout    mPipelineLayout{VK_NULL_HANDLE};
        VkPipeline          mGraphicsPipeline{VK_NULL_HANDLE};
        VkShaderModule      mVertShaderModule{VK_NULL_HANDLE};
        VkShaderModule      mFragShaderModule{VK_NULL_HANDLE};

        // Vulkan Canvas Command Buffers & Sync.
        VkCommandPool   mCommandPool{VK_NULL_HANDLE};
        VkCommandBuffer mCommandBuffer{VK_NULL_HANDLE};
        VkSemaphore     mImageAvailableSemaphore{VK_NULL_HANDLE};
        VkSemaphore     mRenderFinishedSemaphore{VK_NULL_HANDLE};
        VkFence         mInFlightFence{VK_NULL_HANDLE};

};
