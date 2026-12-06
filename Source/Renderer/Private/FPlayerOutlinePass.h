/**
 * @file FPlayerOutlinePass.h
 * @brief 플레이어 메시의 외곽선과 가려진 부분 실루엣을 최종 화면에 덧그리는 패스입니다.
 * @ingroup Renderer
 */

#pragma once

#include "Core/Math/FVector4.h"
#include "Core/Types.h"
#include "RenderCore/TConstantBuffer.h"

#include <d3d11.h>
#include <span>
#include <wrl/client.h>

namespace Renderer {

    /**
     * @brief 플레이어 메시의 외곽선과 가려진 부분 실루엣을 그리는 패스입니다.
     * @details 1) 외곽선 대상(프록시 mRenderOutline)만 장면 깊이와 상관없이 전용 깊이 텍스처에 다시 그려 몸 전체 모양(가장 가까운 깊이)을 얻습니다.
     *          2) 후처리가 끝난 화면 위에 전체 화면 삼각형 하나를 그려, 모양 바깥 가장자리에는 외곽선을, 장면 깊이가 더 가까운(벽 뒤에 가려진)
     *             모양 안쪽에는 반투명 실루엣을 섞습니다. 그래서 외곽선은 벽에 가려져도 항상 보입니다.
     * @ingroup Renderer
     */
    class FPlayerOutlinePass {
    private:
        /**
         * @brief PlayerOutline.hlsl의 OutlineConstants(b0)와 같은 배치입니다.
         */
        struct FConstants {
            /** @brief 외곽선 RGB와 불투명도입니다. */
            FVector4 mOutlineColor{};
            /** @brief 가려진 부분 실루엣 RGB와 불투명도입니다. */
            FVector4 mOccludedColor{};
            /** @brief x는 외곽선 두께(픽셀), y는 가려짐 판정 깊이 여유, zw는 예약입니다. */
            FVector4 mParameters{};
        };

        static_assert(sizeof(FConstants) == 48);

    public:
        /**
         * @brief 깊이·혼합·래스터 상태와 상수 버퍼를 만듭니다.
         */
        bool Initialize(ID3D11Device* Device);

        /**
         * @brief 합성용 정점·픽셀 셰이더를 만듭니다. 셰이더가 없으면 패스는 아무것도 그리지 않습니다.
         */
        bool CreateShaders(ID3D11Device* Device, std::span<const Uint8> VertexCode, std::span<const Uint8> PixelCode);

        /**
         * @brief 셰이더가 준비되어 그릴 수 있는지 반환합니다.
         */
        bool IsReady() const;

        /**
         * @brief 화면 크기의 플레이어 깊이 텍스처를 준비해 1(가장 멂)로 지우고 깊이 전용 타깃으로 묶습니다.
         * @return 준비했으면 true이며, 호출자는 이어서 외곽선 대상 메시를 픽셀 셰이더 없이 그립니다.
         */
        bool BeginMask(ID3D11Device* Device, ID3D11DeviceContext* Context, Uint32 Width, Uint32 Height, const D3D11_VIEWPORT& Viewport);

        /**
         * @brief 플레이어 깊이와 장면 깊이를 읽어 외곽선과 가려진 실루엣을 Output에 섞어 그립니다.
         * @param SceneDepth 불투명 패스가 남긴 장면 깊이 SRV입니다.
         * @return 제출한 드로 호출 수입니다.
         */
        Uint32 Composite(ID3D11DeviceContext* Context, ID3D11RenderTargetView* Output, ID3D11ShaderResourceView* SceneDepth, const D3D11_VIEWPORT& Viewport);

        /**
         * @brief GPU 자원을 해제합니다.
         */
        void Reset();

    private:
        Microsoft::WRL::ComPtr<ID3D11Texture2D> mMaskTexture{};
        Microsoft::WRL::ComPtr<ID3D11DepthStencilView> mMaskDepthView{};
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> mMaskResource{};
        Uint32 mMaskWidth{};
        Uint32 mMaskHeight{};

        /** @brief 플레이어끼리만 깊이 비교(가까운 면이 남음)하는 상태입니다. 스텐실은 쓰지 않습니다. */
        Microsoft::WRL::ComPtr<ID3D11DepthStencilState> mMaskDepthState{};
        /** @brief 합성 때 깊이를 보지도 쓰지도 않는 상태입니다. */
        Microsoft::WRL::ComPtr<ID3D11DepthStencilState> mNoDepthState{};
        Microsoft::WRL::ComPtr<ID3D11BlendState> mBlend{};
        Microsoft::WRL::ComPtr<ID3D11RasterizerState> mRasterizer{};
        Microsoft::WRL::ComPtr<ID3D11VertexShader> mVertexShader{};
        Microsoft::WRL::ComPtr<ID3D11PixelShader> mPixelShader{};
        RenderCore::TConstantBuffer<FConstants> mConstants{};
    };

}
