#include "Engine/Week15/UControlsBarWidget.h"

#include "Asset/FAssetManager.h"
#include "Asset/UTexture2D.h"
#include "Core/FilePath.h"
#include "Core/Knob.h"
#include "Core/Log/Log.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/AHUD.h"
#include "Engine/Subsystem/UScreenTransitionSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UI/UTextBlock.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/ControlPrompts.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Engine {
	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogControlsBar, Log, All);

		// 띠가 올라오는/내려가는 시간(초)
		constexpr float SlideInSeconds{0.5f};
		constexpr float SlideOutSeconds{0.35f};
		// 첫 프레임처럼 긴 프레임이 연출을 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float MaxStepSeconds{1.0f / 30.0f};

		// 아래 검은 띠 높이(px)
		constexpr float BarHeight{100.0f};
		// 아이콘 묶음 한 칸의 크기(px), 여러 줄 묶음은 줄 수로 나눠 같은 높이에 맞춘다
		constexpr float IconSize{70.0f};
		// 설명 글자 크기(px)
		constexpr float LabelFontSize{26.0f};
		// 아래 간격들은 아이콘의 투명 여백을 뺀, 눈에 보이는 가장자리끼리의 거리다
		// 항목 사이 간격(px)
		constexpr float EntryGap{70.0f};
		// 아이콘과 설명 글자 사이 간격(px)
		constexpr float LabelGap{16.0f};

		constexpr float LabelHeightPerFontSize{1.5f};
		constexpr Int32 PromptZOrder{1};

		// H 안내: 화면 왼쪽 아래 끝에서의 여백(px)
		constexpr float HintMargin{20.0f};
		constexpr const char* HintText{"도움말"};
		constexpr const char* HintIconName{"keyboard_h"};
		// 글자 크기와 아이콘-글자 간격은 아이콘 크기에 비례한다
		constexpr float HintFontPerIconSize{0.4f};
		constexpr float HintGapPerIconSize{0.02f};
		Core::TKnob<float> HintIconSize{"HelpHint.IconSize", 48.0f, 24.0f, 80.0f}; // KNOB:
		Core::TKnob<float> HintOpacity{"HelpHint.Opacity", 0.5f, 0.0f, 1.0f}; // KNOB:

		const FVector4 BarColor{0.0f, 0.0f, 0.0f, 1.0f};
		const FVector4 IconColor{1.0f, 1.0f, 1.0f, 1.0f};
		const FVector4 LabelColor{1.0f, 1.0f, 1.0f, 1.0f};

		const Core::TArray<Engine::FControlPromptDesc>& GetControlPrompts(Engine::EControlsPromptSet Set) {
			static const Core::TArray<Engine::FControlPromptDesc> StageClear{
				{"다음", {{{"mouse_left"}}}},
			};

			static const Core::TArray<Engine::FControlPromptDesc> LevelSelect{
				{"이동", {{{"keyboard_a", "keyboard_d"}}}},
				{"선택", {{{"mouse_left"}}}},
			};

			static const Core::TArray<Engine::FControlPromptDesc> Pickup{
				{"획득", {{{"keyboard_f"}}}},
			};

			switch (Set) {
				case Engine::EControlsPromptSet::StageClear:
					return StageClear;

				case Engine::EControlsPromptSet::LevelSelect:
					return LevelSelect;

				case Engine::EControlsPromptSet::Pickup:
					return Pickup;

				default:
					return Engine::GetPlayControlPrompts();
			}
		}
	}

	UControlsBarWidget::UControlsBarWidget() = default;

	UControlsBarWidget::~UControlsBarWidget() = default;

	void UControlsBarWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}

		ApplyLayout();
	}

	void UControlsBarWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		UpdateSlide(DeltaTime);
		ApplyLayout();
	}

	void UControlsBarWidget::SlideIn() {
		BeginSlide(true);
	}

	void UControlsBarWidget::SlideOut() {
		BeginSlide(false);
	}

	bool UControlsBarWidget::IsSlidDown() const {
		return !mShowTarget && mShownAmount <= 0.0f;
	}

	bool UControlsBarWidget::IsShowing() const {
		return mShowTarget || mIntroPending;
	}

	void UControlsBarWidget::RestartIntro() {
		mShownAmount = 0.0f;
		mStartAmount = 0.0f;
		mSlideElapsed = 0.0f;
		mShowTarget = false;
		mIntroPending = true;
		mIntroWaited = 0.0f;
		ApplyLayout();
	}

	void UControlsBarWidget::SetIntroDelay(float Seconds) {
		mIntroDelay = std::isfinite(Seconds) ? std::max(Seconds, 0.0f) : 0.0f;
	}

	void UControlsBarWidget::SetPromptSet(Engine::EControlsPromptSet Set) {
		if (Set == mPromptSet || Set >= Engine::EControlsPromptSet::Count) {
			return;
		}

		mPromptSet = Set;
		ApplyPromptSetVisibility();
		ApplyLayout();
	}

	Engine::EControlsPromptSet UControlsBarWidget::GetPromptSet() const {
		return mPromptSet;
	}

	void UControlsBarWidget::SetControlsKeys(Uint32 KeyMask) {
		if (KeyMask == mControlsKeys) {
			return;
		}

		mControlsKeys = KeyMask;
		ApplyPromptSetVisibility();
		ApplyLayout();
	}

	Uint32 UControlsBarWidget::GetControlsKeys() const {
		return mControlsKeys;
	}

	bool UControlsBarWidget::IsPromptEnabled(Index_t SetIndex, Index_t Index) const {
		if (SetIndex != static_cast<Index_t>(mPromptSet)) {
			return false;
		}

		return mPromptSet != Engine::EControlsPromptSet::Controls || (mControlsKeys & (1u << Index)) != 0;
	}

	void UControlsBarWidget::SetHelpHintAllowed(bool Allowed) {
		mHintAllowed = Allowed;
		ApplyHelpHintLayout();
	}

	void UControlsBarWidget::ApplyHelpHintLayout() {
		if (mHintIcon == nullptr || mHintLabel == nullptr) {
			return;
		}

		// 시작 연출을 기다리는 동안에는 곧 띠가 올라오므로 보이지 않는다
		const float Alpha{mHintAllowed && !mIntroPending ? HintOpacity.Get() * (1.0f - mShownAmount) : 0.0f};
		const Engine::ESlateVisibility Visibility{Alpha > 0.0f ? Engine::ESlateVisibility::HitTestInvisible : Engine::ESlateVisibility::Collapsed};
		const float Size{HintIconSize.Get()};
		const float FontSize{Size * HintFontPerIconSize};
		const float CenterY{-HintMargin - Size * 0.5f};

		mHintIcon->SetVisibility(mHintIconLoaded ? Visibility : Engine::ESlateVisibility::Collapsed);
		mHintIcon->SetColorAndOpacity({IconColor.x, IconColor.y, IconColor.z, Alpha});
		mHintIcon->SetAnchors({0.0f, 1.0f}, {0.0f, 1.0f});
		mHintIcon->SetAlignment({0.0f, 0.5f});
		mHintIcon->SetOffsets(HintMargin, CenterY, Size, Size);

		mHintLabel->SetVisibility(Visibility);
		mHintLabel->SetColorAndOpacity({LabelColor.x, LabelColor.y, LabelColor.z, Alpha});
		mHintLabel->SetFontSize(FontSize);
		mHintLabel->SetAnchors({0.0f, 1.0f}, {0.0f, 1.0f});
		mHintLabel->SetAlignment({0.0f, 0.5f});
		mHintLabel->SetOffsets(HintMargin + Size * (1.0f + HintGapPerIconSize), CenterY, FontSize * 5.0f, FontSize * LabelHeightPerFontSize);
	}

	void UControlsBarWidget::ApplyPromptSetVisibility() {
		for (Index_t SetIndex{}; SetIndex < PromptSetCount; ++SetIndex) {
			for (std::size_t PromptIndex{}; PromptIndex < mPromptSets[SetIndex].size(); ++PromptIndex) {
				const Engine::FControlPromptWidgets& Prompt{mPromptSets[SetIndex][PromptIndex]};
				const Engine::ESlateVisibility Visibility{IsPromptEnabled(SetIndex, static_cast<Index_t>(PromptIndex)) ? Engine::ESlateVisibility::Visible : Engine::ESlateVisibility::Collapsed};

				for (const Engine::FControlIconClusterWidgets& Cluster : Prompt.mClusters) {
					for (const Core::TArray<Engine::UImage*>& Row : Cluster.mRows) {
						for (Engine::UImage* Icon : Row) {
							Icon->SetVisibility(Visibility);
						}
					}
				}

				for (Engine::UTextBlock* Joiner : Prompt.mJoiners) {
					Joiner->SetVisibility(Visibility);
				}

				Prompt.mLabel->SetVisibility(Visibility);
			}
		}
	}

	void UControlsBarWidget::BeginSlide(bool Show) {
		mIntroPending = false;

		if (Show == mShowTarget) {
			return;
		}

		mShowTarget = Show;
		mStartAmount = mShownAmount;
		mSlideElapsed = 0.0f;
	}

	void UControlsBarWidget::UpdateSlide(float DeltaTime) {
		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxStepSeconds) : 0.0f};

		if (mIntroPending) {
			if (IsScreenTransitioning()) {
				return;
			}

			mIntroWaited += Step;

			if (mIntroWaited >= mIntroDelay) {
				SlideIn();
			}

			return;
		}

		mSlideElapsed += Step;

		const float Duration{mShowTarget ? SlideInSeconds : SlideOutSeconds};
		const float Alpha{std::clamp(mSlideElapsed / Duration, 0.0f, 1.0f)};
		// 올라올 때는 ease-out cubic, 내려갈 때는 ease-in cubic
		const float Inverse{1.0f - Alpha};
		const float Eased{mShowTarget ? 1.0f - Inverse * Inverse * Inverse : Alpha * Alpha * Alpha};

		mShownAmount = std::lerp(mStartAmount, mShowTarget ? 1.0f : 0.0f, Eased);
	}

	bool UControlsBarWidget::IsScreenTransitioning() const {
		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		const Engine::UScreenTransitionSubsystem* ScreenTransition{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UScreenTransitionSubsystem>() : nullptr};

		return ScreenTransition != nullptr && ScreenTransition->IsTransitioning();
	}

	void UControlsBarWidget::BuildWidgetTree() {
		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("ControlsBarCanvas");
		Canvas->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Canvas->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		std::unique_ptr<Engine::UImage> Bar{CoreUObject::NewObject<Engine::UImage>()};
		Bar->SetName("ControlsBarBackground");
		Bar->SetColorAndOpacity(BarColor);
		Bar->SetZOrder(0);
		mBarBackground = Bar.get();
		mRootCanvas->AddChild(std::move(Bar));

		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};

		if (Assets == nullptr) {
			MACAW_LOG(LogControlsBar, Warning, "[ControlsBar] No asset manager: icons will not be shown");
		}

		const auto AddText = [this](const char* Name, const char* Text, Engine::EWidgetHorizontalAlignment Alignment) {
			std::unique_ptr<Engine::UTextBlock> Block{CoreUObject::NewObject<Engine::UTextBlock>()};
			Block->SetName(Name);
			Block->SetText(Text);
			Block->SetColorAndOpacity(LabelColor);
			Block->SetHorizontalAlignment(Alignment);
			Block->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
			Block->SetZOrder(1);
			Engine::UTextBlock* RawBlock{Block.get()};
			mRootCanvas->AddChild(std::move(Block));

			return RawBlock;
		};

		for (Index_t SetIndex{}; SetIndex < PromptSetCount; ++SetIndex) {
			for (const Engine::FControlPromptDesc& Desc : GetControlPrompts(static_cast<Engine::EControlsPromptSet>(SetIndex))) {
				mPromptSets[SetIndex].push_back(Engine::BuildControlPromptWidgets(*mRootCanvas, Assets, Desc, PromptZOrder));
			}
		}

		std::unique_ptr<Engine::UImage> HintIcon{CoreUObject::NewObject<Engine::UImage>()};
		HintIcon->SetName("ControlsHintIcon");
		HintIcon->SetZOrder(1);

		if (Assets != nullptr) {
			const Core::FString IconPath{Core::FString{Engine::ControlIconDirectory} + HintIconName + ".png"};
			Core::FString Error{};

			if (Asset::UTexture2D* Texture{Assets->LoadTexture(Core::FilePath::FromUtf8(IconPath), Error)}) {
				HintIcon->SetTexture(Texture);
				mHintIconLoaded = true;
			} else {
				MACAW_LOG(LogControlsBar, Warning, "[ControlsBar] Cannot load icon '{}': {}", IconPath, Error);
			}
		}

		mHintIcon = HintIcon.get();
		mRootCanvas->AddChild(std::move(HintIcon));
		mHintLabel = AddText("ControlsHintLabel", HintText, Engine::EWidgetHorizontalAlignment::Left);

		ApplyPromptSetVisibility();
	}

	void UControlsBarWidget::ApplyLayout() {
		ApplyHelpHintLayout();

		// 다 내려가면 띠 높이만큼 아래로 밀려 화면 밖에 있다
		const float SlideOffset{(1.0f - mShownAmount) * BarHeight};

		if (mBarBackground != nullptr) {
			// 가로는 화면 전체, 세로는 화면 아래 끝에 붙인다
			mBarBackground->SetAnchors({0.0f, 1.0f}, {1.0f, 1.0f});
			mBarBackground->SetAlignment({0.0f, 1.0f});
			mBarBackground->SetOffsets(0.0f, SlideOffset, 0.0f, BarHeight);
		}

		const Index_t CurrentSet{static_cast<Index_t>(mPromptSet)};
		// 보이는 항목만 배치한다
		Core::TArray<const Engine::FControlPromptWidgets*> Prompts{};

		for (std::size_t Index{}; Index < mPromptSets[CurrentSet].size(); ++Index) {
			if (IsPromptEnabled(CurrentSet, static_cast<Index_t>(Index))) {
				Prompts.push_back(&mPromptSets[CurrentSet][Index]);
			}
		}

		const Engine::FControlPromptMetrics Metrics{IconSize, LabelFontSize};

		const auto LabelWidth = [](const Engine::FControlPromptWidgets& Prompt) {
			return Prompt.mLabel != nullptr ? Engine::MeasureControlTextWidth(Prompt.mLabel->GetText(), LabelFontSize) : 0.0f;
		};

		// 전체 폭을 구해 화면 가로 중앙에 오도록 시작 위치를 정한다
		float TotalWidth{};

		for (const Engine::FControlPromptWidgets* Prompt : Prompts) {
			TotalWidth += Engine::MeasureControlIconsWidth(*Prompt, Metrics) + LabelGap + LabelWidth(*Prompt);
		}

		if (!Prompts.empty()) {
			TotalWidth += EntryGap * static_cast<float>(Prompts.size() - 1);
		}

		// 모든 위치는 화면 아래 가운데를 원점으로 한 px 값
		const float BarCenterY{-BarHeight * 0.5f + SlideOffset};
		float CursorX{-TotalWidth * 0.5f};

		const FVector2 BottomCenter{0.5f, 1.0f};

		for (const Engine::FControlPromptWidgets* Prompt : Prompts) {
			Engine::PlaceControlIcons(*Prompt, BottomCenter, CursorX, BarCenterY, Metrics);
			CursorX += Engine::MeasureControlIconsWidth(*Prompt, Metrics) + LabelGap;

			const float Width{LabelWidth(*Prompt)};

			if (Prompt->mLabel != nullptr) {
				Engine::PlaceControlText(Prompt->mLabel, BottomCenter, CursorX, BarCenterY, Width, LabelFontSize);
			}

			CursorX += Width + EntryGap;
		}
	}
}
