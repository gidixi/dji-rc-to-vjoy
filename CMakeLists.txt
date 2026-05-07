cmake_minimum_required(VERSION 3.20)
project(dji-rc-to-vjoy
    VERSION     2.0.0
    DESCRIPTION "DJI Phantom RC -> vJoy bridge with GUI, calibration and tray icon"
    HOMEPAGE_URL "https://github.com/giuseppedesolda/dji-rc-to-vjoy"
    LANGUAGES   CXX
)

# Author: Giuseppe De Solda
# Original work: Matsemann (https://github.com/Matsemann/mDjiController)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32)
    message(FATAL_ERROR "dji-rc-to-vjoy is Windows-only (depends on vJoy and Win32 serial API)")
endif()

if(MSVC)
    add_compile_options(/W3 /utf-8 /permissive- /Zc:__cplusplus)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

# ----------------------------------------------------------------------------
# Dear ImGui (fetched at configure time, no submodule required)
# ----------------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.91.5
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(imgui)

add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
)
target_include_directories(imgui PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)
target_link_libraries(imgui PUBLIC d3d11 dxgi d3dcompiler)

# ----------------------------------------------------------------------------
# vJoy (prebuilt import library shipped in lib/amd64)
# ----------------------------------------------------------------------------
add_library(vJoyInterface SHARED IMPORTED)
set_target_properties(vJoyInterface PROPERTIES
    IMPORTED_LOCATION   "${CMAKE_SOURCE_DIR}/lib/amd64/vJoyInterface.dll"
    IMPORTED_IMPLIB     "${CMAKE_SOURCE_DIR}/lib/amd64/vJoyInterface.lib"
    INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/inc"
)

# ----------------------------------------------------------------------------
# dji-rc-to-vjoy GUI executable
# ----------------------------------------------------------------------------
add_executable(dji-rc-to-vjoy WIN32
    src/Main.cpp
    src/App.cpp
    src/Controller.cpp
    src/Serial.cpp
    src/Joystick.cpp
    src/Config.cpp
    src/Calibration.cpp
    src/app.manifest
)

target_include_directories(dji-rc-to-vjoy PRIVATE src)
target_link_libraries(dji-rc-to-vjoy PRIVATE imgui vJoyInterface setupapi)

# Copy vJoy DLL next to the produced .exe so it can be launched from the build dir
add_custom_command(TARGET dji-rc-to-vjoy POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/lib/amd64/vJoyInterface.dll"
        "$<TARGET_FILE_DIR:dji-rc-to-vjoy>/vJoyInterface.dll"
)

# Set the GUI executable as the default startup project in Visual Studio
set_property(DIRECTORY ${CMAKE_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT dji-rc-to-vjoy)
