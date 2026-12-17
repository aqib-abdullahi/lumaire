#include "CaptureEngine.h"

#include <d3d11_4.h>
#include <dxgi1_2.h>
#include <Windows.Graphics.Capture.Interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>

#include <atomic>
#include <iostream>
#include <mutex>

namespace winrt_capture = winrt::Windows::Graphics::Capture;
namespace winrt_dx = winrt::Windows::Graphics::DirectX;
namespace winrt_d3d11 = winrt::Windows::Graphics::DirectX::Direct3D11;

struct CaptureEngine::Impl
{
    HWND targetWindow = nullptr;

    winrt::com_ptr<ID3D11Device> d3dDevice;
    winrt::com_ptr<ID3D11DeviceContext> d3dContext;
    winrt_d3d11::IDirect3DDevice winrtDevice{ nullptr };

    winrt_capture::GraphicsCaptureItem captureItem{ nullptr };
    winrt_capture::Direct3D11CaptureFramePool framePool{ nullptr };
    winrt_capture::GraphicsCaptureSession session{ nullptr };

    winrt::Windows::Graphics::SizeInt32 lastSize{};
    winrt::event_token frameArrivedToken{};
    winrt::event_token closedToken{};

    mutable std::mutex stateMutex;
    std::atomic<bool> stopping{ false };
    winrt::com_ptr<ID3D11Texture2D> latestTexture;
    uint64_t frameCount = 0;
    int width = 0;
    int height = 0;
    bool isCapturing = false;
    bool targetClosed = false;

    bool createD3D11Device();
    bool createCaptureItemForWindow(HWND window);
    void ensureLatestTexture(const D3D11_TEXTURE2D_DESC& sourceDesc);
    void onFrameArrived(
        const winrt_capture::Direct3D11CaptureFramePool& sender,
        const winrt::Windows::Foundation::IInspectable& args
    );
    void onItemClosed(
        const winrt_capture::GraphicsCaptureItem& sender,
        const winrt::Windows::Foundation::IInspectable& args
    );
    void cleanup();
};

CaptureEngine::CaptureEngine()
    : impl(std::make_unique<Impl>())
{
}

CaptureEngine::~CaptureEngine()
{
    stop();
}

bool CaptureEngine::isSupported()
{
    try
    {
        return winrt_capture::GraphicsCaptureSession::IsSupported();
    }
    catch (const winrt::hresult_error& ex)
    {
        std::wcerr << L"GraphicsCaptureSession::IsSupported() threw HRESULT 0x"
                   << std::hex << static_cast<uint32_t>(ex.code()) << std::dec
                   << L": " << ex.message().c_str() << L"\n";
        return false;
    }
}

bool CaptureEngine::start(HWND targetWindow)
{
    stop();

    if (targetWindow == nullptr || !IsWindow(targetWindow))
    {
        std::wcerr << L"Invalid target window handle.\n";
        return false;
    }

    if (!isSupported())
    {
        std::wcerr << L"Windows Graphics Capture is not supported on this system.\n";
        return false;
    }

    if (!impl->createD3D11Device())
    {
        std::wcerr << L"Failed to create Direct3D 11 device.\n";
        return false;
    }

    if (!impl->createCaptureItemForWindow(targetWindow))
    {
        std::wcerr << L"Failed to create GraphicsCaptureItem for target window.\n";
        impl->cleanup();
        return false;
    }

    try
    {
        impl->stopping.store(false);
        impl->targetWindow = targetWindow;
        impl->lastSize = impl->captureItem.Size();

        {
            std::lock_guard<std::mutex> lock(impl->stateMutex);
            impl->frameCount = 0;
            impl->width = impl->lastSize.Width;
            impl->height = impl->lastSize.Height;
            impl->targetClosed = false;
            impl->isCapturing = true;
            impl->latestTexture = nullptr;
        }

        const winrt::Windows::Graphics::SizeInt32 initialSize{
            impl->lastSize.Width > 0 ? impl->lastSize.Width : 1,
            impl->lastSize.Height > 0 ? impl->lastSize.Height : 1
        };

        impl->framePool = winrt_capture::Direct3D11CaptureFramePool::CreateFreeThreaded(
            impl->winrtDevice,
            winrt_dx::DirectXPixelFormat::B8G8R8A8UIntNormalized,
            2,
            initialSize
        );

        impl->frameArrivedToken = impl->framePool.FrameArrived(
            [this](
                const winrt_capture::Direct3D11CaptureFramePool& sender,
                const winrt::Windows::Foundation::IInspectable& args)
            {
                impl->onFrameArrived(sender, args);
            }
        );

        impl->closedToken = impl->captureItem.Closed(
            [this](
                const winrt_capture::GraphicsCaptureItem& sender,
                const winrt::Windows::Foundation::IInspectable& args)
            {
                impl->onItemClosed(sender, args);
            }
        );

        impl->session = impl->framePool.CreateCaptureSession(impl->captureItem);
        impl->session.StartCapture();
        return true;
    }
    catch (const winrt::hresult_error& ex)
    {
        std::wcerr << L"Capture start failed (HRESULT 0x"
                   << std::hex << static_cast<uint32_t>(ex.code()) << std::dec
                   << L"): " << ex.message().c_str() << L"\n";
        impl->cleanup();
        return false;
    }
}

void CaptureEngine::stop()
{
    if (impl != nullptr)
    {
        impl->cleanup();
    }
}

CaptureStats CaptureEngine::getStats() const
{
    std::lock_guard<std::mutex> lock(impl->stateMutex);

    CaptureStats stats;
    stats.frameCount = impl->frameCount;
    stats.width = impl->width;
    stats.height = impl->height;
    stats.isCapturing = impl->isCapturing;
    stats.targetClosed = impl->targetClosed;
    stats.targetMinimized =
        (impl->targetWindow != nullptr && IsWindow(impl->targetWindow) && IsIconic(impl->targetWindow) != FALSE);

    return stats;
}

ID3D11Device* CaptureEngine::getDevice() const
{
    return impl->d3dDevice.get();
}

bool CaptureEngine::getLatestTextureDesc(D3D11_TEXTURE2D_DESC& outDesc) const
{
    std::lock_guard<std::mutex> lock(impl->stateMutex);
    if (impl->latestTexture == nullptr)
    {
        return false;
    }

    impl->latestTexture->GetDesc(&outDesc);
    return true;
}

bool CaptureEngine::copyLatestFrame(
    ID3D11Texture2D* destination,
    int& outContentWidth,
    int& outContentHeight) const
{
    if (destination == nullptr)
    {
        return false;
    }

    std::lock_guard<std::mutex> lock(impl->stateMutex);
    if (impl->latestTexture == nullptr || impl->d3dContext == nullptr)
    {
        return false;
    }

    D3D11_TEXTURE2D_DESC srcDesc{};
    D3D11_TEXTURE2D_DESC dstDesc{};
    impl->latestTexture->GetDesc(&srcDesc);
    destination->GetDesc(&dstDesc);

    if (srcDesc.Width != dstDesc.Width ||
        srcDesc.Height != dstDesc.Height ||
        srcDesc.Format != dstDesc.Format)
    {
        return false;
    }

    impl->d3dContext->CopyResource(destination, impl->latestTexture.get());
    outContentWidth = impl->width;
    outContentHeight = impl->height;
    return true;
}

bool CaptureEngine::Impl::createD3D11Device()
{
    const D3D_DRIVER_TYPE driverTypes[] = {
        D3D_DRIVER_TYPE_HARDWARE,
        D3D_DRIVER_TYPE_WARP
    };

    const UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    HRESULT hr = E_FAIL;

    for (D3D_DRIVER_TYPE driverType : driverTypes)
    {
        hr = D3D11CreateDevice(
            nullptr,
            driverType,
            nullptr,
            flags,
            nullptr,
            0,
            D3D11_SDK_VERSION,
            d3dDevice.put(),
            nullptr,
            d3dContext.put()
        );

        if (SUCCEEDED(hr))
        {
            break;
        }

        d3dDevice = nullptr;
        d3dContext = nullptr;
    }

    if (FAILED(hr) || d3dDevice == nullptr)
    {
        return false;
    }

    if (auto multithread = d3dDevice.try_as<ID3D11Multithread>())
    {
        multithread->SetMultithreadProtected(TRUE);
    }

    winrt::com_ptr<IDXGIDevice> dxgiDevice;
    if (FAILED(d3dDevice->QueryInterface(IID_PPV_ARGS(dxgiDevice.put()))))
    {
        return false;
    }

    winrt::com_ptr<IInspectable> inspectableDevice;
    if (FAILED(CreateDirect3D11DeviceFromDXGIDevice(dxgiDevice.get(), inspectableDevice.put())))
    {
        return false;
    }

    winrtDevice = inspectableDevice.as<winrt_d3d11::IDirect3DDevice>();
    return winrtDevice != nullptr;
}

bool CaptureEngine::Impl::createCaptureItemForWindow(HWND window)
{
    try
    {
        auto interop = winrt::get_activation_factory<
            winrt_capture::GraphicsCaptureItem,
            IGraphicsCaptureItemInterop>();

        winrt_capture::GraphicsCaptureItem item{ nullptr };
        HRESULT hr = interop->CreateForWindow(
            window,
            winrt::guid_of<ABI::Windows::Graphics::Capture::IGraphicsCaptureItem>(),
            winrt::put_abi(item)
        );

        if (FAILED(hr) || item == nullptr)
        {
            return false;
        }

        captureItem = item;
        return true;
    }
    catch (const winrt::hresult_error&)
    {
        return false;
    }
}

void CaptureEngine::Impl::ensureLatestTexture(const D3D11_TEXTURE2D_DESC& sourceDesc)
{
    if (latestTexture != nullptr)
    {
        D3D11_TEXTURE2D_DESC existingDesc{};
        latestTexture->GetDesc(&existingDesc);

        if (existingDesc.Width == sourceDesc.Width &&
            existingDesc.Height == sourceDesc.Height &&
            existingDesc.Format == sourceDesc.Format)
        {
            return;
        }
    }

    D3D11_TEXTURE2D_DESC targetDesc = sourceDesc;
    targetDesc.Usage = D3D11_USAGE_DEFAULT;
    targetDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    targetDesc.CPUAccessFlags = 0;
    targetDesc.MiscFlags = 0;

    latestTexture = nullptr;
    d3dDevice->CreateTexture2D(&targetDesc, nullptr, latestTexture.put());
}

void CaptureEngine::Impl::onFrameArrived(
    const winrt_capture::Direct3D11CaptureFramePool& sender,
    const winrt::Windows::Foundation::IInspectable&)
{
    if (stopping.load())
    {
        return;
    }

    try
    {
        auto frame = sender.TryGetNextFrame();
        if (frame == nullptr)
        {
            return;
        }

        const auto contentSize = frame.ContentSize();
        bool needsReset = false;
        if (contentSize.Width > 0 && contentSize.Height > 0 &&
            (contentSize.Width != lastSize.Width || contentSize.Height != lastSize.Height))
        {
            lastSize = contentSize;
            needsReset = true;
        }

        if (auto surfaceAccess = frame.Surface().try_as<Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>())
        {
            winrt::com_ptr<ID3D11Texture2D> surfaceTexture;
            if (SUCCEEDED(surfaceAccess->GetInterface(IID_PPV_ARGS(surfaceTexture.put()))) &&
                surfaceTexture != nullptr)
            {
                D3D11_TEXTURE2D_DESC sourceDesc{};
                surfaceTexture->GetDesc(&sourceDesc);

                std::lock_guard<std::mutex> lock(stateMutex);
                if (!stopping.load())
                {
                    ensureLatestTexture(sourceDesc);
                    if (latestTexture != nullptr)
                    {
                        d3dContext->CopyResource(latestTexture.get(), surfaceTexture.get());
                    }

                    ++frameCount;
                    width = contentSize.Width;
                    height = contentSize.Height;
                }
            }
        }

        frame.Close();

        if (needsReset && !stopping.load())
        {
            sender.Recreate(
                winrtDevice,
                winrt_dx::DirectXPixelFormat::B8G8R8A8UIntNormalized,
                2,
                lastSize
            );
        }
    }
    catch (const winrt::hresult_error&)
    {
    }
}

void CaptureEngine::Impl::onItemClosed(
    const winrt_capture::GraphicsCaptureItem&,
    const winrt::Windows::Foundation::IInspectable&)
{
    std::lock_guard<std::mutex> lock(stateMutex);
    isCapturing = false;
    targetClosed = true;
}

void CaptureEngine::Impl::cleanup()
{
    stopping.store(true);

    try
    {
        if (framePool != nullptr && frameArrivedToken)
        {
            framePool.FrameArrived(frameArrivedToken);
            frameArrivedToken = {};
        }

        if (captureItem != nullptr && closedToken)
        {
            captureItem.Closed(closedToken);
            closedToken = {};
        }

        if (session != nullptr)
        {
            session.Close();
            session = nullptr;
        }

        if (framePool != nullptr)
        {
            framePool.Close();
            framePool = nullptr;
        }
    }
    catch (const winrt::hresult_error&)
    {
        frameArrivedToken = {};
        closedToken = {};
        session = nullptr;
        framePool = nullptr;
    }

    captureItem = nullptr;

    {
        std::lock_guard<std::mutex> lock(stateMutex);
        isCapturing = false;
        latestTexture = nullptr;
    }

    winrtDevice = nullptr;
    d3dContext = nullptr;
    d3dDevice = nullptr;
    targetWindow = nullptr;
}
