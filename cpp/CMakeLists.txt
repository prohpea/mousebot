cmake_minimum_required(VERSION 3.20)
project(MousebotCpp VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# 1. nlohmann/json (header-only)
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.3
    GIT_SHALLOW TRUE
)

# 2. Dear ImGui (Win32 + DirectX 11 backend)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.5
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(nlohmann_json imgui)

add_library(imgui_d3d11 STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
)
target_include_directories(imgui_d3d11 PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)
target_link_libraries(imgui_d3d11 PUBLIC d3d11 dxgi d3dcompiler)

# Core library (testable without GUI)
add_library(mousebot_core STATIC
    src/config.cpp
    src/xudp_receiver.cpp
    src/hsv_detector.cpp
    src/serial_mouse.cpp
    src/aim_controller.cpp
    src/abcurves_engine.cpp
    src/tracking_assist.cpp
    src/tracker_engine.cpp
    src/web_server.cpp
)
target_include_directories(mousebot_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(mousebot_core PUBLIC
    nlohmann_json::nlohmann_json
    ws2_32
    winmm
    setupapi
    shell32
)

if(MSVC)
    target_compile_options(mousebot_core PRIVATE /O2 /arch:AVX2 /W3 /EHsc /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /DWIN32_LEAN_AND_MEAN)
    target_compile_options(imgui_d3d11 PRIVATE /O2 /W2 /EHsc /DNOMINMAX /DWIN32_LEAN_AND_MEAN)
endif()

# Main GUI executable (CapkfaPlus-style Win32 + DirectX 11 + Dear ImGui)
add_executable(MousebotCpp WIN32
    src/main.cpp
    src/ui_app.cpp
)
target_link_libraries(MousebotCpp PRIVATE
    mousebot_core
    imgui_d3d11
    d3d11
    dxgi
)
if(MSVC)
    target_compile_options(MousebotCpp PRIVATE /O2 /arch:AVX2 /W3 /EHsc /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /DWIN32_LEAN_AND_MEAN)
endif()

# Copy turbojpeg.dll and abcurves.dll next to MousebotCpp.exe / mousebot_tests.exe
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../turbojpeg.dll")
    add_custom_command(TARGET MousebotCpp POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/../turbojpeg.dll"
            "$<TARGET_FILE_DIR:MousebotCpp>/turbojpeg.dll"
    )
endif()

set(ABCURVES_DLL_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../venv/Lib/site-packages/abcurves_native/_native/abcurves.dll")
if(EXISTS "${ABCURVES_DLL_PATH}")
    add_custom_command(TARGET MousebotCpp POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${ABCURVES_DLL_PATH}"
            "$<TARGET_FILE_DIR:MousebotCpp>/abcurves.dll"
    )
endif()

# Unit tests + performance benchmark executable
add_executable(mousebot_tests
    tests/test_core.cpp
)
target_link_libraries(mousebot_tests PRIVATE mousebot_core)
if(MSVC)
    target_compile_options(mousebot_tests PRIVATE /O2 /arch:AVX2 /W3 /EHsc /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /DWIN32_LEAN_AND_MEAN)
endif()
if(EXISTS "${ABCURVES_DLL_PATH}")
    add_custom_command(TARGET mousebot_tests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${ABCURVES_DLL_PATH}"
            "$<TARGET_FILE_DIR:mousebot_tests>/abcurves.dll"
    )
endif()
