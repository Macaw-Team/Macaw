#include "Engine/Week15/UCollapseVignetteWidget.h"

#include "Engine/UI/FWidgetDrawList.h"

#include <algorithm>
#include <cmath>

namespace Engine {

	namespace {
		// 가장자리 색(밝기 0~1)
		constexpr float EdgeRed{0.55f};
		constexpr float EdgeGreen{0.0f};
		constexpr float EdgeBlue{0.0f};
		// 화면 가운데에서 이 비율(0~1)까지는 물들이지 않는다
		constexpr float ClearCenter{0.45f};
	}

	UCollapseVignetteWidget::UCollapseVignetteWidget() = default;

	UCollapseVignetteWidget::~UCollapseVignetteWidget() = default;

	void UCollapseVignetteWidget::SetAmount(float Amount) {
		mAmount = std::isfinite(Amount) ? std::clamp(Amount, 0.0f, 1.0f) : 0.0f;
	}

	float UCollapseVignetteWidget::GetAmount() const {
		return mAmount;
	}

	void UCollapseVignetteWidget::CollectDrawCommands(const Engine::FWidgetRect& AllocatedRect, float EffectiveOpacity, Int32 BaseZOrder, Engine::FWidgetDrawList& OutDrawList) const {
		const float Alpha{mAmount * EffectiveOpacity};

		if (Alpha <= 0.001f) {
			return;
		}

		// 가운데는 투명하고 가장자리로 갈수록 붉어지는 타원 그라데이션 한 장
		Engine::FWidgetRectStyle Style{};
		Style.mGradientType = Engine::EWidgetGradientType::Radial;
		Style.mGradientColor = FVector4{EdgeRed, EdgeGreen, EdgeBlue, Alpha};
		Style.mGradientStart = ClearCenter;

		OutDrawList.AddSolidRect(AllocatedRect, FVector4{EdgeRed, EdgeGreen, EdgeBlue, 0.0f}, BaseZOrder, Style);
	}

	bool UCollapseVignetteWidget::HandlePointerMove(const Engine::FWidgetRect&, const FVector2&) {
		return false;
	}

	bool UCollapseVignetteWidget::HandlePointerDown(const Engine::FWidgetRect&, const FVector2&) {
		return false;
	}

	bool UCollapseVignetteWidget::HandlePointerUp(const Engine::FWidgetRect&, const FVector2&) {
		return false;
	}

}
