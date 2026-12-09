#include "Engine/Week15/UPauseMenuWidget.h"

#include "Core/Input.h"
#include "Core/Log/Log.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/AHUD.h"
#include "Engine/APlayerController.h"
#include "Engine/FWorldContext.h"
#include "Engine/Subsystem/UScreenTransitionSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/Week15/UTutorialRecordSubsystem.h"
#include "Engine/UI/UBackgroundBlur.h"
#include "Engine/UI/UButton.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UI/UTextBlock.h"
#include "Engine/UWorld.h"
#include "Engine/UWorldSettings.h"
#include "Engine/Week15/MenuButtonSounds.h"
#include "Engine/Week15/UHowToOverlayWidget.h"
#include "Engine/Week15/ULevelSelectOverlayWidget.h"
#include "Engine/Week15/UOptionsOverlayWidget.h"
#include "Engine/Week15/UStageClearSubsystem.h"
#include "Engine/Week15/Week15Levels.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Engine {
	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogPauseMenu, Log, All);

		// 버튼 하나가 왼쪽 밖에서 제자리까지 들어오는 시간(초)
		constexpr float SlideSeconds{0.25f};
		// 다음 버튼이 들어오기 시작하는 시간차(초)
		constexpr float StaggerSeconds{0.06f};
		// 버튼 묶음의 왼쪽 여백과 첫 버튼의 위쪽 여백(px)
		constexpr float MenuLeft{120.0f};
		constexpr float MenuTop{160.0f};
		// 버튼 사이 세로 간격(px)
		constexpr float MenuSpacing{100.0f};

		// 흐림·어둡기는 레벨 선택 오버레이와 같은 값을 쓴다
		constexpr float BlurStrength{24.0f};
		const FVector4 DimColor{0.04f, 0.07f, 0.11f, 0.35f};
		// 흐림·어둡기가 다 깔리는 시간(초)
		constexpr float BackgroundSeconds{0.3f};
		// 첫 버튼이 들어오기 시작하는 시간(초)
		constexpr float ButtonStartSeconds{0.1f};
		// 띄운 첫 프레임처럼 긴 프레임이 연출을 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float MaxStepSeconds{1.0f / 30.0f};

		// 버튼 글자와 호버는 메인 메뉴와 같은 값을 쓴다
		constexpr float MenuFontSize{50.0f};
		constexpr float HoverIdleOpacity{0.7f};
		constexpr float HoverScale{1.2f};
		constexpr float HoverDuration{0.1f};
		constexpr float ButtonWidth{420.0f};
		constexpr float ButtonHeightPerFontSize{1.5f};
		const FVector4 TextColor{1.0f, 1.0f, 1.0f, 1.0f};
		const FVector4 TransparentColor{0.0f, 0.0f, 0.0f, 0.0f};

		constexpr Int32 BlurZOrder{0};
		constexpr Int32 DimZOrder{1};
		constexpr Int32 ButtonZOrder{2};

		// 레벨 선택 오버레이를 일시정지 메뉴보다 위에 둔다
		constexpr Int32 LevelSelectZOrder{1200};
		// 조작법·옵션 오버레이도 일시정지 메뉴보다 위에 둔다
		constexpr Int32 HowToZOrder{1200};
		constexpr Int32 OptionsZOrder{1200};

		// Main Menu 버튼으로 돌아갈 장면(콘텐츠 루트 기준)
		constexpr const char* MainMenuScenePath{"Maps/MainMenu.masset"};

		float EaseOutCubic(float Alpha) {
			const float Inverse{1.0f - std::clamp(Alpha, 0.0f, 1.0f)};

			return 1.0f - Inverse * Inverse * Inverse;
		}

		float RangeProgress(float Elapsed, float Start, float End) {
			return End > Start ? std::clamp((Elapsed - Start) / (End - Start), 0.0f, 1.0f) : (Elapsed >= End ? 1.0f : 0.0f);
		}
	}

	UPauseMenuWidget::UPauseMenuWidget() = default;

	UPauseMenuWidget::~UPauseMenuWidget() = default;

	void UPauseMenuWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}

		if (mState == EState::Closed) {
			SetVisibility(Engine::ESlateVisibility::Collapsed);
		}
	}

	void UPauseMenuWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		LeaveIfTransitionStarted();
		RestoreMenuIfOverlaysClosed();
		UpdateAnimation(DeltaTime);

		if (mState == EState::Closed) {
			return;
		}

		ApplyLayout();
		UpdateHover(DeltaTime);
		UpdateButtonHitTest();

		if (mInputReady) {
			HandleInput();
		} else {
			mInputReady = true;
		}
	}

	void UPauseMenuWidget::Open() {
		if (mState != EState::Closed || mRootCanvas == nullptr) {
			return;
		}

		Engine::UWorld* World{GetOwningWorld()};

		if (World == nullptr || !World->SetPaused(true)) {
			MACAW_LOG(LogPauseMenu, Warning, "[PauseMenu] Cannot pause the world");
			return;
		}

		TakeController();

		mState = EState::Opening;
		mElapsed = 0.0f;
		mInputReady = false;
		// 스테이지 클리어 중에는 레벨 선택이 이어서 뜨므로 Levels 버튼을 뺀다
		const Engine::UStageClearSubsystem* StageClear{World->GetSubsystem<Engine::UStageClearSubsystem>()};
		mHideLevelsButton = StageClear != nullptr && StageClear->IsStageClearActive();
		SetButtonsVisible(true);
		ClearHover();
		ApplyLayout();
		UpdateButtonHitTest();
		SetVisibility(Engine::ESlateVisibility::Visible);
	}

	bool UPauseMenuWidget::IsOpen() const {
		return mState != EState::Closed;
	}

	bool UPauseMenuWidget::HandlePointerDown(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) {
		const bool Handled{Engine::UUserWidget::HandlePointerDown(AllocatedRect, PointerPosition)};

		// 떠 있는 동안에는 버튼 밖 클릭도 아래 위젯으로 새지 않게 막는다
		return Handled || IsOpen();
	}

	bool UPauseMenuWidget::IsLevelSelectOpen() const {
		const Engine::ULevelSelectOverlayWidget* LevelSelect{mLevelSelect.Get()};

		return LevelSelect != nullptr && LevelSelect->IsOpen();
	}

	void UPauseMenuWidget::BuildWidgetTree() {
		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("PauseMenuCanvas");
		Canvas->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Canvas->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		std::unique_ptr<Engine::UBackgroundBlur> Blur{CoreUObject::NewObject<Engine::UBackgroundBlur>()};
		Blur->SetName("PauseMenuBlur");
		Blur->SetBlurStrength(BlurStrength);
		Blur->SetZOrder(BlurZOrder);
		Blur->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Blur->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mBlur = Blur.get();
		mRootCanvas->AddChild(std::move(Blur));

		std::unique_ptr<Engine::UImage> Dim{CoreUObject::NewObject<Engine::UImage>()};
		Dim->SetName("PauseMenuDim");
		Dim->SetColorAndOpacity(DimColor);
		Dim->SetZOrder(DimZOrder);
		Dim->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Dim->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mDim = Dim.get();
		mRootCanvas->AddChild(std::move(Dim));

		AddMenuButton("계속하기")->GetOnClicked().AddDynamic(this, &UPauseMenuWidget::HandleResumeClicked);
		AddMenuButton("재시작")->GetOnClicked().AddDynamic(this, &UPauseMenuWidget::HandleRestartClicked);
		mLevelsButton = AddMenuButton("스테이지");
		mLevelsButton->GetOnClicked().AddDynamic(this, &UPauseMenuWidget::HandleLevelsClicked);
		AddMenuButton("도움말")->GetOnClicked().AddDynamic(this, &UPauseMenuWidget::HandleHowToClicked);
		AddMenuButton("환경설정")->GetOnClicked().AddDynamic(this, &UPauseMenuWidget::HandleOptionsClicked);
		AddMenuButton("타이틀")->GetOnClicked().AddDynamic(this, &UPauseMenuWidget::HandleMainMenuClicked);
	}

	Engine::UButton* UPauseMenuWidget::AddMenuButton(const Core::FString& Label) {
		std::unique_ptr<Engine::UTextBlock> Text{CoreUObject::NewObject<Engine::UTextBlock>()};
		Text->SetName("PauseMenuButtonLabel");
		Text->SetText(Label);
		Text->SetColorAndOpacity(TextColor);
		Text->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Left);
		Text->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
		Text->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Text->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);

		std::unique_ptr<Engine::UButton> Button{CoreUObject::NewObject<Engine::UButton>()};
		Button->SetName("PauseMenuButton");
		Button->SetNormalColor(TransparentColor);
		Button->SetHoveredColor(TransparentColor);
		Button->SetPressedColor(TransparentColor);
		Button->SetZOrder(ButtonZOrder);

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

	float UPauseMenuWidget::GetAnimationSeconds() const {
		const Int32 ShownCount{mButtonsAdded - (mHideLevelsButton ? 1 : 0)};
		const float LastButtonEnd{ButtonStartSeconds + StaggerSeconds * static_cast<float>(std::max(ShownCount - 1, 0)) + SlideSeconds};

		return std::max(BackgroundSeconds, LastButtonEnd);
	}

	void UPauseMenuWidget::UpdateAnimation(float DeltaTime) {
		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxStepSeconds) : 0.0f};
		const float Duration{GetAnimationSeconds()};

		switch (mState) {
			case EState::Opening:
				mElapsed = std::min(mElapsed + Step, Duration);

				if (mElapsed >= Duration) {
					mState = EState::Open;
				}
				break;

			case EState::Open:
				mElapsed = Duration;
				break;

			case EState::Closing:
				// 등장 연출을 거꾸로 되돌린다
				mElapsed = std::max(mElapsed - Step, 0.0f);

				if (mElapsed <= 0.0f) {
					FinishClose();
				}
				break;

			case EState::Closed:
			case EState::Leaving:
				break;
		}
	}

	void UPauseMenuWidget::ApplyLayout() {
		const float BackgroundAlpha{EaseOutCubic(RangeProgress(mElapsed, 0.0f, BackgroundSeconds))};

		if (mBlur != nullptr) {
			mBlur->SetRenderOpacity(BackgroundAlpha);
		}

		if (mDim != nullptr) {
			mDim->SetRenderOpacity(BackgroundAlpha);
		}

		const float ButtonHeight{MenuFontSize * ButtonHeightPerFontSize};

		// 숨긴 버튼의 자리는 비우지 않고 아래 버튼이 당겨 올라온다
		Int32 Slot{};

		for (Int32 Index{}; Index < mButtonsAdded; ++Index) {
			Engine::UButton* Button{mButtons[Index]};

			if (Button == nullptr || IsButtonHidden(Button)) {
				continue;
			}

			// 위 버튼부터 차례로 화면 왼쪽 밖(버튼 너비만큼 바깥)에서 제자리로 들어온다
			const float Start{ButtonStartSeconds + StaggerSeconds * static_cast<float>(Slot)};
			const float Alpha{EaseOutCubic(RangeProgress(mElapsed, Start, Start + SlideSeconds))};
			const float Left{-ButtonWidth + (MenuLeft + ButtonWidth) * Alpha};
			// 버튼 중심이 MenuTop + 간격 * 순번에 오도록 세로 가운데 정렬
			const float CenterY{MenuTop + MenuSpacing * static_cast<float>(Slot)};
			++Slot;

			Button->SetAnchors({0.0f, 0.0f}, {0.0f, 0.0f});
			Button->SetAlignment({0.0f, 0.5f});
			Button->SetOffsets(Left, CenterY, ButtonWidth, ButtonHeight);
			Button->SetRenderOpacity(Alpha);
		}
	}

	void UPauseMenuWidget::UpdateHover(float DeltaTime) {
		const float Step{std::isfinite(DeltaTime) ? std::max(DeltaTime, 0.0f) / HoverDuration : 1.0f};

		for (Int32 Index{}; Index < mButtonsAdded; ++Index) {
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

	void UPauseMenuWidget::UpdateButtonHitTest() {
		// 다 들어온 뒤에만 누를 수 있다. 들어오는 중·닫는 중·떠나는 중에는 클릭과 호버를 받지 않는다
		const Engine::ESlateVisibility Visibility{mState == EState::Open ? Engine::ESlateVisibility::Visible : Engine::ESlateVisibility::HitTestInvisible};

		for (Int32 Index{}; Index < mButtonsAdded; ++Index) {
			if (mButtons[Index] != nullptr && mButtons[Index]->GetVisibility() != Engine::ESlateVisibility::Collapsed) {
				mButtons[Index]->SetVisibility(Visibility);
			}
		}
	}

	void UPauseMenuWidget::ClearHover() {
		for (Int32 Index{}; Index < ButtonCount; ++Index) {
			mHoverTargets[Index] = false;
			mHoverProgress[Index] = 0.0f;
		}
	}

	void UPauseMenuWidget::HandleInput() {
		// 레벨 선택·조작법·옵션 오버레이가 떠 있으면 Esc는 오버레이가 닫기로 처리한다
		if (mState != EState::Opening && mState != EState::Open) {
			return;
		}

		if (mOverlayOpen) {
			return;
		}

		const Engine::UWorld* World{GetOwningWorld()};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

		if (Input != nullptr && Input->WasPressed(Core::EKey::Escape, Core::EInputRoute::Game)) {
			BeginClose();
		}
	}

	void UPauseMenuWidget::BeginClose() {
		if (mState != EState::Opening && mState != EState::Open) {
			return;
		}

		// 들어오던 중이면 지금 위치에서 거꾸로 되돌아간다
		mState = EState::Closing;

		// 버튼 히트 테스트가 꺼지면 언호버가 오지 않으므로 호버 목표를 직접 내린다
		for (bool& Target : mHoverTargets) {
			Target = false;
		}
	}

	void UPauseMenuWidget::FinishClose() {
		mState = EState::Closed;
		mElapsed = 0.0f;
		ClearHover();
		SetVisibility(Engine::ESlateVisibility::Collapsed);
		RestoreController();

		if (Engine::UWorld* World{GetOwningWorld()}) {
			World->SetPaused(false);
		}
	}

	void UPauseMenuWidget::LeaveIfTransitionStarted() {
		if (mState == EState::Closed || mState == EState::Leaving) {
			return;
		}

		Engine::UWorld* World{GetOwningWorld()};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		const Engine::UScreenTransitionSubsystem* ScreenTransition{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UScreenTransitionSubsystem>() : nullptr};

		if (ScreenTransition == nullptr || !ScreenTransition->IsTransitioning()) {
			return;
		}

		// 화면이 덮이는 동안 월드가 다시 돌지만 컨트롤러가 UI 입력 모드라 플레이어는 움직이지 않는다
		mState = EState::Leaving;
		ClearHover();
		World->SetPaused(false);
	}

	void UPauseMenuWidget::RestoreMenuIfOverlaysClosed() {
		const Engine::ULevelSelectOverlayWidget* LevelSelect{mLevelSelect.Get()};
		const Engine::UOptionsOverlayWidget* Options{mOptions.Get()};
		const bool LevelSelectOpen{LevelSelect != nullptr && LevelSelect->IsOpen()};
		const Engine::UHowToOverlayWidget* HowTo{mHowTo.Get()};
		const bool HowToOpen{HowTo != nullptr && HowTo->IsOpen()};
		const bool OptionsOpen{Options != nullptr && Options->IsOpen()};

		if (mOverlayOpen && mState != EState::Leaving && !LevelSelectOpen && !HowToOpen && !OptionsOpen) {
			SetButtonsVisible(true);
		}
	}

	void UPauseMenuWidget::SetButtonsVisible(bool Visible) {
		mOverlayOpen = !Visible;
		ClearHover();

		// 오버레이를 누르는 클릭이 아래 버튼에 닿지 않도록 오버레이가 떠 있는 동안 버튼을 숨긴다
		// 흐림·어둡기는 남겨 오버레이가 열리고 닫힐 때 화면이 선명해졌다 다시 흐려지지 않게 한다
		for (Int32 Index{}; Index < mButtonsAdded; ++Index) {
			if (mButtons[Index] != nullptr) {
				const bool Shown{Visible && !IsButtonHidden(mButtons[Index])};
				mButtons[Index]->SetVisibility(Shown ? Engine::ESlateVisibility::HitTestInvisible : Engine::ESlateVisibility::Collapsed);
			}
		}
	}

	bool UPauseMenuWidget::IsButtonHidden(const Engine::UButton* Button) const {
		return mHideLevelsButton && Button == mLevelsButton;
	}

	void UPauseMenuWidget::TakeController() {
		Engine::UWorld* World{GetOwningWorld()};
		Engine::APlayerController* Controller{World != nullptr ? World->GetFirstPlayerController() : nullptr};

		if (Controller == nullptr) {
			mControllerTaken = false;
			return;
		}

		mSavedShowCursor = Controller->ShouldShowMouseCursor();
		mSavedInputMode = Controller->GetInputMode();
		mControllerTaken = true;

		Controller->SetShowMouseCursor(true);
		Controller->SetInputMode(Engine::EPlayerInputMode::UIOnly);
	}

	void UPauseMenuWidget::RestoreController() {
		if (!mControllerTaken) {
			return;
		}

		mControllerTaken = false;

		Engine::UWorld* World{GetOwningWorld()};
		Engine::APlayerController* Controller{World != nullptr ? World->GetFirstPlayerController() : nullptr};

		if (Controller != nullptr) {
			Controller->SetShowMouseCursor(mSavedShowCursor);
			Controller->SetInputMode(mSavedInputMode);
		}
	}

	Engine::UWorld* UPauseMenuWidget::GetOwningWorld() const {
		const Engine::AHUD* Hud{GetOwningHUD()};

		return Hud != nullptr ? Hud->GetWorld() : nullptr;
	}

	void UPauseMenuWidget::HandleResumeClicked() {
		BeginClose();
	}

	void UPauseMenuWidget::HandleRestartClicked() {
		if (mState != EState::Open || mOverlayOpen) {
			return;
		}

		Engine::UWorld* World{GetOwningWorld()};
		const Int32 LevelIndex{Engine::Week15::FindCurrentLevelIndex(World)};
		const Core::TArray<Engine::Week15::FLevelInfo>& Levels{Engine::Week15::GetLevels()};

		if (World == nullptr || LevelIndex < 0 || LevelIndex >= static_cast<Int32>(Levels.size())) {
			MACAW_LOG(LogPauseMenu, Warning, "[PauseMenu] Cannot restart: current level is not in the level list");
			return;
		}

		Engine::UGameInstance* GameInstance{World->GetGameInstance()};
		Engine::UScreenTransitionSubsystem* ScreenTransition{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UScreenTransitionSubsystem>() : nullptr};

		if (ScreenTransition == nullptr) {
			MACAW_LOG(LogPauseMenu, Warning, "[PauseMenu] Cannot restart: no screen transition subsystem");
			return;
		}

		const Engine::UWorldSettings* WorldSettings{World->GetWorldSettings()};

		// 스테이지 선택 오버레이와 같은 전환 방식으로 현재 장면을 다시 불러온다
		Engine::FLevelTransitionRequest Request{};
		Request.mMode = WorldSettings != nullptr ? WorldSettings->GetDefaultTransitionMode() : Engine::ELevelTransitionMode::Direct;
		Request.mTargetScenePath = Levels[static_cast<size_t>(LevelIndex)].mScenePath;

		if (!ScreenTransition->StartWipeTransition(Request)) {
			MACAW_LOG(LogPauseMenu, Warning, "[PauseMenu] Could not start the restart transition to '{}'", Request.mTargetScenePath);
			return;
		}

		// 이번 스테이지에서 얻은 명령은 잃고 입장 시점의 명령으로 다시 시작한다
		if (const Engine::UTutorialRecordSubsystem* Record{GameInstance->GetSubsystem<Engine::UTutorialRecordSubsystem>()}) {
			Record->RestoreStageEntryCommands(*GameInstance);
		}

		LeaveIfTransitionStarted();
	}

	void UPauseMenuWidget::HandleLevelsClicked() {
		if (mState != EState::Open || mOverlayOpen) {
			return;
		}

		// 한 번 띄운 오버레이는 닫혀도 HUD에 숨겨 두므로 다시 보이기만 한다
		if (Engine::ULevelSelectOverlayWidget* Existing{mLevelSelect.Get()}) {
			Existing->Reopen();
			SetButtonsVisible(false);
			return;
		}

		Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{GetOwningWorld()};

		if (Hud == nullptr || World == nullptr) {
			MACAW_LOG(LogPauseMenu, Warning, "[PauseMenu] Cannot open levels: no HUD");
			return;
		}

		std::unique_ptr<Engine::ULevelSelectOverlayWidget> Overlay{CoreUObject::NewObject<Engine::ULevelSelectOverlayWidget>()};

		if (Overlay == nullptr) {
			return;
		}

		// 지금 스테이지까지 고를 수 있게 한다. 지금 스테이지는 이 장면의 다음 맵 바로 앞으로 본다
		// 다음 맵이 목록에 없으면(마지막 스테이지 등) 모든 스테이지를 고를 수 있다
		const Engine::UWorldSettings* WorldSettings{World->GetWorldSettings()};
		const Int32 NextIndex{WorldSettings != nullptr ? Engine::Week15::FindLevelIndex(WorldSettings->GetDefaultTargetMap()) : -1};
		Overlay->SetNextLevelIndex(NextIndex > 0 ? NextIndex - 1 : NextIndex);
		Overlay->SetCanClose(true);

		Engine::ULevelSelectOverlayWidget* RawOverlay{Overlay.get()};

		if (!Hud->AddWidget(std::move(Overlay), LevelSelectZOrder)) {
			MACAW_LOG(LogPauseMenu, Warning, "[PauseMenu] Could not add the level select overlay");
			return;
		}

		mLevelSelect = CoreUObject::MakeObjectRef(RawOverlay);
		SetButtonsVisible(false);
	}

	void UPauseMenuWidget::HandleHowToClicked() {
		if (mState != EState::Open || mOverlayOpen) {
			return;
		}

		// 한 번 띄운 오버레이는 닫혀도 HUD에 숨겨 두므로 다시 열기만 한다
		if (Engine::UHowToOverlayWidget* Existing{mHowTo.Get()}) {
			Existing->Open();
			SetButtonsVisible(false);
			return;
		}

		Engine::AHUD* Hud{GetOwningHUD()};

		if (Hud == nullptr) {
			MACAW_LOG(LogPauseMenu, Warning, "[PauseMenu] Cannot open how to: no HUD");
			return;
		}

		std::unique_ptr<Engine::UHowToOverlayWidget> Overlay{CoreUObject::NewObject<Engine::UHowToOverlayWidget>()};

		if (Overlay == nullptr) {
			return;
		}

		Engine::UHowToOverlayWidget* RawOverlay{Overlay.get()};

		if (!Hud->AddWidget(std::move(Overlay), HowToZOrder)) {
			MACAW_LOG(LogPauseMenu, Warning, "[PauseMenu] Could not add the how to overlay");
			return;
		}

		mHowTo = CoreUObject::MakeObjectRef(RawOverlay);
		RawOverlay->Open();
		SetButtonsVisible(false);
	}

	void UPauseMenuWidget::HandleOptionsClicked() {
		if (mState != EState::Open || mOverlayOpen) {
			return;
		}

		// 한 번 띄운 오버레이는 닫혀도 HUD에 숨겨 두므로 다시 열기만 한다
		if (Engine::UOptionsOverlayWidget* Existing{mOptions.Get()}) {
			Existing->Open();
			SetButtonsVisible(false);
			return;
		}

		Engine::AHUD* Hud{GetOwningHUD()};

		if (Hud == nullptr) {
			MACAW_LOG(LogPauseMenu, Warning, "[PauseMenu] Cannot open options: no HUD");
			return;
		}

		std::unique_ptr<Engine::UOptionsOverlayWidget> Overlay{CoreUObject::NewObject<Engine::UOptionsOverlayWidget>()};

		if (Overlay == nullptr) {
			return;
		}

		Engine::UOptionsOverlayWidget* RawOverlay{Overlay.get()};

		if (!Hud->AddWidget(std::move(Overlay), OptionsZOrder)) {
			MACAW_LOG(LogPauseMenu, Warning, "[PauseMenu] Could not add the options overlay");
			return;
		}

		mOptions = CoreUObject::MakeObjectRef(RawOverlay);
		RawOverlay->Open();
		SetButtonsVisible(false);
	}

	void UPauseMenuWidget::HandleMainMenuClicked() {
		if (mState != EState::Open) {
			return;
		}

		const Engine::UWorld* World{GetOwningWorld()};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		Engine::UScreenTransitionSubsystem* ScreenTransition{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UScreenTransitionSubsystem>() : nullptr};

		if (ScreenTransition == nullptr) {
			MACAW_LOG(LogPauseMenu, Warning, "[PauseMenu] Cannot leave: no screen transition subsystem");
			return;
		}

		Engine::FLevelTransitionRequest Request{};
		Request.mMode = Engine::ELevelTransitionMode::Direct;
		Request.mTargetScenePath = MainMenuScenePath;

		if (!ScreenTransition->StartWipeTransition(Request)) {
			MACAW_LOG(LogPauseMenu, Warning, "[PauseMenu] Could not start the transition to '{}'", MainMenuScenePath);
			return;
		}

		LeaveIfTransitionStarted();
	}
}
