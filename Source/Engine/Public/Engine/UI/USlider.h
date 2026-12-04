#pragma once

#include "Core/Math/FVector4.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TDelegate.h"
#include "Engine/UI/UWidget.h"

#include "USlider.generated.h"

namespace Engine {

	// 가로 막대 위의 손잡이를 끌어 0~1 값을 고르는 슬라이더 위젯
	// 막대는 할당 영역의 세로 가운데에 놓이고, 손잡이가 영역 밖으로 나가지 않도록 양 끝을 손잡이 반지름만큼 들인다
	// 영역 어디를 눌러도 그 위치로 값이 옮겨지고, 놓을 때까지 영역 밖에서도 끌기가 이어진다
	UCLASS()
	class USlider : public Engine::UWidget {
		GENERATED_BODY()

	public:
		using FOnValueChangedDelegate = CoreUObject::TDelegate<float>;
		using FOnSliderEventDelegate = CoreUObject::TDelegate<>;

	public:
		USlider();
		~USlider() override;

	public:
		float GetValue() const;
		// 값을 바로 바꾼다. 사용자 입력이 아니므로 OnValueChanged를 알리지 않는다
		bool SetValue(float Value);

		// 끌기로 값이 바뀔 때마다 새 값(0~1)을 알린다
		FOnValueChangedDelegate& GetOnValueChanged();
		// 포인터가 영역에 들어오거나 나갈 때 한 번씩 알린다
		FOnSliderEventDelegate& GetOnHovered();
		FOnSliderEventDelegate& GetOnUnhovered();
		// 누르기 시작할 때와 놓을 때 알린다
		FOnSliderEventDelegate& GetOnDragStarted();
		FOnSliderEventDelegate& GetOnDragEnded();

		bool IsHovered() const;
		bool IsDragging() const;

		const FVector4& GetTrackColor() const;
		bool SetTrackColor(const FVector4& Color);

		const FVector4& GetFillColor() const;
		bool SetFillColor(const FVector4& Color);

		const FVector4& GetHandleColor() const;
		bool SetHandleColor(const FVector4& Color);

		// 호버 중이거나 끄는 중일 때의 손잡이 색
		const FVector4& GetHandleHoveredColor() const;
		bool SetHandleHoveredColor(const FVector4& Color);

		// 막대 두께(픽셀). 끝은 두께의 절반으로 둥글게 그린다
		float GetTrackThickness() const;
		bool SetTrackThickness(float Thickness);

		// 원형 손잡이 지름(픽셀). 0이면 손잡이를 그리지 않는다
		float GetHandleSize() const;
		bool SetHandleSize(float Size);

		void CollectDrawCommands(const Engine::FWidgetRect& AllocatedRect, float EffectiveOpacity, Int32 BaseZOrder, Engine::FWidgetDrawList& OutDrawList) const override;
		bool HandlePointerMove(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) override;
		bool HandlePointerDown(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) override;
		bool HandlePointerUp(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) override;

	private:
		// 막대가 차지하는 가로 구간(손잡이 반지름만큼 들인 영역)의 시작 x와 길이
		void ComputeTrackSpan(const Engine::FWidgetRect& AllocatedRect, float& OutStartX, float& OutLength) const;
		// 포인터 x 위치를 값으로 바꿔 넣고, 바뀌었으면 OnValueChanged를 알린다
		void UpdateValueFromPointer(const Engine::FWidgetRect& AllocatedRect, float PointerX);
		void SetHovered(bool Hovered);
		void EndDrag();

	private:
		UPROPERTY(Edit, Serialize, Category = "Slider", Getter = GetValue, Setter = SetValue)
		float mValue{};

		UPROPERTY(Edit, Serialize, Category = "Appearance", Getter = GetTrackThickness, Setter = SetTrackThickness)
		float mTrackThickness{6.0f};

		UPROPERTY(Edit, Serialize, Category = "Appearance", Getter = GetHandleSize, Setter = SetHandleSize)
		float mHandleSize{20.0f};

		FVector4 mTrackColor{1.0f, 1.0f, 1.0f, 0.25f};
		FVector4 mFillColor{1.0f, 1.0f, 1.0f, 0.85f};
		FVector4 mHandleColor{1.0f, 1.0f, 1.0f, 0.9f};
		FVector4 mHandleHoveredColor{1.0f, 1.0f, 1.0f, 1.0f};

		FOnValueChangedDelegate mOnValueChanged{};
		FOnSliderEventDelegate mOnHovered{};
		FOnSliderEventDelegate mOnUnhovered{};
		FOnSliderEventDelegate mOnDragStarted{};
		FOnSliderEventDelegate mOnDragEnded{};

		bool mHovered{};
		bool mDragging{};
	};

}
