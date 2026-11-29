#include "renderer.h"
#include <android/log.h>
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR,"BTD-VR",__VA_ARGS__)
static void onAppCmd(android_app* app, int32_t cmd) {
    LOGE("Android lifecycle cmd=%d", cmd);
    (void)app;
}
extern "C" void android_main(android_app* app) {
    app_dummy();
    LOGE("android_main entered");
    app->onAppCmd=onAppCmd;
    BtdVrRenderer renderer(app);
    bool quit=false;
    // Initialize OpenXR on the NativeActivity thread, as in the first working XR build.
    // OpenXR's Android loader and EGL context must stay on this thread.
    while (!quit && !app->destroyRequested) {
        int fd=0,events=0; void* data=nullptr;
        int ident=ALooper_pollOnce(0,&fd,&events,&data);
        if(ident>=0 && data)
            reinterpret_cast<android_poll_source*>(data)->process(app,reinterpret_cast<android_poll_source*>(data));
        else break;
    }
    LOGE("renderer initialize begin");
    if (!renderer.Initialize()) {
        LOGE("Renderer initialization failed; returning cleanly.");
        return;
    }
    LOGE("renderer initialize complete");
    while(!quit) {
        int fd=0,events=0; void* data=nullptr;
        int ident=ALooper_pollOnce(renderer.IsRunning()?0:50,&fd,&events,&data);
        if(ident>=0 && data)
            reinterpret_cast<android_poll_source*>(data)->process(app,reinterpret_cast<android_poll_source*>(data));
        // Drain queued lifecycle events before issuing another OpenXR frame.
        while(ident>=0 && !app->destroyRequested) {
            ident=ALooper_pollOnce(0,&fd,&events,&data);
            if(ident>=0 && data)
                reinterpret_cast<android_poll_source*>(data)->process(app,reinterpret_cast<android_poll_source*>(data));
            else break;
        }
        if(app->destroyRequested) quit=true;
        renderer.PollEvents(&quit);
        if(!quit && renderer.IsRunning()) renderer.RenderFrame();
    }
    LOGE("android_main exit");
}
