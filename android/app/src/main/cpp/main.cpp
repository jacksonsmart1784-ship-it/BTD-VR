#include "renderer.h"
#include <android/log.h>
#include <atomic>
#include <chrono>
#include <thread>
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
    std::atomic<bool> workerDone{false};
    std::thread xrWorker([&] {
        LOGE("XR worker: renderer initialization begins");
        if (!renderer.Initialize()) {
            LOGE("XR worker: renderer initialization failed");
            workerDone.store(true);
            return;
        }
        LOGE("XR worker: renderer initialized");
        bool quit=false;
        while(!quit && !app->destroyRequested) {
            renderer.PollEvents(&quit);
            if(!quit && renderer.IsRunning()) renderer.RenderFrame();
            else std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        LOGE("XR worker: exiting");
        workerDone.store(true);
    });
    // Main NativeActivity thread stays responsive to Android lifecycle and input events.
    while(!app->destroyRequested && !workerDone.load()) {
        int fd=0,events=0; void* data=nullptr;
        int ident=ALooper_pollOnce(50,&fd,&events,&data);
        if(ident>=0 && data)
            reinterpret_cast<android_poll_source*>(data)->process(app,reinterpret_cast<android_poll_source*>(data));
    }
    if(app->destroyRequested) LOGE("Activity destroy requested");
    if(xrWorker.joinable()) xrWorker.join();
    LOGE("android_main exit");
}
