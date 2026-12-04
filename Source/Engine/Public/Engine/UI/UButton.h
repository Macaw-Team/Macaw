#pragma once

#include "Core/Math/FVector4.h"
#include "Core/ReflectionMacros.h"
#include "CoreUObject/TDelegate.h"
#include "Engine/UI/UWidget.h"

#include <memory>

#include "UButton.generated.h"

namespace Engine {

	// 포인터 호버, 누름, 클릭 이벤트를 처리하는 버튼 위젯
	UCLASS()
	class UButton : public Engine::UWidget {
		GENERATED_BODY()

	public:
		using FOnClickedDelegate = CoreUObject::TDelegate<>;
		using FOnHoverChangedDelegate = CoreUObject::TDelegate<>;

	public:
		UButton();
		~UButton() override;

	public:
		Engine::UWidget* SetContent(std::unique_ptr<Engine::UWidget> Content);
		Engine::UWidget* GetContent() const;

		FOnClickedDelegate& GetOnClicked();
		// 포인터가 버튼 영역에 들어오거나 나갈 때 한 번씩 호출
		FOnHoverChangedDelegate& GetOnHovered();
		FOnHoverChangedDelegate& GetOnUnhovered();

		void SetNormalColor(const FVector4& Color);
		void SetHoveredColor(const FVector4& Color);
		void SetPressedColor(const FVector4& Color);

		bool IsHovered() const;
		bool IsPressed() const;

		void NativeTick(float DeltaTime) override;
		void CollectDrawCommands(const Engine::FWidgetRect& AllocatedRect, float EffectiveOpacity, Int32 BaseZOrder, Engine::FWidgetDrawList& OutDrawList) const override;
		bool HandlePointerMove(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) override;
		bool HandlePointerDown(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) override;
		bool HandlePointerUp(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) override;

	private:
		// 호버 상태를 바꾸고 바뀐 경우에만 호버 이벤트를 알림
		void SetHovered(bool Hovered);

	private:
		std::unique_ptr<Engine::UWidget> mContent{};
		FOnClickedDelegate mOnClicked{};
		FOnHoverChangedDelegate mOnHovered{};
		FOnHoverChangedDelegate mOnUnhovered{};
		FVector4 mNormalColor{0.18f, 0.22f, 0.28f, 0.95f};
		FVector4 mHoveredColor{0.26f, 0.34f, 0.44f, 0.98f};
		FVector4 mPressedColor{0.14f, 0.18f, 0.24f, 1.0f};
		bool mHovered{};
		bool mPressed{};
	};

}
