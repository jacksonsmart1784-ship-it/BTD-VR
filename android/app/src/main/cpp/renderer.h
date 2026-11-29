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
 bool InitEgl(); bool InitOpenXr(); bool CreateSwapchains(); bool CreateGeometry(); void DrawEye(uint32_t eye,const XrView& view); void Shutdown();
 android_app* app_{}; XrInstance instance_{XR_NULL_HANDLE}; XrSession session_{XR_NULL_HANDLE}; XrSpace appSpace_{XR_NULL_HANDLE};
 XrSessionState sessionState_{XR_SESSION_STATE_UNKNOWN}; bool sessionRunning_{};
 EGLDisplay display_{EGL_NO_DISPLAY}; EGLConfig config_{}; EGLContext context_{};
 XrSystemId systemId_{XR_NULL_SYSTEM_ID}; std::vector<XrViewConfigurationView> configViews_;
 std::vector<XrSwapchain> swapchains_; std::vector<std::vector<XrSwapchainImageOpenGLESKHR>> swapchainImages_; std::vector<XrView> views_;
 GLuint framebuffer_{}; GLuint program_{}; GLint mvpLocation_{-1}; GLint colorLocation_{-1};
 GLuint cubeVao_{}, cubeVbo_{}, cubeEbo_{};
 GLuint sphereVao_{}, sphereVbo_{}, sphereEbo_{};
 GLuint cylinderVao_{}, cylinderVbo_{}, cylinderEbo_{};
 GLuint textVao_{}, textVbo_{};
 GLsizei sphereIndexCount_{}, cylinderIndexCount_{};
 float visualTime_{};
};