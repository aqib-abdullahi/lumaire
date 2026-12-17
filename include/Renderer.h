#pragma once

#include <d3d11.h>
#include <windows.h>

#include <memory>

class CaptureEngine;

class Renderer
{
public:
    Renderer();
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool initialize(
        ID3D11Device* device,
        HWND outputWindow,
        int outputWidth,
        int outputHeight
    );

    void renderFrame(const CaptureEngine& captureEngine);
    void shutdown();

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
