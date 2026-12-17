#include "Renderer.h"

#include "CaptureEngine.h"

#include <d3dcompiler.h>
#include <dxgi1_2.h>
#include <winrt/base.h>

#include <algorithm>
#include <cstring>
#include <iostream>

namespace
{
struct PrivacyConstants
{
    float contentBounds[4]; // (left, top, right, bottom) in screen UV (0..1)
    float uvBounds[4];      // (uMin, vMin, uMax, vMax) inside sourceTexture
    float texelAndMode[4];  // (texelWidth, texelHeight, privacyMode, dimLevel)
    float flags[4];         // (hasContent, isBlanked, 0, 0)
};

const char* kShaderSource = R"(
cbuffer PrivacyParams : register(b0)
{
    float4 contentBounds;
    float4 uvBounds;
    float4 texelAndMode;
    float4 flags;
};

struct VSOut
{
    float4 pos      : SV_POSITION;
    float2 screenUv : TEXCOORD0;
};

VSOut vsMain(uint vertexId : SV_VertexID)
{
    float2 positions[4] = {
        float2(-1.0f,  1.0f),
        float2( 1.0f,  1.0f),
        float2(-1.0f, -1.0f),
        float2( 1.0f, -1.0f)
    };

    float2 screenUvs[4] = {
        float2(0.0f, 0.0f),
        float2(1.0f, 0.0f),
        float2(0.0f, 1.0f),
        float2(1.0f, 1.0f)
    };

    VSOut output;
    output.pos = float4(positions[vertexId], 0.0f, 1.0f);
    output.screenUv = screenUvs[vertexId];
    return output;
}

Texture2D sourceTexture : register(t0);
SamplerState linearSampler : register(s0);

float4 psMain(VSOut input) : SV_TARGET
{
    bool hasContent = (flags.x > 0.5f);
    bool isBlanked = (flags.y > 0.5f);

    if (!hasContent || isBlanked)
    {
        return float4(0.0f, 0.0f, 0.0f, 1.0f);
    }

    // Privacy mask: 1 = show selected window, 0 = hide or blur background
    bool insideX = (input.screenUv.x >= contentBounds.x) && (input.screenUv.x <= contentBounds.z);
    bool insideY = (input.screenUv.y >= contentBounds.y) && (input.screenUv.y <= contentBounds.w);
    float mask = (insideX && insideY) ? 1.0f : 0.0f;

    if (mask > 0.5f)
    {
        float2 normUv = float2(
            (input.screenUv.x - contentBounds.x) / max(contentBounds.z - contentBounds.x, 1e-5f),
            (input.screenUv.y - contentBounds.y) / max(contentBounds.w - contentBounds.y, 1e-5f)
        );
        float2 sampleUv = lerp(uvBounds.xy, uvBounds.zw, normUv);
        float3 color = sourceTexture.Sample(linearSampler, sampleUv).rgb;
        return float4(color, 1.0f);
    }

    int mode = (int)(texelAndMode.z + 0.5f);
    float dim = saturate(texelAndMode.w);

    if (mode == 0)
    {
        return float4(0.0f, 0.0f, 0.0f, 1.0f);
    }

    if (mode == 1)
    {
        float3 darkSlate = float3(0.35f, 0.38f, 0.45f) * dim;
        return float4(darkSlate, 1.0f);
    }

    float2 backdropUv = lerp(uvBounds.xy, uvBounds.zw, input.screenUv);
    float2 stepSize = texelAndMode.xy * 8.0f;
    float3 blurred = float3(0.0f, 0.0f, 0.0f);
    float totalWeight = 0.0f;

    [unroll]
    for (int dy = -2; dy <= 2; ++dy)
    {
        [unroll]
        for (int dx = -2; dx <= 2; ++dx)
        {
            float2 offset = float2((float)dx, (float)dy) * stepSize;
            float2 clampedUv = clamp(backdropUv + offset, uvBounds.xy, uvBounds.zw);
            float weight = 1.0f / (1.0f + (float)(dx * dx + dy * dy));
            blurred += sourceTexture.Sample(linearSampler, clampedUv).rgb * weight;
            totalWeight += weight;
        }
    }

    blurred /= totalWeight;
    return float4(blurred * dim, 1.0f);
}
)";
} // namespace

struct Renderer::Impl
{
    winrt::com_ptr<ID3D11Device> d3dDevice;
    winrt::com_ptr<ID3D11DeviceContext> d3dContext;
    winrt::com_ptr<IDXGISwapChain1> swapChain;
    winrt::com_ptr<ID3D11RenderTargetView> renderTargetView;

    winrt::com_ptr<ID3D11VertexShader> vertexShader;
    winrt::com_ptr<ID3D11PixelShader> pixelShader;
    winrt::com_ptr<ID3D11Buffer> constantBuffer;
    winrt::com_ptr<ID3D11SamplerState> samplerState;
    winrt::com_ptr<ID3D11RasterizerState> rasterizerState;

    winrt::com_ptr<ID3D11Texture2D> renderTexture;
    winrt::com_ptr<ID3D11ShaderResourceView> renderTextureSrv;
    D3D11_TEXTURE2D_DESC renderTextureDesc{};

    int outputWidth = 0;
    int outputHeight = 0;
    bool initialized = false;

    PrivacyMode privacyMode = PrivacyMode::Blackout;
    bool privacyBlanked = false;
    float backgroundDim = 0.22f;

    bool createSwapChain(HWND outputWindow);
    bool createRenderTarget();
    bool createPipelineObjects();
    bool ensureRenderTexture(const D3D11_TEXTURE2D_DESC& desiredDesc);
    void updatePrivacyConstants(
        bool hasContent,
        int contentWidth,
        int contentHeight,
        UINT textureWidth,
        UINT textureHeight
    );
};

Renderer::Renderer()
    : impl(std::make_unique<Impl>())
{
}

Renderer::~Renderer()
{
    shutdown();
}

bool Renderer::initialize(
    ID3D11Device* device,
    HWND outputWindow,
    int outputWidth,
    int outputHeight)
{
    shutdown();

    if (device == nullptr || outputWindow == nullptr || outputWidth <= 0 || outputHeight <= 0)
    {
        return false;
    }

    impl->d3dDevice.copy_from(device);
    impl->d3dDevice->GetImmediateContext(impl->d3dContext.put());
    impl->outputWidth = outputWidth;
    impl->outputHeight = outputHeight;

    if (!impl->createSwapChain(outputWindow))
    {
        std::wcerr << L"Renderer failed to create DXGI swap chain.\n";
        shutdown();
        return false;
    }

    if (!impl->createRenderTarget())
    {
        std::wcerr << L"Renderer failed to create render target view.\n";
        shutdown();
        return false;
    }

    if (!impl->createPipelineObjects())
    {
        std::wcerr << L"Renderer failed to create D3D11 pipeline objects.\n";
        shutdown();
        return false;
    }

    impl->initialized = true;
    return true;
}

void Renderer::setPrivacyMode(PrivacyMode mode)
{
    impl->privacyMode = mode;
}

PrivacyMode Renderer::getPrivacyMode() const
{
    return impl->privacyMode;
}

void Renderer::setPrivacyBlanked(bool blanked)
{
    impl->privacyBlanked = blanked;
}

bool Renderer::isPrivacyBlanked() const
{
    return impl->privacyBlanked;
}

void Renderer::setBackgroundDim(float dimLevel)
{
    impl->backgroundDim = (std::max)(0.0f, (std::min)(1.0f, dimLevel));
}

void Renderer::renderFrame(const CaptureEngine& captureEngine)
{
    if (!impl->initialized)
    {
        return;
    }

    const float clearColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    ID3D11RenderTargetView* rtv = impl->renderTargetView.get();
    impl->d3dContext->OMSetRenderTargets(1, &rtv, nullptr);
    impl->d3dContext->ClearRenderTargetView(rtv, clearColor);

    D3D11_VIEWPORT viewport{};
    viewport.TopLeftX = 0.0f;
    viewport.TopLeftY = 0.0f;
    viewport.Width = static_cast<float>(impl->outputWidth);
    viewport.Height = static_cast<float>(impl->outputHeight);
    viewport.MinDepth = 0.0f;
    viewport.MaxDepth = 1.0f;
    impl->d3dContext->RSSetViewports(1, &viewport);

    bool hasContent = false;
    int contentWidth = 0;
    int contentHeight = 0;
    D3D11_TEXTURE2D_DESC latestDesc{};

    const CaptureStats stats = captureEngine.getStats();
    if (!stats.targetClosed && !stats.targetMinimized && !impl->privacyBlanked)
    {
        if (captureEngine.getLatestTextureDesc(latestDesc) &&
            impl->ensureRenderTexture(latestDesc) &&
            captureEngine.copyLatestFrame(impl->renderTexture.get(), contentWidth, contentHeight) &&
            contentWidth > 0 && contentHeight > 0)
        {
            hasContent = true;
        }
    }

    impl->updatePrivacyConstants(
        hasContent,
        contentWidth,
        contentHeight,
        latestDesc.Width,
        latestDesc.Height
    );

    ID3D11Buffer* cb = impl->constantBuffer.get();
    ID3D11ShaderResourceView* srv = hasContent ? impl->renderTextureSrv.get() : nullptr;
    ID3D11SamplerState* sampler = impl->samplerState.get();

    impl->d3dContext->IASetInputLayout(nullptr);
    impl->d3dContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    impl->d3dContext->RSSetState(impl->rasterizerState.get());
    impl->d3dContext->VSSetShader(impl->vertexShader.get(), nullptr, 0);
    impl->d3dContext->PSSetShader(impl->pixelShader.get(), nullptr, 0);
    impl->d3dContext->PSSetConstantBuffers(0, 1, &cb);
    impl->d3dContext->PSSetShaderResources(0, 1, &srv);
    impl->d3dContext->PSSetSamplers(0, 1, &sampler);

    impl->d3dContext->Draw(4, 0);

    ID3D11ShaderResourceView* nullSrv = nullptr;
    impl->d3dContext->PSSetShaderResources(0, 1, &nullSrv);

    const HRESULT presentHr = impl->swapChain->Present(1, 0);
    if (presentHr == DXGI_STATUS_OCCLUDED)
    {
        Sleep(16);
    }
}

void Renderer::shutdown()
{
    if (impl == nullptr)
    {
        return;
    }

    impl->initialized = false;
    if (impl->d3dContext != nullptr)
    {
        impl->d3dContext->ClearState();
        impl->d3dContext->Flush();
    }
    impl->renderTextureSrv = nullptr;
    impl->renderTexture = nullptr;
    impl->renderTextureDesc = {};
    impl->rasterizerState = nullptr;
    impl->samplerState = nullptr;
    impl->constantBuffer = nullptr;
    impl->pixelShader = nullptr;
    impl->vertexShader = nullptr;
    impl->renderTargetView = nullptr;
    impl->swapChain = nullptr;
    impl->d3dContext = nullptr;
    impl->d3dDevice = nullptr;
}

bool Renderer::Impl::createSwapChain(HWND outputWindow)
{
    winrt::com_ptr<IDXGIDevice> dxgiDevice;
    if (FAILED(d3dDevice->QueryInterface(IID_PPV_ARGS(dxgiDevice.put()))))
    {
        return false;
    }

    winrt::com_ptr<IDXGIAdapter> dxgiAdapter;
    if (FAILED(dxgiDevice->GetAdapter(dxgiAdapter.put())))
    {
        return false;
    }

    winrt::com_ptr<IDXGIFactory2> dxgiFactory;
    if (FAILED(dxgiAdapter->GetParent(IID_PPV_ARGS(dxgiFactory.put()))))
    {
        return false;
    }

    dxgiFactory->MakeWindowAssociation(outputWindow, DXGI_MWA_NO_ALT_ENTER);

    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = static_cast<UINT>(outputWidth);
    desc.Height = static_cast<UINT>(outputHeight);
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

    HRESULT hr = dxgiFactory->CreateSwapChainForHwnd(
        d3dDevice.get(),
        outputWindow,
        &desc,
        nullptr,
        nullptr,
        swapChain.put()
    );

    if (FAILED(hr))
    {
        desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        hr = dxgiFactory->CreateSwapChainForHwnd(
            d3dDevice.get(),
            outputWindow,
            &desc,
            nullptr,
            nullptr,
            swapChain.put()
        );
    }

    return SUCCEEDED(hr) && swapChain != nullptr;
}

bool Renderer::Impl::createRenderTarget()
{
    winrt::com_ptr<ID3D11Texture2D> backBuffer;
    if (FAILED(swapChain->GetBuffer(0, IID_PPV_ARGS(backBuffer.put()))))
    {
        return false;
    }

    return SUCCEEDED(d3dDevice->CreateRenderTargetView(
        backBuffer.get(),
        nullptr,
        renderTargetView.put()
    ));
}

bool Renderer::Impl::createPipelineObjects()
{
    winrt::com_ptr<ID3DBlob> vsBlob;
    winrt::com_ptr<ID3DBlob> psBlob;
    winrt::com_ptr<ID3DBlob> errorBlob;

    HRESULT hr = D3DCompile(
        kShaderSource,
        std::strlen(kShaderSource),
        nullptr,
        nullptr,
        nullptr,
        "vsMain",
        "vs_5_0",
        0,
        0,
        vsBlob.put(),
        errorBlob.put()
    );
    if (FAILED(hr))
    {
        return false;
    }

    hr = D3DCompile(
        kShaderSource,
        std::strlen(kShaderSource),
        nullptr,
        nullptr,
        nullptr,
        "psMain",
        "ps_5_0",
        0,
        0,
        psBlob.put(),
        errorBlob.put()
    );
    if (FAILED(hr))
    {
        return false;
    }

    if (FAILED(d3dDevice->CreateVertexShader(
            vsBlob->GetBufferPointer(),
            vsBlob->GetBufferSize(),
            nullptr,
            vertexShader.put())))
    {
        return false;
    }

    if (FAILED(d3dDevice->CreatePixelShader(
            psBlob->GetBufferPointer(),
            psBlob->GetBufferSize(),
            nullptr,
            pixelShader.put())))
    {
        return false;
    }

    D3D11_BUFFER_DESC cbDesc{};
    cbDesc.ByteWidth = sizeof(PrivacyConstants);
    cbDesc.Usage = D3D11_USAGE_DYNAMIC;
    cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    if (FAILED(d3dDevice->CreateBuffer(&cbDesc, nullptr, constantBuffer.put())))
    {
        return false;
    }

    D3D11_SAMPLER_DESC samplerDesc{};
    samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;

    if (FAILED(d3dDevice->CreateSamplerState(&samplerDesc, samplerState.put())))
    {
        return false;
    }

    D3D11_RASTERIZER_DESC rasterDesc{};
    rasterDesc.FillMode = D3D11_FILL_SOLID;
    rasterDesc.CullMode = D3D11_CULL_NONE;

    return SUCCEEDED(d3dDevice->CreateRasterizerState(&rasterDesc, rasterizerState.put()));
}

bool Renderer::Impl::ensureRenderTexture(const D3D11_TEXTURE2D_DESC& desiredDesc)
{
    if (renderTexture != nullptr &&
        renderTextureDesc.Width == desiredDesc.Width &&
        renderTextureDesc.Height == desiredDesc.Height &&
        renderTextureDesc.Format == desiredDesc.Format)
    {
        return true;
    }

    renderTextureSrv = nullptr;
    renderTexture = nullptr;

    D3D11_TEXTURE2D_DESC desc = desiredDesc;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.CPUAccessFlags = 0;
    desc.MiscFlags = 0;

    if (FAILED(d3dDevice->CreateTexture2D(&desc, nullptr, renderTexture.put())))
    {
        return false;
    }

    if (FAILED(d3dDevice->CreateShaderResourceView(renderTexture.get(), nullptr, renderTextureSrv.put())))
    {
        renderTexture = nullptr;
        return false;
    }

    renderTextureDesc = desc;
    return true;
}

void Renderer::Impl::updatePrivacyConstants(
    bool hasContent,
    int contentWidth,
    int contentHeight,
    UINT textureWidth,
    UINT textureHeight)
{
    PrivacyConstants params{};
    params.flags[0] = hasContent ? 1.0f : 0.0f;
    params.flags[1] = privacyBlanked ? 1.0f : 0.0f;
    params.texelAndMode[2] = static_cast<float>(static_cast<int>(privacyMode));
    params.texelAndMode[3] = backgroundDim;

    if (hasContent && contentWidth > 0 && contentHeight > 0)
    {
        const float scaleX = static_cast<float>(outputWidth) / static_cast<float>(contentWidth);
        const float scaleY = static_cast<float>(outputHeight) / static_cast<float>(contentHeight);
        const float scale = (std::min)(scaleX, scaleY);

        const float normW = (static_cast<float>(contentWidth) * scale) / static_cast<float>(outputWidth);
        const float normH = (static_cast<float>(contentHeight) * scale) / static_cast<float>(outputHeight);
        const float marginX = (1.0f - normW) * 0.5f;
        const float marginY = (1.0f - normH) * 0.5f;

        params.contentBounds[0] = marginX;
        params.contentBounds[1] = marginY;
        params.contentBounds[2] = 1.0f - marginX;
        params.contentBounds[3] = 1.0f - marginY;

        params.uvBounds[0] = 0.0f;
        params.uvBounds[1] = 0.0f;
        params.uvBounds[2] = (textureWidth > 0)
            ? (std::min)(1.0f, static_cast<float>(contentWidth) / static_cast<float>(textureWidth))
            : 1.0f;
        params.uvBounds[3] = (textureHeight > 0)
            ? (std::min)(1.0f, static_cast<float>(contentHeight) / static_cast<float>(textureHeight))
            : 1.0f;

        params.texelAndMode[0] = (textureWidth > 0) ? (1.0f / static_cast<float>(textureWidth)) : 0.0f;
        params.texelAndMode[1] = (textureHeight > 0) ? (1.0f / static_cast<float>(textureHeight)) : 0.0f;
    }

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(d3dContext->Map(constantBuffer.get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
    {
        std::memcpy(mapped.pData, &params, sizeof(params));
        d3dContext->Unmap(constantBuffer.get(), 0);
    }
}
