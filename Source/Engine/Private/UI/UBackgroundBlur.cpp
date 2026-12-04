#include "Engine/UI/UBackgroundBlur.h"
#include "Engine/UI/FWidgetDrawList.h"

#include <cmath>

namespace Engine {

	UBackgroundBlur::UBackgroundBlur() = default;

	UBackgroundBlur::~UBackgroundBlur() = default;

	float UBackgroundBlur::GetBlurStrength() const {
		return mBlurStrength;
	}

	bool UBackgroundBlur::SetBlurStrength(float Strength) {
		if (!std::isfinite(Strength) || Strength < 0.0f) {
			return false;
		}

		mBlurStrength = Strength;

		return true;
	}

	float UBackgroundBlur::GetCornerRadius() const {
		return mCornerRadius;
	}

	bool UBackgroundBlur::SetCornerRadius(float Radius) {
		if (!std::isfinite(Radius) || Radius < 0.0f) {
			return false;
		}

		mCornerRadius = Radius;

		return true;
	}

	void UBackgroundBlur::CollectDrawCommands(const Engine::FWidgetRect& AllocatedRect, float EffectiveOpacity, Int32 BaseZOrder, Engine::FWidgetDrawList& OutDrawList) const {
		if (!IsRendered()) {
			return;
		}

		Engine::FWidgetRectStyle Style{};
		Style.mCornerRadius = mCornerRadius;

		OutDrawList.AddBackgroundBlur(AllocatedRect, mBlurStrength, EffectiveOpacity * GetRenderOpacity(), BaseZOrder + GetZOrder(), Style);
	}

}
