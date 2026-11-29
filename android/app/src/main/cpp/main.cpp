#include "renderer.h"
#include <android/log.h>
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR,"BTD-VR",__VA_ARGS__)
extern "C" void android_main(android_app* app) {
    app_dummy();
    BtdVrRenderer renderer(app);
    if (!renderer.Initialize()) { LOGE("OpenXR startup failed; check Quest runtime and device logs."); return; }
    bool quit=false;
    while (!quit) {
        int fd=0, events=0; void* data=nullptr;
        const int timeout=renderer.IsRunning()?0:100;
        const int ident=ALooper_pollOnce(timeout,&fd,&events,&data);
        if (ident>=0 && data) reinterpret_cast<android_poll_source*>(data)->process(app,reinterpret_cast<android_poll_source*>(data));
        if (app->destroyRequested) quit=true;
        renderer.PollEvents(&quit);
        if (!quit) renderer.RenderFrame();
    }
}