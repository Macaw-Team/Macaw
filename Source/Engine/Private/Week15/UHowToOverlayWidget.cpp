#include "Engine/Week15/UHowToOverlayWidget.h"

#include "Asset/FAssetManager.h"
#include "Core/Input.h"
#include "Core/Knob.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/AHUD.h"
#include "Engine/UI/UBackgroundBlur.h"
#include "Engine/UI/UButton.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UI/UTextBlock.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/MenuButtonSounds.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Engine {
	namespace {
		// 흐림·어둡기, 등장 연출, 패널 모양, 제목, Back 버튼은 옵션 오버레이와 같은 값을 쓴다
		constexpr float BlurStrength{24.0f};
		const FVector4 DimColor{0.04f, 0.07f, 0.11f, 0.35f};

		// 등장 연출 전체 길이(초). 닫기는 이 연출을 거꾸로 되돌린다
		constexpr float AnimationSeconds{0.3f};
		// 흐림·어둡기는 처음부터 이 비율까지, 패널은 이 비율부터 끝까지 나타난다
		constexpr float BackgroundEndRatio{0.6f};
		constexpr float ContentStartRatio{0.3f};
		// 패널이 커지기 시작하는 배율
		constexpr float ContentStartScale{0.9f};
		// 띄운 첫 프레임처럼 긴 프레임이 연출을 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float MaxStepSeconds{1.0f / 30.0f};

		// 패널(화면 가운데 기준, px). 높이는 줄 수와 줄 간격에서 정한다
		constexpr float PanelWidth{760.0f};
		constexpr float PanelCornerRadius{24.0f};
		const FVector4 PanelColor{0.06f, 0.09f, 0.13f, 0.8f};
		// 패널 위 끝에서 첫 줄 영역까지, 마지막 줄 영역에서 아래 끝까지의 높이
		constexpr float HeaderHeight{130.0f};
		constexpr float FooterHeight{130.0f};

		// 제목과 Back 버튼의 중심(각각 패널 위·아래 끝에서의 거리)
		constexpr float TitleInset{70.0f};
		constexpr float TitleFontSize{50.0f};
		constexpr float TitleWidth{600.0f};
		constexpr float BackInset{70.0f};
		constexpr float BackFontSize{40.0f};
		constexpr float BackWidth{240.0f};
		constexpr float BackHeight{60.0f};
		constexpr float HoverIdleOpacity{0.7f};
		constexpr float HoverScale{1.2f};
		constexpr float HoverDuration{0.1f};

		// 아이콘 열과 설명 열 사이 간격(px)
		constexpr float ColumnGap{50.0f};
		Core::TKnob<float> RowIconSize{"HowTo.IconSize", 60.0f, 40.0f, 80.0f}; // KNOB:
		Core::TKnob<float> RowSpacing{"HowTo.RowSpacing", 80.0f, 60.0f, 110.0f}; // KNOB:
		Core::TKnob<float> RowFontSize{"HowTo.FontSize", 28.0f, 20.0f, 40.0f}; // KNOB:

		// 도움말 띠에는 없고 조작법 창에만 더 보이는 항목
		const Engine::FControlPromptDesc HelpPrompt{"HELP", {{{"keyboard_h"}}}};

		const FVector4 TextColor{1.0f, 1.0f, 1.0f, 1.0f};
		const FVector4 TransparentColor{0.0f, 0.0f, 0.0f, 0.0f};

		constexpr Int32 BlurZOrder{0};
		constexpr Int32 DimZOrder{1};
		constexpr Int32 ContentZOrder{2};
		constexpr Int32 PanelZOrder{0};
		constexpr Int32 PanelItemZOrder{1};

		float EaseOutCubic(float Alpha) {
			const float Inverse{1.0f - std::clamp(Alpha, 0.0f, 1.0f)};

			return 1.0f - Inverse * Inverse * Inverse;
		}

		float RangeProgress(float Elapsed, float Start, float End) {
			return End > Start ? std::clamp((Elapsed - Start) / (End - Start), 0.0f, 1.0f) : (Elapsed >= End ? 1.0f : 0.0f);
		}

		// 화면 가운데를 기준으로 (CenterX, CenterY)에 가운데가 오도록 놓는다. 모든 값에 Scale을 곱한다
		void PlaceCentered(Engine::UWidget* Widget, float CenterX, float CenterY, float Width, float Height, float Scale) {
			if (Widget == nullptr) {
				return;
			}

			Widget->SetAnchors({0.5f, 0.5f}, {0.5f, 0.5f});
			Widget->SetAlignment({0.5f, 0.5f});
			Widget->SetOffsets(CenterX * Scale, CenterY * Scale, Width * Scale, Height * Scale);
		}

		std::unique_ptr<Engine::UTextBlock> MakeText(const char* Name, const Core::FString& Text, Engine::EWidgetHorizontalAlignment Alignment) {
			std::unique_ptr<Engine::UTextBlock> Block{CoreUObject::NewObject<Engine::UTextBlock>()};
			Block->SetName(Name);
			Block->SetText(Text);
			Block->SetColorAndOpacity(TextColor);
			Block->SetHorizontalAlignment(Alignment);
			Block->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
			Block->SetZOrder(PanelItemZOrder);

			return Block;
		}

		std::unique_ptr<Engine::UButton> MakeTransparentButton(const char* Name) {
			std::unique_ptr<Engine::UButton> Button{CoreUObject::NewObject<Engine::UButton>()};
			Button->SetName(Name);
			Button->SetNormalColor(TransparentColor);
			Button->SetHoveredColor(TransparentColor);
			Button->SetPressedColor(TransparentColor);
			Button->SetZOrder(PanelItemZOrder);

			return Button;
		}

		void FillParent(Engine::UWidget& Widget) {
			Widget.SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
			Widget.SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		}
	}

	UHowToOverlayWidget::UHowToOverlayWidget() = default;

	UHowToOverlayWidget::~UHowToOverlayWidget() = default;

	void UHowToOverlayWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}

		if (mState == EState::Closed) {
			SetVisibility(Engine::ESlateVisibility::Collapsed);
		}
	}

	void UHowToOverlayWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		UpdateAnimation(DeltaTime);

		if (mState == EState::Closed) {
			return;
		}

		ApplyLayout();
		UpdateHover(DeltaTime);
		UpdateHitTest();

		if (mInputReady) {
			HandleInput();
		} else {
			mInputReady = true;
		}
	}

	bool UHowToOverlayWidget::HandlePointerDown(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) {
		const bool Handled{Engine::UUserWidget::HandlePointerDown(AllocatedRect, PointerPosition)};

		return Handled || IsOpen();
	}

	void UHowToOverlayWidget::Open() {
		if (mState != EState::Closed || mRootCanvas == nullptr) {
			return;
		}

		mState = EState::Opening;
		mElapsed = 0.0f;
		mInputReady = false;
		mBackHoverTarget = false;
		mBackHoverProgress = 0.0f;

		ApplyLayout();
		UpdateHover(0.0f);
		UpdateHitTest();
		SetVisibility(Engine::ESlateVisibility::Visible);
	}

	bool UHowToOverlayWidget::IsOpen() const {
		return mState != EState::Closed;
	}

	void UHowToOverlayWidget::BuildWidgetTree() {
		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("HowToCanvas");
		FillParent(*Canvas);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		std::unique_ptr<Engine::UBackgroundBlur> Blur{CoreUObject::NewObject<Engine::UBackgroundBlur>()};
		Blur->SetName("HowToBlur");
		Blur->SetBlurStrength(BlurStrength);
		Blur->SetZOrder(BlurZOrder);
		FillParent(*Blur);
		mBlur = Blur.get();
		mRootCanvas->AddChild(std::move(Blur));

		std::unique_ptr<Engine::UImage> Dim{CoreUObject::NewObject<Engine::UImage>()};
		Dim->SetName("HowToDim");
		Dim->SetColorAndOpacity(DimColor);
		Dim->SetZOrder(DimZOrder);
		FillParent(*Dim);
		mDim = Dim.get();
		mRootCanvas->AddChild(std::move(Dim));

		// 패널과 그 안의 항목은 한 캔버스에 모아 불투명도를 한 번에 정한다
		std::unique_ptr<Engine::UCanvasPanel> Content{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Content->SetName("HowToContent");
		Content->SetZOrder(ContentZOrder);
		FillParent(*Content);
		mContent = Content.get();
		Engine::UCanvasPanel* ContentCanvas{mContent};
		mRootCanvas->AddChild(std::move(Content));

		std::unique_ptr<Engine::UImage> Panel{CoreUObject::NewObject<Engine::UImage>()};
		Panel->SetName("HowToPanel");
		Panel->SetColorAndOpacity(PanelColor);
		Panel->SetZOrder(PanelZOrder);
		mPanel = Panel.get();
		ContentCanvas->AddChild(std::move(Panel));

		std::unique_ptr<Engine::UTextBlock> Title{MakeText("HowToTitle", "How to", Engine::EWidgetHorizontalAlignment::Center)};
		mTitle = Title.get();
		ContentCanvas->AddChild(std::move(Title));

		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};

		for (const Engine::FControlPromptDesc& Desc : Engine::GetPlayControlPrompts()) {
			mRows.push_back(Engine::BuildControlPromptWidgets(*ContentCanvas, Assets, Desc, PanelItemZOrder));
		}

		mRows.push_back(Engine::BuildControlPromptWidgets(*ContentCanvas, Assets, HelpPrompt, PanelItemZOrder));

		std::unique_ptr<Engine::UTextBlock> BackLabel{MakeText("HowToBackLabel", "Back", Engine::EWidgetHorizontalAlignment::Center)};
		FillParent(*BackLabel);

		std::unique_ptr<Engine::UButton> BackButton{MakeTransparentButton("HowToBackButton")};
		mBackLabel = static_cast<Engine::UTextBlock*>(BackButton->SetContent(std::move(BackLabel)));
		BackButton->GetOnHovered().Add([this]() {
			mBackHoverTarget = true;
		});
		BackButton->GetOnUnhovered().Add([this]() {
			mBackHoverTarget = false;
		});
		BackButton->GetOnClicked().AddDynamic(this, &UHowToOverlayWidget::HandleBackClicked);
		BindMenuButtonSounds(*BackButton, *this);
		mBackButton = BackButton.get();
		ContentCanvas->AddChild(std::move(BackButton));
	}

	void UHowToOverlayWidget::UpdateAnimation(float DeltaTime) {
		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxStepSeconds) : 0.0f};

		switch (mState) {
			case EState::Opening:
				mElapsed = std::min(mElapsed + Step, AnimationSeconds);

				if (mElapsed >= AnimationSeconds) {
					mState = EState::Open;
				}
				break;

			case EState::Closing:
				mElapsed = std::max(mElapsed - Step, 0.0f);

				if (mElapsed <= 0.0f) {
					FinishClose();
				}
				break;

			case EState::Open:
			case EState::Closed:
				break;
		}
	}

	float UHowToOverlayWidget::GetContentScale() const {
		const float ContentAlpha{EaseOutCubic(RangeProgress(mElapsed, AnimationSeconds * ContentStartRatio, AnimationSeconds))};

		return ContentStartScale + (1.0f - ContentStartScale) * ContentAlpha;
	}

	void UHowToOverlayWidget::ApplyLayout() {
		const float BackgroundAlpha{EaseOutCubic(RangeProgress(mElapsed, 0.0f, AnimationSeconds * BackgroundEndRatio))};
		const float ContentAlpha{EaseOutCubic(RangeProgress(mElapsed, AnimationSeconds * ContentStartRatio, AnimationSeconds))};
		const float Scale{GetContentScale()};
		const float PanelHeight{HeaderHeight + RowSpacing.Get() * static_cast<float>(mRows.size()) + FooterHeight};

		if (mBlur != nullptr) {
			mBlur->SetRenderOpacity(BackgroundAlpha);
		}

		if (mDim != nullptr) {
			mDim->SetRenderOpacity(BackgroundAlpha);
		}

		if (mContent != nullptr) {
			mContent->SetRenderOpacity(ContentAlpha);
		}

		if (mPanel != nullptr) {
			PlaceCentered(mPanel, 0.0f, 0.0f, PanelWidth, PanelHeight, Scale);
			mPanel->SetCornerRadius(PanelCornerRadius * Scale);
		}

		PlaceCentered(mTitle, 0.0f, -PanelHeight * 0.5f + TitleInset, TitleWidth, TitleFontSize * 1.5f, Scale);
		PlaceCentered(mBackButton, 0.0f, PanelHeight * 0.5f - BackInset, BackWidth, BackHeight, Scale);

		if (mTitle != nullptr) {
			mTitle->SetFontSize(TitleFontSize * Scale);
		}

		LayoutRows(-PanelHeight * 0.5f + HeaderHeight, Scale);
	}

	void UHowToOverlayWidget::LayoutRows(float Top, float Scale) {
		const Engine::FControlPromptMetrics Metrics{RowIconSize.Get(), RowFontSize.Get()};
		float IconColumnWidth{};
		float LabelColumnWidth{};

		for (const Engine::FControlPromptWidgets& Row : mRows) {
			IconColumnWidth = std::max(IconColumnWidth, Engine::MeasureControlIconsWidth(Row, Metrics));

			if (Row.mLabel != nullptr) {
				LabelColumnWidth = std::max(LabelColumnWidth, Engine::MeasureControlTextWidth(Row.mLabel->GetText(), Metrics.mFontSize));
			}
		}

		// 두 열을 합친 폭이 패널 가운데에 오게 한다
		const float Left{-(IconColumnWidth + ColumnGap + LabelColumnWidth) * 0.5f};
		const float IconRight{Left + IconColumnWidth};
		const FVector2 Center{0.5f, 0.5f};

		for (std::size_t Index{}; Index < mRows.size(); ++Index) {
			const Engine::FControlPromptWidgets& Row{mRows[Index]};
			const float CenterY{Top + RowSpacing.Get() * (static_cast<float>(Index) + 0.5f)};

			Engine::PlaceControlIcons(Row, Center, IconRight - Engine::MeasureControlIconsWidth(Row, Metrics), CenterY, Metrics, Scale);
			Engine::PlaceControlText(Row.mLabel, Center, IconRight + ColumnGap, CenterY, LabelColumnWidth + Metrics.mFontSize, Metrics.mFontSize, Scale);
		}
	}

	void UHowToOverlayWidget::UpdateHover(float DeltaTime) {
		const float Step{std::isfinite(DeltaTime) ? std::max(DeltaTime, 0.0f) / HoverDuration : 1.0f};
		mBackHoverProgress = mBackHoverTarget ? std::min(mBackHoverProgress + Step, 1.0f) : std::max(mBackHoverProgress - Step, 0.0f);

		if (mBackLabel != nullptr) {
			FVector4 Color{TextColor};
			Color.w = HoverIdleOpacity + (1.0f - HoverIdleOpacity) * mBackHoverProgress;
			mBackLabel->SetColorAndOpacity(Color);
			mBackLabel->SetFontSize(BackFontSize * GetContentScale() * (1.0f + (HoverScale - 1.0f) * mBackHoverProgress));
		}
	}

	void UHowToOverlayWidget::UpdateHitTest() {
		// 다 열린 뒤에만 누를 수 있다. 여는 중·닫는 중에는 클릭과 호버를 받지 않는다
		if (mBackButton != nullptr) {
			mBackButton->SetVisibility(mState == EState::Open ? Engine::ESlateVisibility::Visible : Engine::ESlateVisibility::HitTestInvisible);
		}
	}

	void UHowToOverlayWidget::HandleInput() {
		if (mState != EState::Opening && mState != EState::Open) {
			return;
		}

		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

		if (Input != nullptr && Input->WasPressed(Core::EKey::Escape, Core::EInputRoute::Game)) {
			BeginClose();
		}
	}

	void UHowToOverlayWidget::BeginClose() {
		if (mState != EState::Opening && mState != EState::Open) {
			return;
		}

		// 들어오던 중이면 지금 위치에서 거꾸로 되돌아간다
		mState = EState::Closing;

		// 히트 테스트가 꺼지면 언호버가 오지 않으므로 호버 목표를 직접 내린다
		mBackHoverTarget = false;
	}

	void UHowToOverlayWidget::FinishClose() {
		mState = EState::Closed;
		mElapsed = 0.0f;
		// HUD가 위젯 목록을 도는 중이라 스스로 빠질 수 없으므로 숨기기만 한다
		SetVisibility(Engine::ESlateVisibility::Collapsed);
	}

	void UHowToOverlayWidget::HandleBackClicked() {
		BeginClose();
	}
}
