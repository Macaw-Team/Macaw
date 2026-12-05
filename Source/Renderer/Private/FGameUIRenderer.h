#pragma once

#include "Core/Math/FVector2.h"
#include "Core/Math/FVector4.h"
#include "Core/Types.h"
#include "RenderCore/TConstantBuffer.h"

#include <d3d11.h>
#include <wrl/client.h>
#include <memory>
#include <span>

namespace Asset {
	class UTexture2D;
}

namespace Engine {
	struct FWidgetDrawCommand;
	struct FWidgetDrawList;
}

namespace Renderer {

	class FTextRenderer;

	// 스크린 공간 게임 UI 드로우 리스트를 그래픽스 파이프라인으로 출력하는 렌더러
	class FGameUIRenderer {
	private:
		struct FGameUIConstants {
			// x,y: 사각형 중심(px), z,w: 회전 각도의 cos, sin
			FVector4 mRectTransform{};
			// x,y: 뷰포트 크기(px)
			FVector4 mViewportSize{};
			FVector4 mUVRect{};
			FVector4 mColor{};
			// x: 텍스처 사용, y: 그라데이션 종류(0 없음, 1 방사형, 2 선형), z: 그라데이션 시작 구간(0~1)
			FVector4 mOptions{};
			// x,y: 사각형 픽셀 크기, z: 모서리 반지름(px), w: 외곽선 두께(px)
			FVector4 mShape{};
			FVector4 mOutlineColor{};
			// 그라데이션 끝 색
			FVector4 mGradientColor{};
		};

		struct FGameUIBlurConstants {
			FVector4 mSourceTexel{};
			FVector4 mBlurParams{};
		};

	public:
		FGameUIRenderer();
		~FGameUIRenderer();

	public:
		bool Initialize(ID3D11Device* Device);
		bool CreateShaders(ID3D11Device* Device, std::span<const Uint8> VertexCode, std::span<const Uint8> PixelCode);
		bool CreateBlurShaders(ID3D11Device* Device, std::span<const Uint8> VertexCode, std::span<const Uint8> DownsampleCode, std::span<const Uint8> GaussianCode);
		// TargetColor는 UI를 그리는 컬러 타깃이며 배경 흐림이 읽는다. nullptr이면 배경 흐림을 건너뛴다
		Uint32 Render(ID3D11Device* Device, ID3D11DeviceContext* Context, const Engine::FWidgetDrawList& DrawList, const FVector2& ViewportSize, Asset::UTexture2D* TargetColor, Renderer::FTextRenderer* TextRenderer, ID3D11BlendState* BlendState, ID3D11DepthStencilState* DepthDisabledState);
		std::size_t GetResourceBytes() const;

	private:
		// 1/4 해상도 흐림 텍스처를 타깃 크기에 맞춰 준비한다
		bool PrepareBlurTargets(ID3D11Device* Device, Uint32 Width, Uint32 Height);
		// TargetColor를 흐려 mBlurTargets[0]에 남긴다. 끝나면 TargetColor를 다시 출력 타깃으로 묶는다
		bool RenderBackgroundBlur(ID3D11Device* Device, ID3D11DeviceContext* Context, const Engine::FWidgetDrawCommand& Command, Asset::UTexture2D& TargetColor, const FVector2& ViewportSize, Uint32& InOutDrawCalls);

	private:
		RenderCore::TConstantBuffer<FGameUIBlurConstants> mBlurConstants{};
		Microsoft::WRL::ComPtr<ID3D11VertexShader> mBlurVertexShader{};
		Microsoft::WRL::ComPtr<ID3D11PixelShader> mDownsamplePixelShader{};
		Microsoft::WRL::ComPtr<ID3D11PixelShader> mGaussianPixelShader{};
		// [0]: 축소·세로 흐림 결과, [1]: 가로 흐림 중간 결과
		std::unique_ptr<Asset::UTexture2D> mBlurTargets[2]{};

		RenderCore::TConstantBuffer<FGameUIConstants> mConstants{};
		Microsoft::WRL::ComPtr<ID3D11VertexShader> mVertexShader{};
		Microsoft::WRL::ComPtr<ID3D11PixelShader> mPixelShader{};
		Microsoft::WRL::ComPtr<ID3D11SamplerState> mSampler{};
		Microsoft::WRL::ComPtr<ID3D11RasterizerState> mRasterizer{};
	};

}
