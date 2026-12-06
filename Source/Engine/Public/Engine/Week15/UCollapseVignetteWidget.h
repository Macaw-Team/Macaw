#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/UI/UUserWidget.h"

#include "UCollapseVignetteWidget.generated.h"

namespace Engine {

	// 화면 가장자리를 붉게 물들이는 위젯(표시 전용, 입력을 받지 않음)
	// ACollapseDirector가 3단계에서 SetAmount로 세기를 넘긴다. 0이면 아무것도 그리지 않는다
	UCLASS()
	class UCollapseVignetteWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UCollapseVignetteWidget();
		~UCollapseVignetteWidget() override;

	public:
		// 0(안 보임) ~ 1(가장 붉음)
		void SetAmount(float Amount);
		float GetAmount() const;

		void CollectDrawCommands(const Engine::FWidgetRect& AllocatedRect, float EffectiveOpacity, Int32 BaseZOrder, Engine::FWidgetDrawList& OutDrawList) const override;
		bool HandlePointerMove(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) override;
		bool HandlePointerDown(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) override;
		bool HandlePointerUp(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) override;

	private:
		float mAmount{};
	};

}
