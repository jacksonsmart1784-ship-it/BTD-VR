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
 bool InitEgl(); bool InitOpenXr(); bool InitInput(); bool CreateSwapchains(); bool CreateGeometry(); void UpdateInput(XrTime predictedTime); void StartGame(); void StartWave(); void PlaceMonkey(float x,float z); int WristButtonAt(const XrPosef& aimPose) const; void UpdateGame(float dt); int MenuButtonAt(const XrPosef& aimPose) const; void ActivateMenuButton(int button); void DrawEye(uint32_t eye,const XrView& view); void Shutdown();
 android_app* app_{}; XrInstance instance_{XR_NULL_HANDLE}; XrSession session_{XR_NULL_HANDLE}; XrSpace appSpace_{XR_NULL_HANDLE};
 XrSessionState sessionState_{XR_SESSION_STATE_UNKNOWN}; bool sessionRunning_{};
 XrActionSet actionSet_{XR_NULL_HANDLE}; XrAction aimPoseAction_{XR_NULL_HANDLE}; XrAction gripPoseAction_{XR_NULL_HANDLE}; XrAction triggerAction_{XR_NULL_HANDLE};
 XrPath handPaths_[2]{}; XrSpace handAimSpaces_[2]{XR_NULL_HANDLE,XR_NULL_HANDLE}; XrSpace handGripSpaces_[2]{XR_NULL_HANDLE,XR_NULL_HANDLE}; bool triggerWasDown_[2]{};
 XrPosef handAimPoses_[2]{}; bool handAimActive_[2]{}; XrPosef handGripPoses_[2]{}; bool handGripActive_[2]{};
 enum class MenuPage : uint8_t { Main, MapSelect, Settings, Playing };
 MenuPage menuPage_{MenuPage::Main}; int hoveredButton_{-1}; int selectedMap_{}; bool balloonMotion_{true}; bool balloonSlow_{};
 struct Bloon { float progress{}; int hp{1}; int color{}; float speed{0.035f}; };
 struct Dart { float x{},y{},z{},tx{},ty{},tz{},remaining{}; };
 struct Monkey { float x{},z{},cool{}; }; std::vector<Monkey> monkeys_; std::vector<Bloon> bloons_; std::vector<Dart> darts_;
 uint32_t wave_{}; int lives_{20}; int cash_{650}; int waveSpawned_{}; int waveTotal_{};
 float waveSpawnTimer_{}; float betweenWavesTimer_{}; bool waveRunning_{}; bool placingMonkey_{}; bool gameOver_{}; int hoveredWristButton_{-1}; XrTime lastFrameTime_{};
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