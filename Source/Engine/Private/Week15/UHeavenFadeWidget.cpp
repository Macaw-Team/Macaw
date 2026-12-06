#include "Engine/Week15/UHeavenFadeWidget.h"

#include "Engine/UI/FWidgetDrawList.h"

#include <algorithm>
#include <cmath>

namespace Engine {

	namespace {
		// 덮는 색(밝기 0~1). 순백보다 아주 살짝 따뜻한 흰색이다
		constexpr float FadeRed{1.0f};
		constexpr float FadeGreen{0.985f};
		constexpr float FadeBlue{0.94f};
	}

	UHeavenFadeWidget::UHeavenFadeWidget() = default;

	UHeavenFadeWidget::~UHeavenFadeWidget() = default;

	void UHeavenFadeWidget::SetAmount(float Amount) {
		mAmount = std::isfinite(Amount) ? std::clamp(Amount, 0.0f, 1.0f) : 0.0f;
	}

	float UHeavenFadeWidget::GetAmount() const {
		return mAmount;
	}

	void UHeavenFadeWidget::CollectDrawCommands(const Engine::FWidgetRect& AllocatedRect, float EffectiveOpacity, Int32 BaseZOrder, Engine::FWidgetDrawList& OutDrawList) const {
		const float Alpha{mAmount * EffectiveOpacity};

		if (Alpha <= 0.001f) {
			return;
		}

		// 가장자리부터 차오르는 느낌이 나도록 가운데가 조금 옅은 방사형 그라데이션으로 덮는다. 다 덮이면 한 색이다
		Engine::FWidgetRectStyle Style{};
		Style.mGradientType = Engine::EWidgetGradientType::Radial;
		Style.mGradientColor = FVector4{FadeRed, FadeGreen, FadeBlue, std::min(1.0f, Alpha * 1.25f)};
		Style.mGradientStart = 0.0f;

		OutDrawList.AddSolidRect(AllocatedRect, FVector4{FadeRed, FadeGreen, FadeBlue, Alpha}, BaseZOrder, Style);
	}

	bool UHeavenFadeWidget::HandlePointerMove(const Engine::FWidgetRect&, const FVector2&) {
		return false;
	}

	bool UHeavenFadeWidget::HandlePointerDown(const Engine::FWidgetRect&, const FVector2&) {
		return false;
	}

	bool UHeavenFadeWidget::HandlePointerUp(const Engine::FWidgetRect&, const FVector2&) {
		return false;
	}

}
