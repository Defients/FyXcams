cmake_minimum_required(VERSION 3.24)

project(FyXcams VERSION 1.2.1 LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "FyXcams v1 is Windows-only")
endif()

if(NOT MSVC)
    message(FATAL_ERROR "FyXcams requires MSVC because it uses Windows SDK COM/C++-WinRT headers")
endif()
enable_language(RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

function(fyxcam_configure_target target)
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_compile_definitions(${target} PRIVATE
        UNICODE
        _UNICODE
        # Keep C++/WinRT source paths out of portable payloads.
        WINRT_NO_SOURCE_LOCATION
        WIN32_LEAN_AND_MEAN
        NOMINMAX
        _WIN32_WINNT=0x0A00
        WINVER=0x0A00
    )
    target_compile_options(${target} PRIVATE
        "$<$<COMPILE_LANGUAGE:CXX>:/W4;/permissive-;/utf-8;/EHsc;/Zc:__cplusplus>"
    )
endfunction()

add_library(fyxcam_common STATIC
    src/common/src/adaptive_quality.cpp
    src/common/src/config.cpp
    src/common/src/instance.cpp
    src/common/src/logging.cpp
    src/common/src/nv12_conversion.cpp
    src/common/src/paths.cpp
    src/common/src/window_binding.cpp
)
fyxcam_configure_target(fyxcam_common)
target_include_directories(fyxcam_common PUBLIC src/common/include)
target_link_libraries(fyxcam_common PUBLIC shell32 ole32 advapi32)

add_library(fyxcam_transport STATIC
    src/transport/src/frame_transport.cpp
)
fyxcam_configure_target(fyxcam_transport)
target_include_directories(fyxcam_transport PUBLIC src/transport/include)
target_link_libraries(fyxcam_transport PUBLIC fyxcam_common)

add_library(fyxcam_capture STATIC
    src/capture/src/capture_session.cpp
    src/capture/src/webcam_session.cpp
)
fyxcam_configure_target(fyxcam_capture)
target_include_directories(fyxcam_capture PUBLIC src/capture/include)
target_link_libraries(fyxcam_capture PUBLIC fyxcam_common fyxcam_transport)
target_link_libraries(fyxcam_capture PRIVATE d3d11 dxgi coremessaging windowsapp mf mfplat mfreadwrite mfuuid)

add_library(fyxcam_camera STATIC
    src/camera/src/virtual_camera.cpp
)
fyxcam_configure_target(fyxcam_camera)
target_include_directories(fyxcam_camera PUBLIC src/camera/include)
target_link_libraries(fyxcam_camera PUBLIC fyxcam_common fyxcam_transport)
target_link_libraries(fyxcam_camera PRIVATE mfplat mfuuid mfsensorgroup)

add_executable(FyXcams.Controller WIN32
    src/controller/src/main.cpp
    src/controller/src/source_picker.cpp
    src/controller/resources/controller.rc
)
# One canonical metallic wordmark: the portable EXE embeds the website PNG.
set_source_files_properties(src/controller/resources/controller.rc PROPERTIES
    OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/controller/resources/fyx-optical.ico;${CMAKE_CURRENT_SOURCE_DIR}/website/assets/fyxcams-wordmark-metallic.png")
target_include_directories(FyXcams.Controller PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/website/assets")
fyxcam_configure_target(FyXcams.Controller)
target_compile_definitions(FyXcams.Controller PRIVATE FYXCAMS_VERSION=L"${PROJECT_VERSION}")
target_link_libraries(FyXcams.Controller PRIVATE fyxcam_common fyxcam_transport fyxcam_capture fyxcam_camera comctl32 dwmapi uxtheme)
set_target_properties(FyXcams.Controller PROPERTIES OUTPUT_NAME "FyXcams.Controller")

add_executable(FyXcams.Capture
    src/capture/src/main.cpp
    src/capture/src/source_test.cpp
)
fyxcam_configure_target(FyXcams.Capture)
target_link_libraries(FyXcams.Capture PRIVATE fyxcam_common fyxcam_transport fyxcam_capture fyxcam_camera)
set_target_properties(FyXcams.Capture PROPERTIES OUTPUT_NAME "FyXcams.Capture")

add_library(FyXcams.MFSource SHARED
    src/camera/mfsource/src/dllmain.cpp
    src/camera/mfsource/src/FyxCams.MFSource.def
)
fyxcam_configure_target(FyXcams.MFSource)
target_include_directories(FyXcams.MFSource PRIVATE src/camera/include)
target_link_libraries(FyXcams.MFSource PRIVATE fyxcam_common fyxcam_transport mfplat mfuuid mfsensorgroup ksuser)
set_target_properties(FyXcams.MFSource PROPERTIES OUTPUT_NAME "FyXcams.MFSource")

add_executable(FyXcams.Install
    src/installer/src/main.cpp
)
fyxcam_configure_target(FyXcams.Install)
target_link_libraries(FyXcams.Install PRIVATE fyxcam_common)
set_target_properties(FyXcams.Install PROPERTIES OUTPUT_NAME "FyXcams.Install")

add_executable(FyXcams.CommonTests
    tests/common_tests.cpp
)
fyxcam_configure_target(FyXcams.CommonTests)
target_link_libraries(FyXcams.CommonTests PRIVATE fyxcam_common fyxcam_transport)
set_target_properties(FyXcams.CommonTests PROPERTIES OUTPUT_NAME "FyXcams.CommonTests")

enable_testing()
add_test(NAME shortcut_unicode COMMAND ${CMAKE_COMMAND} -DAPP=$<TARGET_FILE:FyXcams.Controller>
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/shortcut.cmake")
add_test(NAME controller_fixture COMMAND FyXcams.Controller --instance demo --validate-config --config-file "${CMAKE_CURRENT_SOURCE_DIR}/tests/fid-demo.json")
add_test(NAME capture_fixture COMMAND FyXcams.Capture --instance demo --smoke-test --config-file "${CMAKE_CURRENT_SOURCE_DIR}/tests/fid-demo.json")
add_test(NAME common_tests COMMAND FyXcams.CommonTests)
add_executable(FyXcams.WindowTests tests/window_tests.cpp)
fyxcam_configure_target(FyXcams.WindowTests)
target_link_libraries(FyXcams.WindowTests PRIVATE fyxcam_capture)
add_test(NAME window_binding COMMAND FyXcams.WindowTests)
set_tests_properties(window_binding PROPERTIES TIMEOUT 20 RUN_SERIAL TRUE)

add_executable(FyXcams.StudioTests tests/studio_tests.cpp src/controller/src/source_picker.cpp src/controller/resources/controller.rc)
fyxcam_configure_target(FyXcams.StudioTests)
target_include_directories(FyXcams.StudioTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/website/assets")
target_compile_definitions(FyXcams.StudioTests PRIVATE FYX_STUDIO_FIXTURE FYXCAMS_VERSION=L"fixture")
target_link_libraries(FyXcams.StudioTests PRIVATE fyxcam_common fyxcam_transport fyxcam_capture fyxcam_camera comctl32 dwmapi uxtheme)
add_test(NAME studio_fixture COMMAND FyXcams.StudioTests)
set_tests_properties(studio_fixture PROPERTIES TIMEOUT 20)

add_executable(FyXcams.ReceiverProbe tests/receiver_probe.cpp)
fyxcam_configure_target(FyXcams.ReceiverProbe)
target_link_libraries(FyXcams.ReceiverProbe PRIVATE mf mfplat mfreadwrite mfuuid ole32)

target_compile_definitions(FyXcams.MFSource PRIVATE FYX_DLL_RESOURCE)
foreach(app IN ITEMS FyXcams.Controller FyXcams.Capture FyXcams.MFSource FyXcams.Install)
    target_sources(${app} PRIVATE src/version.rc)
endforeach()
