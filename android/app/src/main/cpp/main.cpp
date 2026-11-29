#include "renderer.h"
#include <android/log.h>
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR,"BTD-VR",__VA_ARGS__)
static void onAppCmd(android_app* app, int32_t cmd) { LOGE("Android lifecycle cmd=%d", cmd); (void)app; }
extern "C" void android_main(android_app* app) {
    app_dummy(); LOGE("android_main entered"); app->onAppCmd=onAppCmd;
    for (int i=0;i<20 && !app->destroyRequested;++i) {
        int fd=0,events=0; void* data=nullptr;
        int ident=ALooper_pollOnce(0,&fd,&events,&data);
        if (ident>=0 && data) reinterpret_cast<android_poll_source*>(data)->process(app,reinterpret_cast<android_poll_source*>(data));
        else break;
    }
    LOGE("renderer initialize begin");
    BtdVrRenderer renderer(app);
    if (!renderer.Initialize()) { LOGE("Renderer initialization failed; returning cleanly."); return; }
    LOGE("renderer initialize complete");
    bool quit=false;
    while(!quit) {
        int fd=0,events=0; void* data=nullptr;
        int ident=ALooper_pollOnce(renderer.IsRunning()?0:50,&fd,&events,&data);
        if(ident>=0 && data) reinterpret_cast<android_poll_source*>(data)->process(app,reinterpret_cast<android_poll_source*>(data));
        if(app->destroyRequested) quit=true;
        renderer.PollEvents(&quit);
        if(!quit) renderer.RenderFrame();
    }
    LOGE("android_main exit");
}