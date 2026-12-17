#pragma once

#include <d3d11.h>
#include <windows.h>

#include <cstdint>
#include <memory>

struct CaptureStats
{
    uint64_t frameCount = 0;
    int width = 0;
    int height = 0;
    bool isCapturing = false;
    bool targetClosed = false;
    bool targetMinimized = false;
};

class CaptureEngine
{
public:
    CaptureEngine();
    ~CaptureEngine();

    CaptureEngine(const CaptureEngine&) = delete;
    CaptureEngine& operator=(const CaptureEngine&) = delete;

    static bool isSupported();

    bool start(HWND targetWindow);
    void stop();

    CaptureStats getStats() const;
    ID3D11Device* getDevice() const;
    bool getLatestTextureDesc(D3D11_TEXTURE2D_DESC& outDesc) const;
    bool copyLatestFrame(
        ID3D11Texture2D* destination,
        int& outContentWidth,
        int& outContentHeight
    ) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
