#pragma once
#include <android_native_app_glue.h>
#include <EGL/egl.h>
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <GLES3/gl3.h>
#include <vector>
class BtdVrRenderer {
public:
 explicit BtdVrRenderer(android_app* app);
 ~BtdVrRenderer();
 bool Initialize();
 void PollEvents(bool* quit);
 void RenderFrame();
 bool IsRunning() const { return sessionRunning_; }
private:
 bool InitEgl(); bool InitOpenXr(); bool CreateSwapchains(); void DrawEye(uint32_t eye,const XrView& view); void Shutdown();
 android_app* app_{}; XrInstance instance_{XR_NULL_HANDLE}; XrSession session_{XR_NULL_HANDLE}; XrSpace appSpace_{XR_NULL_HANDLE};
 XrSessionState sessionState_{XR_SESSION_STATE_UNKNOWN}; bool sessionRunning_{};
 EGLDisplay display_{EGL_NO_DISPLAY}; EGLConfig config_{}; EGLContext context_{};
 XrSystemId systemId_{XR_NULL_SYSTEM_ID}; std::vector<XrViewConfigurationView> configViews_;
 std::vector<XrSwapchain> swapchains_; std::vector<std::vector<XrSwapchainImageOpenGLESKHR>> swapchainImages_; std::vector<XrView> views_;
 XrActionSet actionSet_{XR_NULL_HANDLE}; XrAction turnAction_{XR_NULL_HANDLE}; XrAction selectAction_{XR_NULL_HANDLE}; XrPath leftHand_{XR_NULL_PATH}; XrPath rightHand_{XR_NULL_PATH}; float snapYaw_{}; bool stickReady_{true}; bool triggerWasDown_{}; int menuPage_{}; int menuChoice_{}; int cash_{650}; int lives_{20}; int wave_{}; int towerCount_{}; int balloonCount_{}; bool waveActive_{}; float towerX_[8]={-2.2f,-1.3f,-.4f,.5f,1.4f,2.3f,-1.8f,1.8f}; float towerZ_[8]={-5.1f,-3.7f,-5.2f,-3.6f,-5.1f,-3.6f,-2.6f,-2.6f}; float balloonProgress_[32]{};
 GLuint framebuffer_{}; GLuint program_{}; GLint mvpLocation_{-1}; GLint colorLocation_{-1};
};