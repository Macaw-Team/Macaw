#pragma once

#include "Core/Math/FVector4.h"
#include "Core/Types.h"

#include <algorithm>

namespace Asset {
	class UTexture2D;
}

namespace Engine {

	// 위젯 드로우 커맨드 종류
	enum class EWidgetDrawCommandType : Uint8 {
		SolidRect,
		TexturedRect,
		Text,
		// 지금까지 그려진 화면을 흐리게 해서 사각형 안에 다시 그린다
		BackgroundBlur
	};

	// 사각형 채움 그라데이션 방식
	enum class EWidgetGradientType : Uint8 {
		// 단색
		None,
		// 사각형 중심에서 가장자리로 퍼진다. 가로세로가 다르면 타원으로 퍼진다
		Radial,
		// 사각형 위에서 아래로 바뀐다(회전 전 기준. 회전하면 함께 돈다)
		Linear
	};

	// 텍스트 수평 정렬 방식
	enum class EWidgetHorizontalAlignment : Uint8 {
		Left,
		Center,
		Right
	};

	// 텍스트 수직 정렬 방식
	enum class EWidgetVerticalAlignment : Uint8 {
		Top,
		Center,
		Bottom
	};

	// 화면 픽셀 좌표 사각형
	struct FWidgetRect {
		float mX{};
		float mY{};
		float mWidth{};
		float mHeight{};

		bool Contains(float PointX, float PointY) const {
			return PointX >= mX && PointX <= mX + mWidth && PointY >= mY && PointY <= mY + mHeight;
		}
	};

	// 사각형 드로우 명령의 모양 옵션(둥근 모서리, 안쪽 외곽선)
	// 정사각형에 반지름을 변 길이의 절반으로 주면 원이 된다
	struct FWidgetRectStyle {
		// 모서리 반지름(픽셀). 사각형 짧은 변의 절반으로 제한된다
		float mCornerRadius{};
		// 모양 가장자리 안쪽으로 그리는 외곽선 두께(픽셀). 0이면 외곽선 없음
		float mOutlineThickness{};
		FVector4 mOutlineColor{0.0f, 0.0f, 0.0f, 0.0f};
		// 사각형 중심을 축으로 돌리는 각도(라디안). 화면 아래가 +Y라 양수가 시계 방향이다
		// 그리기만 돌며 포인터 판정은 돌리기 전 사각형 그대로다. 배경 흐림에는 쓰지 않는다
		float mRotation{};
		// 채움 그라데이션. 시작 색은 명령의 색이고, 끝 색이 mGradientColor다
		Engine::EWidgetGradientType mGradientType{Engine::EWidgetGradientType::None};
		FVector4 mGradientColor{0.0f, 0.0f, 0.0f, 0.0f};
		// 시작 색을 그대로 유지하는 구간(0~1). 방사형은 중심에서, 선형은 위에서부터 잰다
		float mGradientStart{};

		bool HasVisibleOutline() const {
			return mOutlineThickness > 0.0f && mOutlineColor.w > 0.0001f;
		}

		bool HasVisibleGradient() const {
			return mGradientType != Engine::EWidgetGradientType::None && mGradientColor.w > 0.0001f;
		}
	};

	// 렌더러로 전달되는 단일 위젯 드로우 명령
	struct FWidgetDrawCommand {
		Engine::EWidgetDrawCommandType mType{Engine::EWidgetDrawCommandType::SolidRect};
		Int32 mZOrder{};
		Uint32 mSequence{};
		Engine::FWidgetRect mRect{};
		FVector4 mColor{1.0f, 1.0f, 1.0f, 1.0f};
		FVector4 mUVRect{0.0f, 0.0f, 1.0f, 1.0f};
		Asset::UTexture2D* mTexture{};
		Engine::FWidgetRectStyle mRectStyle{};
		// BackgroundBlur 가우시안 표준편차(전체 해상도 픽셀)
		float mBlurStrength{};
		Core::FString mText{};
		float mFontSize{24.0f};
		Engine::EWidgetHorizontalAlignment mHorizontalAlignment{Engine::EWidgetHorizontalAlignment::Left};
		Engine::EWidgetVerticalAlignment mVerticalAlignment{Engine::EWidgetVerticalAlignment::Center};
	};

	// 한 프레임의 게임 UI 위젯 드로우 명령 목록
	struct FWidgetDrawList {
		void Clear() {
			mCommands.clear();
			mNextSequence = 0u;
		}

		bool IsEmpty() const {
			return mCommands.empty();
		}

		const Core::TArray<Engine::FWidgetDrawCommand>& GetCommands() const {
			return mCommands;
		}

		void AddSolidRect(const Engine::FWidgetRect& Rect, const FVector4& Color, Int32 ZOrder, const Engine::FWidgetRectStyle& Style = {}) {
			// 채움이 투명해도 외곽선이나 그라데이션 끝 색이 보이면 그린다(링 모양 등)
			if (Rect.mWidth <= 0.0f || Rect.mHeight <= 0.0f || (Color.w <= 0.0001f && !Style.HasVisibleOutline() && !Style.HasVisibleGradient())) {
				return;
			}

			Engine::FWidgetDrawCommand Command{};
			Command.mType = Engine::EWidgetDrawCommandType::SolidRect;
			Command.mZOrder = ZOrder;
			Command.mSequence = mNextSequence++;
			Command.mRect = Rect;
			Command.mColor = Color;
			Command.mRectStyle = Style;
			mCommands.push_back(std::move(Command));
		}

		void AddTexturedRect(const Engine::FWidgetRect& Rect, Asset::UTexture2D* Texture, const FVector4& UVRect, const FVector4& Color, Int32 ZOrder, const Engine::FWidgetRectStyle& Style = {}) {
			if (Rect.mWidth <= 0.0f || Rect.mHeight <= 0.0f || (Color.w <= 0.0001f && !Style.HasVisibleOutline() && !Style.HasVisibleGradient())) {
				return;
			}

			Engine::FWidgetDrawCommand Command{};
			Command.mType = Texture != nullptr ? Engine::EWidgetDrawCommandType::TexturedRect : Engine::EWidgetDrawCommandType::SolidRect;
			Command.mZOrder = ZOrder;
			Command.mSequence = mNextSequence++;
			Command.mRect = Rect;
			Command.mColor = Color;
			Command.mUVRect = UVRect;
			Command.mTexture = Texture;
			Command.mRectStyle = Style;
			mCommands.push_back(std::move(Command));
		}

		// Opacity는 흐린 화면을 원래 화면 위에 섞는 비율이다
		void AddBackgroundBlur(const Engine::FWidgetRect& Rect, float BlurStrength, float Opacity, Int32 ZOrder, const Engine::FWidgetRectStyle& Style = {}) {
			if (Rect.mWidth <= 0.0f || Rect.mHeight <= 0.0f || Opacity <= 0.0001f || !(BlurStrength > 0.0f)) {
				return;
			}

			Engine::FWidgetDrawCommand Command{};
			Command.mType = Engine::EWidgetDrawCommandType::BackgroundBlur;
			Command.mZOrder = ZOrder;
			Command.mSequence = mNextSequence++;
			Command.mRect = Rect;
			Command.mColor = {1.0f, 1.0f, 1.0f, Opacity};
			Command.mBlurStrength = BlurStrength;
			Command.mRectStyle = Style;
			mCommands.push_back(std::move(Command));
		}

		void AddText(const Engine::FWidgetRect& Rect, const Core::FString& Text, float FontSize, const FVector4& Color, Engine::EWidgetHorizontalAlignment HorizontalAlignment, Engine::EWidgetVerticalAlignment VerticalAlignment, Int32 ZOrder) {
			if (Text.empty() || FontSize <= 0.0f || Color.w <= 0.0001f) {
				return;
			}

			Engine::FWidgetDrawCommand Command{};
			Command.mType = Engine::EWidgetDrawCommandType::Text;
			Command.mZOrder = ZOrder;
			Command.mSequence = mNextSequence++;
			Command.mRect = Rect;
			Command.mColor = Color;
			Command.mText = Text;
			Command.mFontSize = FontSize;
			Command.mHorizontalAlignment = HorizontalAlignment;
			Command.mVerticalAlignment = VerticalAlignment;
			mCommands.push_back(std::move(Command));
		}

		Index_t GetCommandCount() const {
			return mCommands.size();
		}

		// FirstIndex부터 끝까지의 명령을 화면 원점 기준으로 Scale배 한다
		// 위치·크기·글자 크기·모서리 반지름·외곽선 두께·흐림 세기가 함께 커진다
		void ScaleCommands(Index_t FirstIndex, float Scale) {
			for (Index_t Index{FirstIndex}; Index < mCommands.size(); ++Index) {
				Engine::FWidgetDrawCommand& Command{mCommands[Index]};
				Command.mRect.mX *= Scale;
				Command.mRect.mY *= Scale;
				Command.mRect.mWidth *= Scale;
				Command.mRect.mHeight *= Scale;
				Command.mFontSize *= Scale;
				Command.mRectStyle.mCornerRadius *= Scale;
				Command.mRectStyle.mOutlineThickness *= Scale;
				Command.mBlurStrength *= Scale;
			}
		}

		void SortByZOrder() {
			std::stable_sort(mCommands.begin(), mCommands.end(), [](const Engine::FWidgetDrawCommand& Left, const Engine::FWidgetDrawCommand& Right) {
				if (Left.mZOrder != Right.mZOrder) {
					return Left.mZOrder < Right.mZOrder;
				}

				return Left.mSequence < Right.mSequence;
			});
		}

	private:
		Core::TArray<Engine::FWidgetDrawCommand> mCommands{};
		Uint32 mNextSequence{};
	};

}
