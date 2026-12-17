#pragma once

#include <d3d11.h>
#include <windows.h>

#include <memory>

class CaptureEngine;

enum class PrivacyMode
{
    Blackout = 0,
    Darkened = 1,
    BlurredBackdrop = 2
};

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

    void setPrivacyMode(PrivacyMode mode);
    PrivacyMode getPrivacyMode() const;

    void setPrivacyBlanked(bool blanked);
    bool isPrivacyBlanked() const;

    void setBackgroundDim(float dimLevel);

    void renderFrame(const CaptureEngine& captureEngine);
    void shutdown();

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
