#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/UI/UUserWidget.h"

#include "UHeavenFadeWidget.generated.h"

namespace Engine {

	// 화면 전체를 흰빛(살짝 금빛)으로 덮는 위젯(표시 전용, 입력을 받지 않음)
	// 마지막 스테이지에서 천국으로 넘어갈 때(UHeavenTransitionSubsystem) 덮고, 천국 맵(AHeavenDirector)이 걷어 낸다
	UCLASS()
	class UHeavenFadeWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UHeavenFadeWidget();
		~UHeavenFadeWidget() override;

	public:
		// 0(안 보임) ~ 1(완전히 덮음)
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
