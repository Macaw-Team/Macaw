#include "Engine/Week15/UStageFailedWidget.h"

#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/AHUD.h"
#include "Engine/UI/UBackgroundBlur.h"
#include "Engine/UI/UButton.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UI/UTextBlock.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/MenuButtonSounds.h"
#include "Engine/Week15/UStageFailSubsystem.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Engine {
	namespace {
		// 글자 크기는 세로 1440 기준 논리 px(HUD가 실제 화면 높이에 맞춰 키운다)
		constexpr float TitleFontSize{160.0f};
		constexpr float SubtitleFontSize{46.0f};
		constexpr float RetryFontSize{56.0f};
		constexpr float HintFontSize{26.0f};

		constexpr const char* TitleText{"FAILED"};
		constexpr const char* SubtitleText{"실패 - 용암을 피하지 못했습니다"};
		constexpr const char* RetryText{"RETRY"};
		constexpr const char* HintText{"R / Enter 로 다시 하기"};

		// 화면 중심 기준 세로 위치와 상자 크기
		constexpr float TitleCenterY{-170.0f};
		constexpr float TitleBoxWidth{2000.0f};
		constexpr float TitleBoxHeight{260.0f};
		constexpr float SubtitleCenterY{-20.0f};
		constexpr float SubtitleBoxWidth{1600.0f};
		constexpr float SubtitleBoxHeight{80.0f};
		constexpr float RetryCenterY{150.0f};
		constexpr float RetryWidth{420.0f};
		constexpr float RetryHeight{100.0f};
		constexpr float HintCenterY{240.0f};
		constexpr float HintBoxHeight{50.0f};

		// 흐림과 붉은 어둡기
		constexpr float BlurStrength{18.0f};
		const FVector4 DimColor{0.16f, 0.02f, 0.01f, 0.55f};

		const FVector4 TitleColor{1.0f, 0.3f, 0.18f, 1.0f};
		const FVector4 SubtitleColor{1.0f, 0.88f, 0.8f, 0.9f};
		const FVector4 RetryTextColor{1.0f, 1.0f, 1.0f, 1.0f};
		const FVector4 HintColor{1.0f, 1.0f, 1.0f, 0.55f};
		const FVector4 RetryNormalColor{0.55f, 0.1f, 0.06f, 0.9f};
		const FVector4 RetryHoveredColor{0.85f, 0.2f, 0.08f, 0.97f};
		const FVector4 RetryPressedColor{0.4f, 0.07f, 0.04f, 1.0f};

		// 등장 연출: 배경, 제목(StartScale에서 1배로), 글·버튼이 차례로 나타나는 시간(초)
		constexpr float BackgroundSeconds{0.5f};
		constexpr float TitleSeconds{0.8f};
		constexpr float StartScale{1.3f};
		constexpr float DetailStartSeconds{0.5f};
		constexpr float DetailSeconds{0.4f};
		// 버튼 호버 때 글자 크기 배율과 전환 시간(초)
		constexpr float HoverScale{1.12f};
		constexpr float HoverDuration{0.1f};
		// 첫 프레임처럼 긴 프레임이 연출을 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float MaxStepSeconds{1.0f / 30.0f};

		constexpr Int32 BlurZOrder{0};
		constexpr Int32 DimZOrder{1};
		constexpr Int32 ContentZOrder{2};

		float EaseOutCubic(float Alpha) {
			const float Inverse{1.0f - std::clamp(Alpha, 0.0f, 1.0f)};

			return 1.0f - Inverse * Inverse * Inverse;
		}

		float RangeProgress(float Elapsed, float Start, float Duration) {
			return Duration > 0.0f ? std::clamp((Elapsed - Start) / Duration, 0.0f, 1.0f) : (Elapsed >= Start ? 1.0f : 0.0f);
		}

		// 화면 가운데를 기준으로 (0, CenterY)에 상자 가운데를 둔다
		void PlaceCentered(Engine::UWidget& Widget, float CenterY, float Width, float Height) {
			Widget.SetAnchors({0.5f, 0.5f}, {0.5f, 0.5f});
			Widget.SetAlignment({0.5f, 0.5f});
			Widget.SetOffsets(0.0f, CenterY, Width, Height);
		}

		Engine::UTextBlock* MakeText(const char* Name, const Core::FString& Text, const FVector4& Color, std::unique_ptr<Engine::UTextBlock>& Out) {
			Out = CoreUObject::NewObject<Engine::UTextBlock>();
			Out->SetName(Name);
			Out->SetText(Text);
			Out->SetColorAndOpacity(Color);
			Out->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Center);
			Out->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
			Out->SetVisibility(Engine::ESlateVisibility::HitTestInvisible);

			return Out.get();
		}
	}

	UStageFailedWidget::UStageFailedWidget() = default;

	UStageFailedWidget::~UStageFailedWidget() = default;

	void UStageFailedWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}

		ApplyLayout(0.0f);
	}

	void UStageFailedWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxStepSeconds) : 0.0f};
		mElapsed += Step;

		ApplyLayout(Step);
	}

	bool UStageFailedWidget::HandlePointerDown(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) {
		Engine::UUserWidget::HandlePointerDown(AllocatedRect, PointerPosition);

		// 떠 있는 동안 버튼 밖 클릭이 아래 위젯으로 새지 않게 막는다
		return true;
	}

	void UStageFailedWidget::SetSubtitle(const Core::FString& Text) {
		mSubtitleText = Text;

		if (mSubtitle != nullptr) {
			mSubtitle->SetText(mSubtitleText.empty() ? Core::FString{SubtitleText} : mSubtitleText);
		}
	}

	bool UStageFailedWidget::IsInteractive() const {
		return !mRetryRequested && mElapsed >= DetailStartSeconds + DetailSeconds;
	}

	void UStageFailedWidget::BuildWidgetTree() {
		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("StageFailedCanvas");
		Canvas->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Canvas->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		std::unique_ptr<Engine::UBackgroundBlur> Blur{CoreUObject::NewObject<Engine::UBackgroundBlur>()};
		Blur->SetName("StageFailedBlur");
		Blur->SetBlurStrength(BlurStrength);
		Blur->SetZOrder(BlurZOrder);
		Blur->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Blur->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		Blur->SetVisibility(Engine::ESlateVisibility::HitTestInvisible);
		mBlur = Blur.get();
		mRootCanvas->AddChild(std::move(Blur));

		std::unique_ptr<Engine::UImage> Dim{CoreUObject::NewObject<Engine::UImage>()};
		Dim->SetName("StageFailedDim");
		Dim->SetColorAndOpacity(DimColor);
		Dim->SetZOrder(DimZOrder);
		Dim->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Dim->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		Dim->SetVisibility(Engine::ESlateVisibility::HitTestInvisible);
		mDim = Dim.get();
		mRootCanvas->AddChild(std::move(Dim));

		std::unique_ptr<Engine::UTextBlock> Title{};
		mTitle = MakeText("StageFailedTitle", TitleText, TitleColor, Title);
		mTitle->SetZOrder(ContentZOrder);
		PlaceCentered(*mTitle, TitleCenterY, TitleBoxWidth, TitleBoxHeight);
		mRootCanvas->AddChild(std::move(Title));

		std::unique_ptr<Engine::UTextBlock> Subtitle{};
		mSubtitle = MakeText("StageFailedSubtitle", mSubtitleText.empty() ? Core::FString{SubtitleText} : mSubtitleText, SubtitleColor, Subtitle);
		mSubtitle->SetFontSize(SubtitleFontSize);
		mSubtitle->SetZOrder(ContentZOrder);
		PlaceCentered(*mSubtitle, SubtitleCenterY, SubtitleBoxWidth, SubtitleBoxHeight);
		mRootCanvas->AddChild(std::move(Subtitle));

		std::unique_ptr<Engine::UTextBlock> RetryLabel{};
		MakeText("StageFailedRetryLabel", RetryText, RetryTextColor, RetryLabel);
		RetryLabel->SetFontSize(RetryFontSize);
		RetryLabel->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		RetryLabel->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);

		std::unique_ptr<Engine::UButton> Button{CoreUObject::NewObject<Engine::UButton>()};
		Button->SetName("StageFailedRetryButton");
		Button->SetNormalColor(RetryNormalColor);
		Button->SetHoveredColor(RetryHoveredColor);
		Button->SetPressedColor(RetryPressedColor);
		Button->SetZOrder(ContentZOrder);
		PlaceCentered(*Button, RetryCenterY, RetryWidth, RetryHeight);

		// 버튼은 이 위젯 트리가 소유하므로 구독이 위젯보다 오래 남지 않는다
		Button->GetOnHovered().Add([this]() {
			mHoverTarget = true;
		});
		Button->GetOnUnhovered().Add([this]() {
			mHoverTarget = false;
		});
		Button->GetOnClicked().AddDynamic(this, &UStageFailedWidget::HandleRetryClicked);
		BindMenuButtonSounds(*Button, *this);

		mRetryLabel = static_cast<Engine::UTextBlock*>(Button->SetContent(std::move(RetryLabel)));
		mRetryButton = Button.get();
		mRootCanvas->AddChild(std::move(Button));

		std::unique_ptr<Engine::UTextBlock> Hint{};
		mHint = MakeText("StageFailedHint", HintText, HintColor, Hint);
		mHint->SetFontSize(HintFontSize);
		mHint->SetZOrder(ContentZOrder);
		PlaceCentered(*mHint, HintCenterY, SubtitleBoxWidth, HintBoxHeight);
		mRootCanvas->AddChild(std::move(Hint));
	}

	void UStageFailedWidget::ApplyLayout(float DeltaTime) {
		if (mTitle == nullptr) {
			return;
		}

		const float BackgroundAlpha{EaseOutCubic(RangeProgress(mElapsed, 0.0f, BackgroundSeconds))};
		const float TitleAlpha{EaseOutCubic(RangeProgress(mElapsed, 0.0f, TitleSeconds))};
		const float DetailAlpha{EaseOutCubic(RangeProgress(mElapsed, DetailStartSeconds, DetailSeconds))};

		if (mBlur != nullptr) {
			mBlur->SetRenderOpacity(BackgroundAlpha);
		}

		if (mDim != nullptr) {
			mDim->SetRenderOpacity(BackgroundAlpha);
		}

		mTitle->SetFontSize(TitleFontSize * (StartScale + (1.0f - StartScale) * TitleAlpha));
		mTitle->SetRenderOpacity(TitleAlpha);

		if (mSubtitle != nullptr) {
			mSubtitle->SetRenderOpacity(DetailAlpha);
		}

		if (mHint != nullptr) {
			mHint->SetRenderOpacity(DetailAlpha);
		}

		if (mRetryButton != nullptr) {
			mRetryButton->SetRenderOpacity(DetailAlpha);
			// 다 나타난 뒤에만 누를 수 있다
			mRetryButton->SetVisibility(IsInteractive() ? Engine::ESlateVisibility::Visible : Engine::ESlateVisibility::HitTestInvisible);
		}

		const float HoverStep{HoverDuration > 0.0f ? DeltaTime / HoverDuration : 1.0f};
		mHoverProgress = mHoverTarget && IsInteractive() ? std::min(mHoverProgress + HoverStep, 1.0f) : std::max(mHoverProgress - HoverStep, 0.0f);

		if (mRetryLabel != nullptr) {
			mRetryLabel->SetFontSize(RetryFontSize * (1.0f + (HoverScale - 1.0f) * mHoverProgress));
		}
	}

	void UStageFailedWidget::HandleRetryClicked() {
		if (!IsInteractive()) {
			return;
		}

		Engine::AHUD* Hud{GetOwningHUD()};
		Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		Engine::UStageFailSubsystem* StageFail{World != nullptr ? World->GetSubsystem<Engine::UStageFailSubsystem>() : nullptr};

		if (StageFail != nullptr && StageFail->RetryStage()) {
			mRetryRequested = true;
		}
	}
}
