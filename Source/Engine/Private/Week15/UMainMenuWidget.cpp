#include "Engine/Week15/UMainMenuWidget.h"

#include "Core/Log/Log.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/AHUD.h"
#include "Engine/FWorldContext.h"
#include "Engine/Subsystem/UScreenTransitionSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/UWorld.h"
#include "Engine/UI/UButton.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UTextBlock.h"
#include "Engine/Week15/MenuButtonSounds.h"
#include "Engine/Week15/UHowToOverlayWidget.h"
#include "Engine/Week15/ULevelSelectOverlayWidget.h"
#include "Engine/Week15/UOptionsOverlayWidget.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Engine {
	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogMainMenu, Log, All);

		// 타이틀 글자 크기(px)
		constexpr float TitleFontSize{250.0f};
		// 타이틀 중심의 세로 위치(화면 높이 비율)
		constexpr float TitleCenterY{0.2f};
		// 첫 번째 버튼 중심의 세로 위치(화면 높이 비율)
		constexpr float MenuTopY{0.55f};
		// 버튼 중심 사이 간격(px)
		constexpr float MenuSpacing{100.0f};
		// 버튼 글자 크기(px)
		constexpr float MenuFontSize{50.0f};

		// 호버하지 않은 버튼 글자의 불투명도
		constexpr float HoverIdleOpacity{0.7f};
		// 호버한 버튼 글자의 크기 배율
		constexpr float HoverScale{1.2f};
		// 호버 전환에 걸리는 시간(초)
		constexpr float HoverDuration{0.1f};

		constexpr float ButtonWidth{420.0f};
		constexpr float ButtonHeightPerFontSize{1.5f};
		constexpr float TitleHeightPerFontSize{1.4f};
		const FVector4 TextColor{1.0f, 1.0f, 1.0f, 1.0f};
		// 호버 효과는 다음 단계에서 추가하므로 지금은 버튼 배경을 그리지 않는다
		const FVector4 TransparentColor{0.0f, 0.0f, 0.0f, 0.0f};

		// 스테이지 선택 오버레이를 메뉴보다 위에 둔다
		constexpr Int32 LevelSelectZOrder{1000};
		// 조작법·옵션 오버레이도 메뉴보다 위에 둔다
		constexpr Int32 HowToZOrder{1000};
		constexpr Int32 OptionsZOrder{1000};

		// Start 버튼으로 들어갈 게임 맵(콘텐츠 루트 기준 경로). 스테이지 목록의 첫 항목인 튜토리얼(컷신이 있는 맵)부터 시작한다
		constexpr const char* GameScenePath{"Maps/FlowTest0Cutscene.masset"};
	}

	UMainMenuWidget::UMainMenuWidget() = default;

	UMainMenuWidget::~UMainMenuWidget() = default;

	void UMainMenuWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}

		ApplyLayout();
	}

	void UMainMenuWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		UpdateHover(DeltaTime);
		RestoreMenuIfOverlaysClosed();
	}

	void UMainMenuWidget::BuildWidgetTree() {
		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("MainMenuCanvas");
		Canvas->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Canvas->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		std::unique_ptr<Engine::UTextBlock> Title{CoreUObject::NewObject<Engine::UTextBlock>()};
		Title->SetName("MainMenuTitle");
		Title->SetText("Where Do We Go?");
		Title->SetColorAndOpacity(TextColor);
		Title->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Center);
		Title->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
		Title->SetZOrder(1);
		mTitleText = Title.get();
		mRootCanvas->AddChild(std::move(Title));

		AddMenuButton("시작")->GetOnClicked().AddDynamic(this, &UMainMenuWidget::HandleStartClicked);
		AddMenuButton("스테이지")->GetOnClicked().AddDynamic(this, &UMainMenuWidget::HandleLevelsClicked);
		AddMenuButton("도움말")->GetOnClicked().AddDynamic(this, &UMainMenuWidget::HandleHowToClicked);
		AddMenuButton("환경설정")->GetOnClicked().AddDynamic(this, &UMainMenuWidget::HandleOptionsClicked);
		AddMenuButton("종료")->GetOnClicked().AddDynamic(this, &UMainMenuWidget::HandleQuitClicked);
	}

	Engine::UButton* UMainMenuWidget::AddMenuButton(const Core::FString& Label) {
		std::unique_ptr<Engine::UTextBlock> Text{CoreUObject::NewObject<Engine::UTextBlock>()};
		Text->SetName("MainMenuButtonLabel");
		Text->SetText(Label);
		Text->SetColorAndOpacity(TextColor);
		Text->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Center);
		Text->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
		Text->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Text->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);

		std::unique_ptr<Engine::UButton> Button{CoreUObject::NewObject<Engine::UButton>()};
		Button->SetName("MainMenuButton");
		Button->SetNormalColor(TransparentColor);
		Button->SetHoveredColor(TransparentColor);
		Button->SetPressedColor(TransparentColor);
		Button->SetZOrder(1);

		// 버튼은 이 위젯 트리가 소유하므로 구독이 위젯보다 오래 남지 않는다
		const Int32 Index{mButtonsAdded};
		Button->GetOnHovered().Add([this, Index]() {
			mHoverTargets[Index] = true;
		});
		Button->GetOnUnhovered().Add([this, Index]() {
			mHoverTargets[Index] = false;
		});
		BindMenuButtonSounds(*Button, *this);

		mButtonLabels[mButtonsAdded] = static_cast<Engine::UTextBlock*>(Button->SetContent(std::move(Text)));
		mButtons[mButtonsAdded] = Button.get();
		++mButtonsAdded;

		mRootCanvas->AddChild(std::move(Button));

		return mButtons[mButtonsAdded - 1];
	}

	void UMainMenuWidget::ApplyLayout() {
		if (mTitleText != nullptr) {
			const float TitleHeight{TitleFontSize * TitleHeightPerFontSize};

			// 가로는 화면 전체, 세로는 지정 비율 지점을 중심으로 배치
			mTitleText->SetFontSize(TitleFontSize);
			mTitleText->SetAnchors({0.0f, TitleCenterY}, {1.0f, TitleCenterY});
			mTitleText->SetAlignment({0.0f, 0.5f});
			mTitleText->SetOffsets(0.0f, 0.0f, 0.0f, TitleHeight);
		}

		const float ButtonHeight{MenuFontSize * ButtonHeightPerFontSize};

		for (Int32 Index{}; Index < mButtonsAdded; ++Index) {
			Engine::UButton* Button{mButtons[Index]};

			if (Button == nullptr) {
				continue;
			}

			// 화면 가로 중앙, 첫 버튼 기준 위치에서 간격만큼 아래로 배치
			Button->SetAnchors({0.5f, MenuTopY}, {0.5f, MenuTopY});
			Button->SetAlignment({0.5f, 0.5f});
			Button->SetOffsets(0.0f, MenuSpacing * static_cast<float>(Index), ButtonWidth, ButtonHeight);
		}
	}

	void UMainMenuWidget::UpdateHover(float DeltaTime) {
		const float Step{std::isfinite(DeltaTime) ? std::max(DeltaTime, 0.0f) / HoverDuration : 1.0f};

		for (Int32 Index{}; Index < mButtonsAdded; ++Index) {
			// 호버 진행값을 목표(0 또는 1) 쪽으로 일정 속도로 이동
			float& Progress{mHoverProgress[Index]};
			Progress = mHoverTargets[Index] ? std::min(Progress + Step, 1.0f) : std::max(Progress - Step, 0.0f);

			Engine::UTextBlock* Label{mButtonLabels[Index]};

			if (Label == nullptr) {
				continue;
			}

			FVector4 Color{TextColor};
			Color.w = HoverIdleOpacity + (1.0f - HoverIdleOpacity) * Progress;
			Label->SetColorAndOpacity(Color);
			Label->SetFontSize(MenuFontSize * (1.0f + (HoverScale - 1.0f) * Progress));
		}
	}

	void UMainMenuWidget::HandleStartClicked() {
		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		Engine::UScreenTransitionSubsystem* ScreenTransition{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UScreenTransitionSubsystem>() : nullptr};

		if (ScreenTransition == nullptr) {
			MACAW_LOG(LogMainMenu, Warning, "[MainMenu] Cannot start: no screen transition subsystem");
			return;
		}

		// 이미 전환 연출 중이면 다시 누른 Start는 무시한다
		if (ScreenTransition->IsTransitioning()) {
			return;
		}

		Engine::FLevelTransitionRequest Request{};
		Request.mMode = Engine::ELevelTransitionMode::Direct;
		Request.mTargetScenePath = GameScenePath;

		if (!ScreenTransition->StartWipeTransition(Request)) {
			MACAW_LOG(LogMainMenu, Warning, "[MainMenu] Could not start the transition to '{}'", GameScenePath);
		}
	}

	void UMainMenuWidget::HandleLevelsClicked() {
		if (mOverlayOpen) {
			return;
		}

		// 한 번 띄운 오버레이는 닫혀도 HUD에 숨겨 두므로 다시 보이기만 한다
		if (Engine::ULevelSelectOverlayWidget* Existing{mLevelSelect.Get()}) {
			Existing->Reopen();
			SetMenuVisible(false);
			return;
		}

		Engine::AHUD* Hud{GetOwningHUD()};

		if (Hud == nullptr) {
			MACAW_LOG(LogMainMenu, Warning, "[MainMenu] Cannot open levels: no HUD");
			return;
		}

		std::unique_ptr<Engine::ULevelSelectOverlayWidget> Overlay{CoreUObject::NewObject<Engine::ULevelSelectOverlayWidget>()};

		if (Overlay == nullptr) {
			return;
		}

		// 메뉴에서는 진행 기록(UVipRecordSubsystem)으로 연 스테이지까지만 고를 수 있다. 오버레이가 기록을 직접 읽으므로 첫 스테이지만 넘긴다
		Overlay->SetNextLevelIndex(0);
		// 메뉴에서 열면 첫 스테이지(튜토리얼)부터 보여 준다
		Overlay->SetSelectedLevelIndex(0);
		Overlay->SetCanClose(true);

		Engine::ULevelSelectOverlayWidget* RawOverlay{Overlay.get()};

		if (!Hud->AddWidget(std::move(Overlay), LevelSelectZOrder)) {
			MACAW_LOG(LogMainMenu, Warning, "[MainMenu] Could not add the level select overlay");
			return;
		}

		mLevelSelect = CoreUObject::MakeObjectRef(RawOverlay);
		SetMenuVisible(false);
	}

	void UMainMenuWidget::SetMenuVisible(bool Visible) {
		mOverlayOpen = !Visible;

		// 숨긴 동안 남은 호버 상태를 지운다
		for (Int32 Index{}; Index < ButtonCount; ++Index) {
			mHoverTargets[Index] = false;
			mHoverProgress[Index] = 0.0f;
		}

		// 오버레이를 누르는 클릭이 아래 메뉴 버튼에 닿지 않도록 오버레이가 떠 있는 동안 메뉴를 숨긴다
		if (mRootCanvas != nullptr) {
			mRootCanvas->SetVisibility(Visible ? Engine::ESlateVisibility::Visible : Engine::ESlateVisibility::Collapsed);
		}
	}

	void UMainMenuWidget::RestoreMenuIfOverlaysClosed() {
		const Engine::ULevelSelectOverlayWidget* LevelSelect{mLevelSelect.Get()};
		const Engine::UOptionsOverlayWidget* Options{mOptions.Get()};
		const bool LevelSelectOpen{LevelSelect != nullptr && LevelSelect->IsOpen()};
		const Engine::UHowToOverlayWidget* HowTo{mHowTo.Get()};
		const bool HowToOpen{HowTo != nullptr && HowTo->IsOpen()};
		const bool OptionsOpen{Options != nullptr && Options->IsOpen()};

		if (mOverlayOpen && !LevelSelectOpen && !HowToOpen && !OptionsOpen) {
			SetMenuVisible(true);
		}
	}

	void UMainMenuWidget::HandleHowToClicked() {
		if (mOverlayOpen) {
			return;
		}

		// 한 번 띄운 오버레이는 닫혀도 HUD에 숨겨 두므로 다시 열기만 한다
		if (Engine::UHowToOverlayWidget* Existing{mHowTo.Get()}) {
			Existing->Open();
			SetMenuVisible(false);
			return;
		}

		Engine::AHUD* Hud{GetOwningHUD()};

		if (Hud == nullptr) {
			MACAW_LOG(LogMainMenu, Warning, "[MainMenu] Cannot open how to: no HUD");
			return;
		}

		std::unique_ptr<Engine::UHowToOverlayWidget> Overlay{CoreUObject::NewObject<Engine::UHowToOverlayWidget>()};

		if (Overlay == nullptr) {
			return;
		}

		Engine::UHowToOverlayWidget* RawOverlay{Overlay.get()};

		if (!Hud->AddWidget(std::move(Overlay), HowToZOrder)) {
			MACAW_LOG(LogMainMenu, Warning, "[MainMenu] Could not add the how to overlay");
			return;
		}

		mHowTo = CoreUObject::MakeObjectRef(RawOverlay);
		RawOverlay->Open();
		SetMenuVisible(false);
	}

	void UMainMenuWidget::HandleOptionsClicked() {
		if (mOverlayOpen) {
			return;
		}

		// 한 번 띄운 오버레이는 닫혀도 HUD에 숨겨 두므로 다시 열기만 한다
		if (Engine::UOptionsOverlayWidget* Existing{mOptions.Get()}) {
			Existing->Open();
			SetMenuVisible(false);
			return;
		}

		Engine::AHUD* Hud{GetOwningHUD()};

		if (Hud == nullptr) {
			MACAW_LOG(LogMainMenu, Warning, "[MainMenu] Cannot open options: no HUD");
			return;
		}

		std::unique_ptr<Engine::UOptionsOverlayWidget> Overlay{CoreUObject::NewObject<Engine::UOptionsOverlayWidget>()};

		if (Overlay == nullptr) {
			return;
		}

		Engine::UOptionsOverlayWidget* RawOverlay{Overlay.get()};

		if (!Hud->AddWidget(std::move(Overlay), OptionsZOrder)) {
			MACAW_LOG(LogMainMenu, Warning, "[MainMenu] Could not add the options overlay");
			return;
		}

		mOptions = CoreUObject::MakeObjectRef(RawOverlay);
		RawOverlay->Open();
		SetMenuVisible(false);
	}

	void UMainMenuWidget::HandleQuitClicked() {
		const Engine::AHUD* Hud{GetOwningHUD()};
		Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};

		if (GameInstance == nullptr) {
			MACAW_LOG(LogMainMenu, Warning, "[MainMenu] Cannot quit: no game instance");
			return;
		}

		GameInstance->RequestQuit();
	}
}
