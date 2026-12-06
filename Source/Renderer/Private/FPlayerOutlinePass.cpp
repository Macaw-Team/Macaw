/**
 * @file FPlayerOutlinePass.cpp
 * @brief 플레이어 메시의 외곽선과 가려진 부분 실루엣을 최종 화면에 덧그리는 패스의 구현입니다.
 * @ingroup Renderer
 */

#include "Core/Types.h"
#include "FPlayerOutlinePass.h"

#include <algorithm>

namespace Renderer {

    bool Renderer::FPlayerOutlinePass::Initialize(ID3D11Device* Device) {
        D3D11_DEPTH_STENCIL_DESC Mask{};
        Mask.DepthEnable = true;
        Mask.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
        Mask.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;

        D3D11_DEPTH_STENCIL_DESC NoDepth{};
        NoDepth.DepthEnable = false;
        NoDepth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
        NoDepth.DepthFunc = D3D11_COMPARISON_ALWAYS;

        D3D11_BLEND_DESC Blend{};
        Blend.RenderTarget[0] = {true, D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD, D3D11_BLEND_ZERO, D3D11_BLEND_ONE, D3D11_BLEND_OP_ADD, D3D11_COLOR_WRITE_ENABLE_ALL};

        D3D11_RASTERIZER_DESC Rasterizer{};
        Rasterizer.FillMode = D3D11_FILL_SOLID;
        Rasterizer.CullMode = D3D11_CULL_NONE;
        Rasterizer.DepthClipEnable = true;

        Core::FString Error{};

        return mConstants.Create(Device, Error) && SUCCEEDED(Device->CreateDepthStencilState(&Mask, mMaskDepthState.GetAddressOf())) && SUCCEEDED(Device->CreateDepthStencilState(&NoDepth, mNoDepthState.GetAddressOf())) && SUCCEEDED(Device->CreateBlendState(&Blend, mBlend.GetAddressOf())) && SUCCEEDED(Device->CreateRasterizerState(&Rasterizer, mRasterizer.GetAddressOf()));
    }

    bool Renderer::FPlayerOutlinePass::CreateShaders(ID3D11Device* Device, std::span<const Uint8> VertexCode, std::span<const Uint8> PixelCode) {
        Microsoft::WRL::ComPtr<ID3D11VertexShader> Vertex{};
        Microsoft::WRL::ComPtr<ID3D11PixelShader> Pixel{};

        if (FAILED(Device->CreateVertexShader(VertexCode.data(), VertexCode.size(), nullptr, Vertex.GetAddressOf())) || FAILED(Device->CreatePixelShader(PixelCode.data(), PixelCode.size(), nullptr, Pixel.GetAddressOf()))) {
            return false;
        }

        mVertexShader = std::move(Vertex);
        mPixelShader = std::move(Pixel);

        return true;
    }

    bool Renderer::FPlayerOutlinePass::IsReady() const {
        return mVertexShader != nullptr && mPixelShader != nullptr && mMaskDepthState != nullptr;
    }

    bool Renderer::FPlayerOutlinePass::BeginMask(ID3D11Device* Device, ID3D11DeviceContext* Context, Uint32 Width, Uint32 Height, const D3D11_VIEWPORT& Viewport) {
        if (!IsReady() || Width == 0 || Height == 0) {
            return false;
        }

        // 화면 크기가 바뀌었을 때만 다시 만듭니다. 깊이 뷰로 쓰고 셰이더에서는 float로 읽도록 형식 없는 32비트로 만듭니다
        if (mMaskTexture == nullptr || mMaskWidth != Width || mMaskHeight != Height) {
            mMaskResource.Reset();
            mMaskDepthView.Reset();
            mMaskTexture.Reset();
            mMaskWidth = 0;
            mMaskHeight = 0;

            D3D11_TEXTURE2D_DESC Description{};
            Description.Width = Width;
            Description.Height = Height;
            Description.MipLevels = 1;
            Description.ArraySize = 1;
            Description.Format = DXGI_FORMAT_R32_TYPELESS;
            Description.SampleDesc.Count = 1;
            Description.Usage = D3D11_USAGE_DEFAULT;
            Description.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;

            D3D11_DEPTH_STENCIL_VIEW_DESC DepthView{};
            DepthView.Format = DXGI_FORMAT_D32_FLOAT;
            DepthView.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;

            D3D11_SHADER_RESOURCE_VIEW_DESC Resource{};
            Resource.Format = DXGI_FORMAT_R32_FLOAT;
            Resource.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
            Resource.Texture2D.MipLevels = 1;

            if (FAILED(Device->CreateTexture2D(&Description, nullptr, mMaskTexture.GetAddressOf())) || FAILED(Device->CreateDepthStencilView(mMaskTexture.Get(), &DepthView, mMaskDepthView.GetAddressOf())) || FAILED(Device->CreateShaderResourceView(mMaskTexture.Get(), &Resource, mMaskResource.GetAddressOf()))) {
                mMaskResource.Reset();
                mMaskDepthView.Reset();
                mMaskTexture.Reset();

                return false;
            }

            mMaskWidth = Width;
            mMaskHeight = Height;
        }

        // 지난 프레임에 합성 입력으로 묶였을 수 있으므로 깊이 타깃으로 쓰기 전에 풉니다
        ID3D11ShaderResourceView* Empty[2]{};
        Context->PSSetShaderResources(0, 2, Empty);

        Context->ClearDepthStencilView(mMaskDepthView.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
        Context->OMSetRenderTargets(0, nullptr, mMaskDepthView.Get());
        Context->OMSetDepthStencilState(mMaskDepthState.Get(), 0);
        Context->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFFu);
        Context->RSSetViewports(1, &Viewport);
        Context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        return true;
    }

    Uint32 Renderer::FPlayerOutlinePass::Composite(ID3D11DeviceContext* Context, ID3D11RenderTargetView* Output, ID3D11ShaderResourceView* SceneDepth, const D3D11_VIEWPORT& Viewport) {
        if (!IsReady() || mMaskResource == nullptr || Output == nullptr || SceneDepth == nullptr) {
            return 0;
        }

        // 1080p 기준 3픽셀 두께. 해상도에 비례하되 2~6픽셀로 자릅니다
        const float Thickness{std::clamp(Viewport.Height / 360.0f, 2.0f, 6.0f)};

        FConstants Constants{};
        Constants.mOutlineColor = {1.0f, 0.82f, 0.18f, 1.0f};
        Constants.mOccludedColor = {1.0f, 0.82f, 0.18f, 0.45f};
        Constants.mParameters = {Thickness, 0.00002f, 0.0f, 0.0f};
        mConstants.Update(Context, Constants);

        Context->OMSetRenderTargets(1, &Output, nullptr);
        Context->OMSetDepthStencilState(mNoDepthState.Get(), 0);
        Context->OMSetBlendState(mBlend.Get(), nullptr, 0xFFFFFFFFu);
        Context->RSSetState(mRasterizer.Get());
        Context->RSSetViewports(1, &Viewport);
        Context->IASetInputLayout(nullptr);
        Context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        Context->VSSetShader(mVertexShader.Get(), nullptr, 0);
        Context->PSSetShader(mPixelShader.Get(), nullptr, 0);
        mConstants.Bind(Context, RenderCore::EShaderStage::Pixel, 0);

        ID3D11ShaderResourceView* Inputs[2]{mMaskResource.Get(), SceneDepth};
        Context->PSSetShaderResources(0, 2, Inputs);
        Context->Draw(3, 0);

        // 장면 깊이는 바로 다음에 깊이 타깃으로 다시 묶이므로 입력에서 풉니다
        ID3D11ShaderResourceView* Empty[2]{};
        Context->PSSetShaderResources(0, 2, Empty);
        Context->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFFu);

        return 1;
    }

    void Renderer::FPlayerOutlinePass::Reset() {
        mMaskResource.Reset();
        mMaskDepthView.Reset();
        mMaskTexture.Reset();
        mMaskWidth = 0;
        mMaskHeight = 0;
        mMaskDepthState.Reset();
        mNoDepthState.Reset();
        mBlend.Reset();
        mRasterizer.Reset();
        mVertexShader.Reset();
        mPixelShader.Reset();
        mConstants.Reset();
    }

}
