#include "Engine/UI/USlider.h"

#include <algorithm>
#include <cmath>

namespace Engine {

	namespace {
		FVector4 WithOpacity(const FVector4& Color, float Opacity) {
			return FVector4{Color.x, Color.y, Color.z, Color.w * Opacity};
		}
	}

	USlider::USlider() = default;

	USlider::~USlider() = default;

	float USlider::GetValue() const {
		return mValue;
	}

	bool USlider::SetValue(float Value) {
		if (!std::isfinite(Value)) {
			return false;
		}

		mValue = std::clamp(Value, 0.0f, 1.0f);

		return true;
	}

	USlider::FOnValueChangedDelegate& USlider::GetOnValueChanged() {
		return mOnValueChanged;
	}

	USlider::FOnSliderEventDelegate& USlider::GetOnHovered() {
		return mOnHovered;
	}

	USlider::FOnSliderEventDelegate& USlider::GetOnUnhovered() {
		return mOnUnhovered;
	}

	USlider::FOnSliderEventDelegate& USlider::GetOnDragStarted() {
		return mOnDragStarted;
	}

	USlider::FOnSliderEventDelegate& USlider::GetOnDragEnded() {
		return mOnDragEnded;
	}

	bool USlider::IsHovered() const {
		return mHovered;
	}

	bool USlider::IsDragging() const {
		return mDragging;
	}

	const FVector4& USlider::GetTrackColor() const {
		return mTrackColor;
	}

	bool USlider::SetTrackColor(const FVector4& Color) {
		if (!Color.IsFinite()) {
			return false;
		}

		mTrackColor = Color;

		return true;
	}

	const FVector4& USlider::GetFillColor() const {
		return mFillColor;
	}

	bool USlider::SetFillColor(const FVector4& Color) {
		if (!Color.IsFinite()) {
			return false;
		}

		mFillColor = Color;

		return true;
	}

	const FVector4& USlider::GetHandleColor() const {
		return mHandleColor;
	}

	bool USlider::SetHandleColor(const FVector4& Color) {
		if (!Color.IsFinite()) {
			return false;
		}

		mHandleColor = Color;

		return true;
	}

	const FVector4& USlider::GetHandleHoveredColor() const {
		return mHandleHoveredColor;
	}

	bool USlider::SetHandleHoveredColor(const FVector4& Color) {
		if (!Color.IsFinite()) {
			return false;
		}

		mHandleHoveredColor = Color;

		return true;
	}

	float USlider::GetTrackThickness() const {
		return mTrackThickness;
	}

	bool USlider::SetTrackThickness(float Thickness) {
		if (!std::isfinite(Thickness) || Thickness < 0.0f) {
			return false;
		}

		mTrackThickness = Thickness;

		return true;
	}

	float USlider::GetHandleSize() const {
		return mHandleSize;
	}

	bool USlider::SetHandleSize(float Size) {
		if (!std::isfinite(Size) || Size < 0.0f) {
			return false;
		}

		mHandleSize = Size;

		return true;
	}

	void USlider::ComputeTrackSpan(const Engine::FWidgetRect& AllocatedRect, float& OutStartX, float& OutLength) const {
		const float Inset{std::min(mHandleSize * 0.5f, AllocatedRect.mWidth * 0.5f)};

		OutStartX = AllocatedRect.mX + Inset;
		OutLength = std::max(0.0f, AllocatedRect.mWidth - Inset * 2.0f);
	}

	void USlider::CollectDrawCommands(const Engine::FWidgetRect& AllocatedRect, float EffectiveOpacity, Int32 BaseZOrder, Engine::FWidgetDrawList& OutDrawList) const {
		if (!IsRendered()) {
			return;
		}

		const float Opacity{EffectiveOpacity * GetRenderOpacity()};

		if (Opacity <= 0.0001f || AllocatedRect.mWidth <= 0.0f || AllocatedRect.mHeight <= 0.0f) {
			return;
		}

		const Int32 ZOrder{BaseZOrder + GetZOrder()};
		const float CenterY{AllocatedRect.mY + AllocatedRect.mHeight * 0.5f};

		float TrackStartX{};
		float TrackLength{};
		ComputeTrackSpan(AllocatedRect, TrackStartX, TrackLength);

		const float Thickness{std::min(mTrackThickness, AllocatedRect.mHeight)};
		Engine::FWidgetRectStyle TrackStyle{};
		TrackStyle.mCornerRadius = Thickness * 0.5f;

		// 바탕 막대 전체
		if (Thickness > 0.0f && TrackLength > 0.0f && mTrackColor.w > 0.0001f) {
			const Engine::FWidgetRect TrackRect{TrackStartX, CenterY - Thickness * 0.5f, TrackLength, Thickness};
			OutDrawList.AddSolidRect(TrackRect, WithOpacity(mTrackColor, Opacity), ZOrder, TrackStyle);
		}

		// 값만큼 채운 막대. 같은 ZOrder에서 나중에 추가한 명령이 위에 그려진다
		const float FillLength{TrackLength * std::clamp(mValue, 0.0f, 1.0f)};

		if (Thickness > 0.0f && FillLength > 0.0001f && mFillColor.w > 0.0001f) {
			const Engine::FWidgetRect FillRect{TrackStartX, CenterY - Thickness * 0.5f, FillLength, Thickness};
			OutDrawList.AddSolidRect(FillRect, WithOpacity(mFillColor, Opacity), ZOrder, TrackStyle);
		}

		// 값 위치의 원형 손잡이
		const float HandleSize{std::min(mHandleSize, std::min(AllocatedRect.mWidth, AllocatedRect.mHeight))};
		const FVector4& HandleColor{mHovered || mDragging ? mHandleHoveredColor : mHandleColor};

		if (HandleSize > 0.0f && HandleColor.w > 0.0001f) {
			const float HandleCenterX{TrackStartX + FillLength};
			const Engine::FWidgetRect HandleRect{HandleCenterX - HandleSize * 0.5f, CenterY - HandleSize * 0.5f, HandleSize, HandleSize};
			Engine::FWidgetRectStyle HandleStyle{};
			HandleStyle.mCornerRadius = HandleSize * 0.5f;
			OutDrawList.AddSolidRect(HandleRect, WithOpacity(HandleColor, Opacity), ZOrder, HandleStyle);
		}
	}

	bool USlider::HandlePointerMove(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) {
		if (!IsHitTestable()) {
			// 끄는 도중 숨겨지거나 입력이 꺼지면 끌기를 끝낸다
			EndDrag();
			SetHovered(false);

			return false;
		}

		SetHovered(AllocatedRect.Contains(PointerPosition.x, PointerPosition.y));

		if (mDragging) {
			UpdateValueFromPointer(AllocatedRect, PointerPosition.x);

			return true;
		}

		return mHovered;
	}

	bool USlider::HandlePointerDown(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) {
		if (!IsHitTestable() || !AllocatedRect.Contains(PointerPosition.x, PointerPosition.y)) {
			return false;
		}

		if (!mDragging) {
			mDragging = true;
			mOnDragStarted.Broadcast();
		}

		UpdateValueFromPointer(AllocatedRect, PointerPosition.x);

		return true;
	}

	bool USlider::HandlePointerUp(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) {
		if (!mDragging) {
			return false;
		}

		if (IsHitTestable()) {
			UpdateValueFromPointer(AllocatedRect, PointerPosition.x);
		}

		EndDrag();

		return true;
	}

	void USlider::UpdateValueFromPointer(const Engine::FWidgetRect& AllocatedRect, float PointerX) {
		float TrackStartX{};
		float TrackLength{};
		ComputeTrackSpan(AllocatedRect, TrackStartX, TrackLength);

		if (TrackLength <= 0.0f || !std::isfinite(PointerX)) {
			return;
		}

		const float NewValue{std::clamp((PointerX - TrackStartX) / TrackLength, 0.0f, 1.0f)};

		if (NewValue == mValue) {
			return;
		}

		mValue = NewValue;
		mOnValueChanged.Broadcast(mValue);
	}

	void USlider::SetHovered(bool Hovered) {
		if (mHovered == Hovered) {
			return;
		}

		mHovered = Hovered;

		if (mHovered) {
			mOnHovered.Broadcast();
		} else {
			mOnUnhovered.Broadcast();
		}
	}

	void USlider::EndDrag() {
		if (!mDragging) {
			return;
		}

		mDragging = false;
		mOnDragEnded.Broadcast();
	}

}
