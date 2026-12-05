#include "Engine/UI/UImage.h"
#include "Asset/UTexture2D.h"
#include "CoreUObject/Reflection/Cast.h"

#include <algorithm>
#include <cmath>

namespace Engine {

	UImage::UImage() = default;

	UImage::~UImage() = default;

	const FVector4& UImage::GetColorAndOpacity() const {
		return mColorAndOpacity;
	}

	bool UImage::SetColorAndOpacity(const FVector4& Color) {
		if (!Color.IsFinite()) {
			return false;
		}

		mColorAndOpacity = Color;

		return true;
	}

	Asset::UTexture2D* UImage::GetTexture() const {
		return CoreUObject::Cast<Asset::UTexture2D>(mTexture.Get());
	}

	void UImage::SetTexture(Asset::UTexture2D* Texture) {
		mTexture = Texture;
	}

	const FVector4& UImage::GetUVRect() const {
		return mUVRect;
	}

	void UImage::SetUVRect(const FVector4& UVRect) {
		if (UVRect.IsFinite()) {
			mUVRect = UVRect;
		}
	}

	float UImage::GetCornerRadius() const {
		return mCornerRadius;
	}

	bool UImage::SetCornerRadius(float Radius) {
		if (!std::isfinite(Radius) || Radius < 0.0f) {
			return false;
		}

		mCornerRadius = Radius;

		return true;
	}

	float UImage::GetOutlineThickness() const {
		return mOutlineThickness;
	}

	bool UImage::SetOutlineThickness(float Thickness) {
		if (!std::isfinite(Thickness) || Thickness < 0.0f) {
			return false;
		}

		mOutlineThickness = Thickness;

		return true;
	}

	const FVector4& UImage::GetOutlineColor() const {
		return mOutlineColor;
	}

	bool UImage::SetOutlineColor(const FVector4& Color) {
		if (!Color.IsFinite()) {
			return false;
		}

		mOutlineColor = Color;

		return true;
	}

	float UImage::GetRenderAngle() const {
		return mRenderAngle;
	}

	bool UImage::SetRenderAngle(float Degrees) {
		if (!std::isfinite(Degrees)) {
			return false;
		}

		mRenderAngle = Degrees;

		return true;
	}

	Engine::EWidgetGradientType UImage::GetGradientType() const {
		return mGradientType;
	}

	const FVector4& UImage::GetGradientColor() const {
		return mGradientColor;
	}

	float UImage::GetGradientStart() const {
		return mGradientStart;
	}

	bool UImage::SetGradient(Engine::EWidgetGradientType Type, const FVector4& EndColor, float Start) {
		if (!EndColor.IsFinite() || !std::isfinite(Start)) {
			return false;
		}

		mGradientType = Type;
		mGradientColor = EndColor;
		mGradientStart = std::clamp(Start, 0.0f, 1.0f);

		return true;
	}

	void UImage::ClearGradient() {
		mGradientType = Engine::EWidgetGradientType::None;
	}

	void UImage::CollectDrawCommands(const Engine::FWidgetRect& AllocatedRect, float EffectiveOpacity, Int32 BaseZOrder, Engine::FWidgetDrawList& OutDrawList) const {
		if (!IsRendered()) {
			return;
		}

		const float Opacity{EffectiveOpacity * GetRenderOpacity()};
		const float FinalAlpha{mColorAndOpacity.w * Opacity};

		Engine::FWidgetRectStyle Style{};
		Style.mCornerRadius = mCornerRadius;
		Style.mOutlineThickness = mOutlineThickness;
		Style.mOutlineColor = {mOutlineColor.x, mOutlineColor.y, mOutlineColor.z, mOutlineColor.w * Opacity};
		Style.mRotation = mRenderAngle * 0.017453292f;
		Style.mGradientType = mGradientType;
		Style.mGradientColor = {mGradientColor.x, mGradientColor.y, mGradientColor.z, mGradientColor.w * Opacity};
		Style.mGradientStart = mGradientStart;

		if (FinalAlpha <= 0.0001f && !Style.HasVisibleOutline() && !Style.HasVisibleGradient()) {
			return;
		}

		const FVector4 FinalColor{mColorAndOpacity.x, mColorAndOpacity.y, mColorAndOpacity.z, FinalAlpha};
		const Int32 FinalZOrder{BaseZOrder + GetZOrder()};
		Asset::UTexture2D* Texture{GetTexture()};

		if (Texture != nullptr) {
			OutDrawList.AddTexturedRect(AllocatedRect, Texture, mUVRect, FinalColor, FinalZOrder, Style);
		} else {
			OutDrawList.AddSolidRect(AllocatedRect, FinalColor, FinalZOrder, Style);
		}
	}

}
