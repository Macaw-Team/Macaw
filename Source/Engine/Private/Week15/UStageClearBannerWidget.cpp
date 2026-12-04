#include "Engine/Week15/UStageClearBannerWidget.h"

#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UTextBlock.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Engine {
	namespace {
		// 제 크기일 때 글자 크기(세로 1440 기준 논리 px. HUD가 실제 화면 높이에 맞춰 키운다)
		constexpr float TitleFontSize{140.0f};
		// 등장 시작 크기 배율. 이 배율에서 1배로 줄어든다
		constexpr float StartScale{1.2f};
		// 등장 연출 길이(초)
		constexpr float FadeInSeconds{1.0f};
		// 사라지는 연출 길이(초)
		constexpr float FadeOutSeconds{0.3f};

		constexpr const char* TitleText{"STAGE COMPLETED"};
		const FVector4 TextColor{1.0f, 1.0f, 1.0f, 1.0f};
		// 첫 프레임처럼 긴 프레임이 연출을 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float MaxStepSeconds{1.0f / 30.0f};

		float EaseOutCubic(float Alpha) {
			const float Inverse{1.0f - std::clamp(Alpha, 0.0f, 1.0f)};

			return 1.0f - Inverse * Inverse * Inverse;
		}

		float Progress(float Elapsed, float Duration) {
			return Duration > 0.0f ? std::clamp(Elapsed / Duration, 0.0f, 1.0f) : 1.0f;
		}
	}

	UStageClearBannerWidget::UStageClearBannerWidget() = default;

	UStageClearBannerWidget::~UStageClearBannerWidget() = default;

	void UStageClearBannerWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}

		ApplyLayout();
	}

	void UStageClearBannerWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxStepSeconds) : 0.0f};

		switch (mState) {
			case EState::Showing:
				mShowElapsed += Step;
				break;

			case EState::Hiding:
				mHideElapsed += Step;

				if (mHideElapsed >= FadeOutSeconds) {
					mState = EState::Hidden;
					SetVisibility(Engine::ESlateVisibility::Collapsed);
				}
				break;

			case EState::Hidden:
				return;
		}

		ApplyLayout();
	}

	void UStageClearBannerWidget::Dismiss() {
		if (mState != EState::Showing) {
			return;
		}

		mState = EState::Hiding;
		mHideElapsed = 0.0f;
	}

	void UStageClearBannerWidget::BuildWidgetTree() {
		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("StageClearBannerCanvas");
		Canvas->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Canvas->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		// 화면 전체를 덮는 글자 상자에 가운데 정렬해 크기가 바뀌어도 중앙을 지킨다
		std::unique_ptr<Engine::UTextBlock> Title{CoreUObject::NewObject<Engine::UTextBlock>()};
		Title->SetName("StageClearBannerTitle");
		Title->SetText(TitleText);
		Title->SetColorAndOpacity(TextColor);
		Title->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Center);
		Title->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
		Title->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Title->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mTitle = Title.get();
		mRootCanvas->AddChild(std::move(Title));
	}

	void UStageClearBannerWidget::ApplyLayout() {
		if (mTitle == nullptr) {
			return;
		}

		const float ShowAlpha{EaseOutCubic(Progress(mShowElapsed, FadeInSeconds))};
		const float HideAlpha{mState == EState::Showing ? 0.0f : Progress(mHideElapsed, FadeOutSeconds)};

		const float Scale{StartScale + (1.0f - StartScale) * ShowAlpha};

		mTitle->SetFontSize(TitleFontSize * Scale);
		mTitle->SetRenderOpacity(ShowAlpha * (1.0f - HideAlpha));
	}
}
