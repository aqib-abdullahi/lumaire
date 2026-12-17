cmake_minimum_required(VERSION 3.20)

project(Lumaire LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED 17)

add_executable(lumaire
    src/main.cpp
    src/ControlPanel.cpp
    src/DisplayManager.cpp
    src/ProjectorWindow.cpp
    src/WindowManager.cpp
    src/CaptureEngine.cpp
    src/Renderer.cpp
)

target_include_directories(lumaire PRIVATE
    include
)

target_link_libraries(lumaire PRIVATE
    dwmapi
    d3d11
    d3dcompiler
    dxgi
    windowsapp
)

target_compile_definitions(lumaire PRIVATE
    UNICODE
    _UNICODE
    NOMINMAX
)
