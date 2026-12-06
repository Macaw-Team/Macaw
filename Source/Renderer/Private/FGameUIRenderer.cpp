#include "FGameUIRenderer.h"
#include "FTextRenderer.h"
#include "Asset/UTexture2D.h"
#include "Core/Math/FVector2.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/FDrawText.h"
#include "Engine/UI/FWidgetDrawList.h"

#include <algorithm>
#include <cmath>

namespace Renderer {

	FGameUIRenderer::FGameUIRenderer() = default;

	FGameUIRenderer::~FGameUIRenderer() = default;

	bool FGameUIRenderer::Initialize(ID3D11Device* Device) {
		if (Device == nullptr) {
			return false;
		}

		D3D11_SAMPLER_DESC Sampler{};
		Sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
		Sampler.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
		Sampler.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
		Sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
		Sampler.MaxLOD = D3D11_FLOAT32_MAX;

		D3D11_RASTERIZER_DESC Rasterizer{};
		Rasterizer.FillMode = D3D11_FILL_SOLID;
		Rasterizer.CullMode = D3D11_CULL_NONE;
		Rasterizer.DepthClipEnable = false;

		Core::FString Error{};

		return mConstants.Create(Device, Error) && mBlurConstants.Create(Device, Error) && SUCCEEDED(Device->CreateSamplerState(&Sampler, mSampler.GetAddressOf())) && SUCCEEDED(Device->CreateRasterizerState(&Rasterizer, mRasterizer.GetAddressOf()));
	}

	bool FGameUIRenderer::CreateShaders(ID3D11Device* Device, std::span<const Uint8> VertexCode, std::span<const Uint8> PixelCode) {
		if (Device == nullptr) {
			return false;
		}

		Microsoft::WRL::ComPtr<ID3D11VertexShader> Vertex{};
		Microsoft::WRL::ComPtr<ID3D11PixelShader> Pixel{};

		if (FAILED(Device->CreateVertexShader(VertexCode.data(), VertexCode.size(), nullptr, Vertex.GetAddressOf())) || FAILED(Device->CreatePixelShader(PixelCode.data(), PixelCode.size(), nullptr, Pixel.GetAddressOf()))) {
			return false;
		}

		mVertexShader = std::move(Vertex);
		mPixelShader = std::move(Pixel);

		return true;
	}

	bool FGameUIRenderer::CreateBlurShaders(ID3D11Device* Device, std::span<const Uint8> VertexCode, std::span<const Uint8> DownsampleCode, std::span<const Uint8> GaussianCode) {
		if (Device == nullptr) {
			return false;
		}

		Microsoft::WRL::ComPtr<ID3D11VertexShader> Vertex{};
		Microsoft::WRL::ComPtr<ID3D11PixelShader> Downsample{};
		Microsoft::WRL::ComPtr<ID3D11PixelShader> Gaussian{};

		if (FAILED(Device->CreateVertexShader(VertexCode.data(), VertexCode.size(), nullptr, Vertex.GetAddressOf())) || FAILED(Device->CreatePixelShader(DownsampleCode.data(), DownsampleCode.size(), nullptr, Downsample.GetAddressOf())) || FAILED(Device->CreatePixelShader(GaussianCode.data(), GaussianCode.size(), nullptr, Gaussian.GetAddressOf()))) {
			return false;
		}

		mBlurVertexShader = std::move(Vertex);
		mDownsamplePixelShader = std::move(Downsample);
		mGaussianPixelShader = std::move(Gaussian);

		return true;
	}

	bool FGameUIRenderer::PrepareBlurTargets(ID3D11Device* Device, Uint32 Width, Uint32 Height) {
		if (Device == nullptr || Width == 0u || Height == 0u) {
			return false;
		}

		if (mBlurTargets[0] != nullptr && mBlurTargets[0]->GetSizeX() == Width && mBlurTargets[0]->GetSizeY() == Height) {
			return true;
		}

		const Asset::ETextureUsage Usage{Asset::ETextureUsage::ShaderResource | Asset::ETextureUsage::RenderTarget};

		for (auto& Target : mBlurTargets) {
			std::unique_ptr<Asset::UTexture2D> Texture{CoreUObject::NewObject<Asset::UTexture2D>()};

			if (Texture == nullptr || !Texture->Configure(Width, Height, Asset::ETextureFormat::RGBA8, Usage) || !Texture->CreateResources(Device)) {
				mBlurTargets[0].reset();
				mBlurTargets[1].reset();

				return false;
			}

			Target = std::move(Texture);
		}

		return true;
	}

	bool FGameUIRenderer::RenderBackgroundBlur(ID3D11Device* Device, ID3D11DeviceContext* Context, const Engine::FWidgetDrawCommand& Command, Asset::UTexture2D& TargetColor, const FVector2& ViewportSize, Uint32& InOutDrawCalls) {
		// 1/4 해상도에서 흐리므로 표준편차도 1/4로 줄인다. 탭은 한쪽 최대 MaxTaps개이며 넘치면 탭 간격을 넓힌다
		constexpr float DownsampleFactor{4.0f};
		constexpr float MaxTaps{24.0f};

		if (mBlurVertexShader == nullptr || mDownsamplePixelShader == nullptr || mGaussianPixelShader == nullptr || TargetColor.GetShaderResourceView() == nullptr || TargetColor.GetRenderTargetView() == nullptr) {
			return false;
		}

		const Uint32 SourceWidth{TargetColor.GetSizeX()};
		const Uint32 SourceHeight{TargetColor.GetSizeY()};
		const Uint32 BlurWidth{std::max<Uint32>((SourceWidth + 3u) / 4u, 1u)};
		const Uint32 BlurHeight{std::max<Uint32>((SourceHeight + 3u) / 4u, 1u)};

		if (!PrepareBlurTargets(Device, BlurWidth, BlurHeight)) {
			return false;
		}

		const float Sigma{std::max(Command.mBlurStrength / DownsampleFactor, 0.01f)};
		const float Reach{std::ceil(3.0f * Sigma)};
		const float Radius{std::min(Reach, MaxTaps)};
		const float Step{Reach / std::max(Radius, 1.0f)};

		ID3D11ShaderResourceView* NullSRV{};
		ID3D11SamplerState* Sampler{mSampler.Get()};
		const D3D11_VIEWPORT BlurViewport{0.0f, 0.0f, static_cast<float>(BlurWidth), static_cast<float>(BlurHeight), 0.0f, 1.0f};

		Context->IASetInputLayout(nullptr);
		Context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		Context->VSSetShader(mBlurVertexShader.Get(), nullptr, 0u);
		Context->PSSetSamplers(0u, 1u, &Sampler);
		Context->RSSetState(mRasterizer.Get());
		Context->RSSetViewports(1u, &BlurViewport);
		Context->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFFu);

		const auto RunPass = [&](ID3D11PixelShader* Shader, Asset::UTexture2D& Source, Asset::UTexture2D& Destination, const FGameUIBlurConstants& Constants) {
			ID3D11RenderTargetView* Output{Destination.GetRenderTargetView()};
			ID3D11ShaderResourceView* Input{Source.GetShaderResourceView()};

			Context->PSSetShaderResources(0u, 1u, &NullSRV);
			Context->OMSetRenderTargets(1u, &Output, nullptr);
			mBlurConstants.Update(Context, Constants);
			mBlurConstants.Bind(Context, RenderCore::EShaderStage::Pixel, 0u);
			Context->PSSetShader(Shader, nullptr, 0u);
			Context->PSSetShaderResources(0u, 1u, &Input);
			Context->Draw(3u, 0u);
			++InOutDrawCalls;
		};

		const FVector4 SourceTexel{1.0f / static_cast<float>(SourceWidth), 1.0f / static_cast<float>(SourceHeight), 0.0f, 0.0f};
		const FVector4 BlurTexel{1.0f / static_cast<float>(BlurWidth), 1.0f / static_cast<float>(BlurHeight), Radius, Step};

		// 출력 타깃을 풀고 원본을 읽어 1/4로 줄인 뒤 가로·세로 순으로 흐린다
		Context->OMSetRenderTargets(0u, nullptr, nullptr);
		RunPass(mDownsamplePixelShader.Get(), TargetColor, *mBlurTargets[0], {SourceTexel, {}});
		RunPass(mGaussianPixelShader.Get(), *mBlurTargets[0], *mBlurTargets[1], {BlurTexel, {1.0f, 0.0f, Sigma, 0.0f}});
		RunPass(mGaussianPixelShader.Get(), *mBlurTargets[1], *mBlurTargets[0], {BlurTexel, {0.0f, 1.0f, Sigma, 0.0f}});

		// UI 출력 상태로 되돌린다
		ID3D11RenderTargetView* UITarget{TargetColor.GetRenderTargetView()};
		const D3D11_VIEWPORT FullViewport{0.0f, 0.0f, ViewportSize.x, ViewportSize.y, 0.0f, 1.0f};
		Context->PSSetShaderResources(0u, 1u, &NullSRV);
		Context->OMSetRenderTargets(1u, &UITarget, nullptr);
		Context->RSSetViewports(1u, &FullViewport);

		return true;
	}

	Uint32 FGameUIRenderer::Render(ID3D11Device* Device, ID3D11DeviceContext* Context, const Engine::FWidgetDrawList& DrawList, const FVector2& ViewportSize, Asset::UTexture2D* TargetColor, Renderer::FTextRenderer* TextRenderer, ID3D11BlendState* BlendState, ID3D11DepthStencilState* DepthDisabledState) {
		if (Context == nullptr || DrawList.IsEmpty() || ViewportSize.x <= 0.0f || ViewportSize.y <= 0.0f) {
			return 0u;
		}

		// 이전 후처리나 그림자 패스의 뷰포트 상태와 무관하게 전체 화면 뷰포트를 명시적으로 바인딩
		const D3D11_VIEWPORT FullViewport{0.0f, 0.0f, ViewportSize.x, ViewportSize.y, 0.0f, 1.0f};
		Context->RSSetViewports(1u, &FullViewport);
		Context->RSSetScissorRects(0u, nullptr);

		const float BlendFactor[4]{0.0f, 0.0f, 0.0f, 0.0f};
		Uint32 DrawCalls{};

		for (const auto& Command : DrawList.GetCommands()) {
			if (Command.mType == Engine::EWidgetDrawCommandType::Text) {
				if (TextRenderer == nullptr || Command.mText.empty()) {
					continue;
				}

				Context->OMSetBlendState(BlendState, BlendFactor, 0xFFFFFFFFu);
				Context->OMSetDepthStencilState(DepthDisabledState, 0u);
				Context->RSSetState(mRasterizer.Get());

				FVector2 BoundsMin{};
				FVector2 BoundsMax{};
				const bool HasBounds{TextRenderer->GetBounds(Command.mText, BoundsMin, BoundsMax)};
				const float TextWidth{HasBounds ? (BoundsMax.x - BoundsMin.x) * Command.mFontSize : 0.0f};
				const float TextHeight{HasBounds ? (BoundsMax.y - BoundsMin.y) * Command.mFontSize : Command.mFontSize};
				const float OffsetX{HasBounds ? -BoundsMin.x * Command.mFontSize : 0.0f};
				const float OffsetY{HasBounds ? BoundsMax.y * Command.mFontSize : Command.mFontSize * 0.8f};

				float PosX{Command.mRect.mX + OffsetX};
				float PosY{Command.mRect.mY + OffsetY};

				if (Command.mHorizontalAlignment == Engine::EWidgetHorizontalAlignment::Center) {
					PosX = Command.mRect.mX + (Command.mRect.mWidth - TextWidth) * 0.5f + OffsetX;
				} else if (Command.mHorizontalAlignment == Engine::EWidgetHorizontalAlignment::Right) {
					PosX = Command.mRect.mX + Command.mRect.mWidth - TextWidth + OffsetX;
				}

				if (Command.mVerticalAlignment == Engine::EWidgetVerticalAlignment::Center) {
					PosY = Command.mRect.mY + (Command.mRect.mHeight - TextHeight) * 0.5f + OffsetY;
				} else if (Command.mVerticalAlignment == Engine::EWidgetVerticalAlignment::Bottom) {
					PosY = Command.mRect.mY + Command.mRect.mHeight - TextHeight + OffsetY;
				}

				Engine::FDrawText DrawText{};
				DrawText.mText = Command.mText;
				DrawText.mPosition = {PosX, PosY, 0.0f};
				DrawText.mScale = {1.0f, 1.0f};
				DrawText.mSize = Command.mFontSize;
				DrawText.mColor = Command.mColor;
				DrawText.mScreenSpace = true;

				if (TextRenderer->DrawScreenSpace(Context, DrawText, ViewportSize)) {
					++DrawCalls;
				}

				continue;
			}

			if (mVertexShader == nullptr || mPixelShader == nullptr) {
				continue;
			}

			ID3D11ShaderResourceView* TextureSRV{};
			bool UseTexture{};
			// sRGB 뷰로 읽으면 선형값이 나온다. UI는 색을 sRGB 값 그대로 UNORM 타깃에 쓰므로 셰이더에서 sRGB로 되돌린다
			bool TextureIsSRGB{};
			FVector4 UVRect{Command.mUVRect};

			if (Command.mType == Engine::EWidgetDrawCommandType::BackgroundBlur) {
				if (TargetColor == nullptr || !RenderBackgroundBlur(Device, Context, Command, *TargetColor, ViewportSize, DrawCalls)) {
					continue;
				}

				// 흐린 화면에서 위젯 영역에 해당하는 부분을 그대로 옮겨 그린다
				TextureSRV = mBlurTargets[0]->GetShaderResourceView();
				UseTexture = true;
				UVRect = {Command.mRect.mX / ViewportSize.x, Command.mRect.mY / ViewportSize.y, (Command.mRect.mX + Command.mRect.mWidth) / ViewportSize.x, (Command.mRect.mY + Command.mRect.mHeight) / ViewportSize.y};
			} else if (Command.mType == Engine::EWidgetDrawCommandType::TexturedRect && Command.mTexture != nullptr) {
				if (Command.mTexture->GetShaderResourceView() == nullptr && Device != nullptr) {
					Command.mTexture->CreateResources(Device);
				}

				TextureSRV = Command.mTexture->GetShaderResourceView();
				UseTexture = TextureSRV != nullptr;

				if (UseTexture) {
					D3D11_SHADER_RESOURCE_VIEW_DESC ViewDescription{};
					TextureSRV->GetDesc(&ViewDescription);
					TextureIsSRGB = ViewDescription.Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || ViewDescription.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB ||
						ViewDescription.Format == DXGI_FORMAT_B8G8R8X8_UNORM_SRGB || ViewDescription.Format == DXGI_FORMAT_BC1_UNORM_SRGB ||
						ViewDescription.Format == DXGI_FORMAT_BC2_UNORM_SRGB || ViewDescription.Format == DXGI_FORMAT_BC3_UNORM_SRGB ||
						ViewDescription.Format == DXGI_FORMAT_BC7_UNORM_SRGB;
				}
			}

			const Engine::FWidgetRectStyle& Style{Command.mRectStyle};
			// 배경 흐림은 화면을 사각형 그대로 옮겨 그리므로 돌리지 않는다
			const bool CanRotate{Command.mType != Engine::EWidgetDrawCommandType::BackgroundBlur && std::isfinite(Style.mRotation)};
			const float Rotation{CanRotate ? Style.mRotation : 0.0f};

			float GradientType{};

			if (Style.mGradientType == Engine::EWidgetGradientType::Radial) {
				GradientType = 1.0f;
			} else if (Style.mGradientType == Engine::EWidgetGradientType::Linear) {
				GradientType = 2.0f;
			}

			const float GradientStart{std::isfinite(Style.mGradientStart) ? std::clamp(Style.mGradientStart, 0.0f, 0.999f) : 0.0f};

			FGameUIConstants Constants{};
			Constants.mRectTransform = {Command.mRect.mX + Command.mRect.mWidth * 0.5f, Command.mRect.mY + Command.mRect.mHeight * 0.5f, std::cos(Rotation), std::sin(Rotation)};
			Constants.mViewportSize = {ViewportSize.x, ViewportSize.y, 0.0f, 0.0f};
			Constants.mUVRect = UVRect;
			Constants.mColor = Command.mColor;
			Constants.mOptions = {UseTexture ? 1.0f : 0.0f, GradientType, GradientStart, TextureIsSRGB ? 1.0f : 0.0f};
			Constants.mGradientColor = Style.mGradientColor;

			const float MaxRadius{0.5f * std::min(Command.mRect.mWidth, Command.mRect.mHeight)};
			const float CornerRadius{std::isfinite(Style.mCornerRadius) ? std::clamp(Style.mCornerRadius, 0.0f, MaxRadius) : 0.0f};
			const float OutlineThickness{Style.HasVisibleOutline() && std::isfinite(Style.mOutlineThickness) ? Style.mOutlineThickness : 0.0f};
			Constants.mShape = {Command.mRect.mWidth, Command.mRect.mHeight, CornerRadius, OutlineThickness};
			Constants.mOutlineColor = Style.mOutlineColor;

			mConstants.Update(Context, Constants);
			mConstants.Bind(Context, RenderCore::EShaderStage::Vertex | RenderCore::EShaderStage::Pixel, 0u);

			ID3D11SamplerState* Sampler{mSampler.Get()};

			Context->IASetInputLayout(nullptr);
			Context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
			Context->VSSetShader(mVertexShader.Get(), nullptr, 0u);
			Context->PSSetShader(mPixelShader.Get(), nullptr, 0u);
			Context->PSSetSamplers(0u, 1u, &Sampler);
			Context->PSSetShaderResources(0u, 1u, &TextureSRV);
			Context->RSSetState(mRasterizer.Get());
			Context->OMSetBlendState(BlendState, BlendFactor, 0xFFFFFFFFu);
			Context->OMSetDepthStencilState(DepthDisabledState, 0u);

			Context->Draw(4u, 0u);
			++DrawCalls;

			ID3D11ShaderResourceView* NullSRV{};
			Context->PSSetShaderResources(0u, 1u, &NullSRV);
		}

		return DrawCalls;
	}

	std::size_t FGameUIRenderer::GetResourceBytes() const {
		std::size_t Bytes{sizeof(FGameUIConstants) + sizeof(FGameUIBlurConstants)};

		for (const auto& Target : mBlurTargets) {
			if (Target != nullptr) {
				Bytes += static_cast<std::size_t>(Target->GetSizeX()) * Target->GetSizeY() * 4u;
			}
		}

		return Bytes;
	}

}
