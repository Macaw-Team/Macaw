#include "Engine/Week15/UControlsBarWidget.h"

#include "Asset/FAssetManager.h"
#include "Asset/UTexture2D.h"
#include "Core/FilePath.h"
#include "Core/Log/Log.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/AHUD.h"
#include "Engine/Subsystem/UScreenTransitionSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UI/UTextBlock.h"
#include "Engine/UWorld.h"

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
		// 항목 사이 간격(px)
		constexpr float EntryGap{70.0f};
		// 아이콘과 설명 글자 사이 간격(px)
		constexpr float LabelGap{8.0f};

		// 글자 폭을 잴 API가 없어 글자 수 × 글자 크기 × 이 비율로 설명 폭을 추정한다
		constexpr float LabelCharWidthRatio{0.6f};
		constexpr float LabelHeightPerFontSize{1.5f};

		const FVector4 BarColor{0.0f, 0.0f, 0.0f, 1.0f};
		const FVector4 IconColor{1.0f, 1.0f, 1.0f, 1.0f};
		const FVector4 LabelColor{1.0f, 1.0f, 1.0f, 1.0f};

		// 아이콘이 들어 있는 폴더(콘텐츠 루트 기준)
		constexpr const char* IconDirectory{"UI/ControlPrompts/"};

		// 조작법 항목: 아이콘 이름을 줄 단위로 나열하고 위 줄부터 그린다
		struct FControlPromptDesc {
			const char* mLabel;
			Core::TArray<Core::TArray<const char*>> mIconRows;
		};

		// 조작법이 정해지면 이 목록만 고친다
		const Core::TArray<FControlPromptDesc>& GetControlPrompts(Engine::EControlsPromptSet Set) {
			static const Core::TArray<FControlPromptDesc> Controls{
				{"MOVE", {{"keyboard_w"}, {"keyboard_a", "keyboard_s", "keyboard_d"}}},
				{"JUMP", {{"keyboard_space"}}},
				{"SPRINT", {{"keyboard_shift"}}},
				{"MOVE CAMERA", {{"mouse_move"}}},
			};
			static const Core::TArray<FControlPromptDesc> StageClear{
				{"NEXT", {{"mouse_left"}}},
			};

			static const Core::TArray<FControlPromptDesc> LevelSelect{
				{"MOVE", {{"keyboard_a", "keyboard_d"}}},
				{"SELECT", {{"mouse_left"}}},
			};

			switch (Set) {
				case Engine::EControlsPromptSet::StageClear:
					return StageClear;

				case Engine::EControlsPromptSet::LevelSelect:
					return LevelSelect;

				default:
					return Controls;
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

	void UControlsBarWidget::ToggleSlide() {
		// 시작 연출을 기다리는 중에는 올라올 예정이므로 내리는 쪽으로 뒤집는다
		BeginSlide(!(mShowTarget || mIntroPending));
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

	void UControlsBarWidget::ApplyPromptSetVisibility() {
		for (Index_t SetIndex{}; SetIndex < PromptSetCount; ++SetIndex) {
			const Engine::ESlateVisibility Visibility{SetIndex == static_cast<Index_t>(mPromptSet) ? Engine::ESlateVisibility::Visible : Engine::ESlateVisibility::Collapsed};

			for (const Engine::FControlPromptWidgets& Prompt : mPromptSets[SetIndex]) {
				for (const Core::TArray<Engine::UImage*>& Row : Prompt.mIconRows) {
					for (Engine::UImage* Icon : Row) {
						Icon->SetVisibility(Visibility);
					}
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

		for (Index_t SetIndex{}; SetIndex < PromptSetCount; ++SetIndex) {
			for (const FControlPromptDesc& Desc : GetControlPrompts(static_cast<Engine::EControlsPromptSet>(SetIndex))) {
				Engine::FControlPromptWidgets& Prompt{mPromptSets[SetIndex].emplace_back()};

				for (const Core::TArray<const char*>& Row : Desc.mIconRows) {
					Core::TArray<Engine::UImage*>& RowWidgets{Prompt.mIconRows.emplace_back()};

					for (const char* IconName : Row) {
						std::unique_ptr<Engine::UImage> Icon{CoreUObject::NewObject<Engine::UImage>()};
						Icon->SetName("ControlsBarIcon");
						Icon->SetColorAndOpacity(IconColor);
						Icon->SetZOrder(1);

						if (Assets != nullptr) {
							const Core::FString IconPath{Core::FString{IconDirectory} + IconName + ".png"};
							Core::FString Error{};

							if (Asset::UTexture2D* Texture{Assets->LoadTexture(Core::FilePath::FromUtf8(IconPath), Error)}) {
								Icon->SetTexture(Texture);
							} else {
								// 텍스처가 없으면 빈 칸 대신 투명하게 숨겨 흰 사각형이 보이지 않게 한다
								Icon->SetColorAndOpacity({0.0f, 0.0f, 0.0f, 0.0f});
								MACAW_LOG(LogControlsBar, Warning, "[ControlsBar] Cannot load icon '{}': {}", IconPath, Error);
							}
						}

						RowWidgets.push_back(Icon.get());
						mRootCanvas->AddChild(std::move(Icon));
					}
				}

				std::unique_ptr<Engine::UTextBlock> Label{CoreUObject::NewObject<Engine::UTextBlock>()};
				Label->SetName("ControlsBarLabel");
				Label->SetText(Desc.mLabel);
				Label->SetColorAndOpacity(LabelColor);
				Label->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Left);
				Label->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
				Label->SetZOrder(1);
				Prompt.mLabel = Label.get();
				mRootCanvas->AddChild(std::move(Label));
			}
		}

		ApplyPromptSetVisibility();
	}

	void UControlsBarWidget::ApplyLayout() {
		// 다 내려가면 띠 높이만큼 아래로 밀려 화면 밖에 있다
		const float SlideOffset{(1.0f - mShownAmount) * BarHeight};

		if (mBarBackground != nullptr) {
			// 가로는 화면 전체, 세로는 화면 아래 끝에 붙인다
			mBarBackground->SetAnchors({0.0f, 1.0f}, {1.0f, 1.0f});
			mBarBackground->SetAlignment({0.0f, 1.0f});
			mBarBackground->SetOffsets(0.0f, SlideOffset, 0.0f, BarHeight);
		}

		const Core::TArray<Engine::FControlPromptWidgets>& Prompts{mPromptSets[static_cast<Index_t>(mPromptSet)]};

		const auto RowIconSize = [](const Engine::FControlPromptWidgets& Prompt) {
			return IconSize / static_cast<float>(std::max<std::size_t>(Prompt.mIconRows.size(), 1));
		};

		const auto ClusterWidth = [&RowIconSize](const Engine::FControlPromptWidgets& Prompt) {
			std::size_t MaxCount{};

			for (const Core::TArray<Engine::UImage*>& Row : Prompt.mIconRows) {
				MaxCount = std::max(MaxCount, Row.size());
			}

			return RowIconSize(Prompt) * static_cast<float>(MaxCount);
		};

		const auto LabelWidth = [](const Engine::FControlPromptWidgets& Prompt) {
			const std::size_t Length{Prompt.mLabel != nullptr ? Prompt.mLabel->GetText().size() : 0};

			return static_cast<float>(Length) * LabelFontSize * LabelCharWidthRatio;
		};

		// 전체 폭을 구해 화면 가로 중앙에 오도록 시작 위치를 정한다
		float TotalWidth{};

		for (const Engine::FControlPromptWidgets& Prompt : Prompts) {
			TotalWidth += ClusterWidth(Prompt) + LabelGap + LabelWidth(Prompt);
		}

		if (!Prompts.empty()) {
			TotalWidth += EntryGap * static_cast<float>(Prompts.size() - 1);
		}

		// 모든 위치는 화면 아래 가운데를 원점으로 한 px 값
		const float BarCenterY{-BarHeight * 0.5f + SlideOffset};
		float CursorX{-TotalWidth * 0.5f};

		for (const Engine::FControlPromptWidgets& Prompt : Prompts) {
			const float RowSize{RowIconSize(Prompt)};
			const float Cluster{ClusterWidth(Prompt)};
			const float ClusterTop{BarCenterY - IconSize * 0.5f};

			for (std::size_t RowIndex{}; RowIndex < Prompt.mIconRows.size(); ++RowIndex) {
				const Core::TArray<Engine::UImage*>& Row{Prompt.mIconRows[RowIndex]};
				// 줄마다 묶음 폭 안에서 가운데 정렬
				const float RowStartX{CursorX + (Cluster - RowSize * static_cast<float>(Row.size())) * 0.5f};
				const float RowTop{ClusterTop + RowSize * static_cast<float>(RowIndex)};

				for (std::size_t Column{}; Column < Row.size(); ++Column) {
					Engine::UImage* Icon{Row[Column]};

					if (Icon == nullptr) {
						continue;
					}

					Icon->SetAnchors({0.5f, 1.0f}, {0.5f, 1.0f});
					Icon->SetAlignment({0.0f, 0.0f});
					Icon->SetOffsets(RowStartX + RowSize * static_cast<float>(Column), RowTop, RowSize, RowSize);
				}
			}

			CursorX += Cluster + LabelGap;

			const float Width{LabelWidth(Prompt)};

			if (Prompt.mLabel != nullptr) {
				Prompt.mLabel->SetFontSize(LabelFontSize);
				Prompt.mLabel->SetAnchors({0.5f, 1.0f}, {0.5f, 1.0f});
				Prompt.mLabel->SetAlignment({0.0f, 0.5f});
				Prompt.mLabel->SetOffsets(CursorX, BarCenterY, Width, LabelFontSize * LabelHeightPerFontSize);
			}

			CursorX += Width + EntryGap;
		}
	}
}
