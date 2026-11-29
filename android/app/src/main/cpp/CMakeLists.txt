cmake_minimum_required(VERSION 3.22.1)
project(btdvr LANGUAGES C CXX)

add_library(android_native_app_glue STATIC
    ${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c
)
target_include_directories(android_native_app_glue PUBLIC
    ${ANDROID_NDK}/sources/android/native_app_glue
)

# The Khronos Android AAR exports the OpenXR CMake package as "OpenXR"
# and the imported loader target as OpenXR::openxr_loader.
find_package(OpenXR REQUIRED CONFIG)

add_library(btdvr SHARED main.cpp renderer.cpp)
target_compile_features(btdvr PRIVATE cxx_std_17)
target_compile_definitions(btdvr PRIVATE
    XR_USE_PLATFORM_ANDROID
    XR_USE_GRAPHICS_API_OPENGL_ES
    XR_EXTENSION_PROTOTYPES
)
target_link_libraries(btdvr
    android_native_app_glue
    OpenXR::openxr_loader
    android
    log
    EGL
    GLESv3
)
