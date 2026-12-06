#include "Engine/Week15/AGameplayHUD.h"

#include "Core/Input.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/ACameraActor.h"
#include "Engine/APawn.h"
#include "Engine/APlayerCameraManager.h"
#include "Engine/APlayerController.h"
#include "Engine/Audio/UAudioSubsystem.h"
#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Engine/FWorldContext.h"
#include "Engine/GameLogic/AEscapeCharacter.h"
#include "Engine/GameLogic/AEscapeCommandPickup.h"
#include "Engine/GameLogic/AEscapeGoalVolume.h"
#include "Engine/Subsystem/UScreenTransitionSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/ULevel.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/AHelpTriggerVolume.h"
#include "Engine/Week15/AIntroCutsceneDirector.h"
#include "Engine/Week15/AMainMenuGameMode.h"
#include "Engine/Week15/UCommandSelectorWidget.h"
#include "Engine/Week15/UControlsBarWidget.h"
#include "Engine/Week15/UCrowdCounterWidget.h"
#include "Engine/Week15/UPlayerLivesWidget.h"
#include "Engine/Week15/UFastForwardIndicatorWidget.h"
#include "Engine/Week15/UFastForwardSubsystem.h"
#include "Engine/Week15/UFallDirectionWidget.h"
#include "Engine/Week15/MenuButtonSounds.h"
#include "Engine/Week15/UPauseMenuWidget.h"
#include "Engine/Week15/UPickupHelpOverlayWidget.h"
#include "Engine/Week15/UStageClearSubsystem.h"
#include "Engine/Week15/ALava.h"
#include "Engine/Week15/ULavaGaugeWidget.h"
#include "Engine/Week15/UVipStatusWidget.h"

#include <algorithm>
#include <cmath>

namespace Engine {
	namespace {
		// 추락 방향 표시는 화면 가장자리를 붉게 덮으므로 다른 인게임 위젯 아래에 둔다
		constexpr Int32 FallDirectionZOrder{-100};
		// 루트 아이템 도움말 창은 클리어 배너(900) 위, 일시정지 메뉴 아래에 둔다
		constexpr Int32 PickupHelpZOrder{1050};
		// 명령 전환 안내를 띄운 뒤 Q나 E를 누르고 나서 내리기까지의 시간(초)
		constexpr float CommandSwitchHintHideSeconds{1.0f};
		// 일시정지 메뉴를 클리어 배너(900)와 스테이지 클리어의 레벨 선택 오버레이(1000)보다 위에 둔다
		constexpr Int32 PauseMenuZOrder{1100};

		// 화면 전환이 끝난 뒤 명령 목록이 내려오기까지의 시간(초)
		constexpr float CommandListIntroDelaySeconds{0.3f};
		// 명령 목록이 출발한 뒤 조작법 띠가 출발하기까지의 간격(초)
		constexpr float ControlsBarIntroGapSeconds{0.25f};
		// 시작 연출을 마치고 플레이어 카메라로 돌아오는 블렌드 시간(초). 스테이지 클리어의 블렌드와 같다
		constexpr float IntroReturnBlendSeconds{1.5f};
		// 첫 프레임처럼 긴 프레임이 공전을 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float IntroMaxStepSeconds{1.0f / 30.0f};

		// 활성 레벨에서 처음 만나는 T 액터. 없으면 nullptr
		template <typename T>
		T* FindFirstActor(const Engine::UWorld& World) {
			for (const Engine::ULevel* Level : World.GetActiveLevels()) {
				if (Level == nullptr) {
					continue;
				}

				for (const auto& Actor : Level->GetActors()) {
					T* Found{CoreUObject::Cast<T>(Actor.get())};

					if (Found != nullptr && !Found->IsPendingDestroy()) {
						return Found;
					}
				}
			}

			return nullptr;
		}
	}

	AGameplayHUD::AGameplayHUD() {
		// 일시정지 중에도 HUD와 위젯이 돌아야 일시정지 메뉴를 다룰 수 있다
		GetPrimaryActorTick().SetTickEvenWhenPaused(true);
	}

	AGameplayHUD::~AGameplayHUD() = default;

	void AGameplayHUD::BeginPlay() {
		Engine::AGameHUD::BeginPlay();

		if (Engine::UControlsBarWidget* ControlsBar{CreateAndAddWidget<Engine::UControlsBarWidget>()}) {
			ControlsBar->SetIntroDelay(CommandListIntroDelaySeconds + ControlsBarIntroGapSeconds);
			mControlsBar = CoreUObject::MakeObjectRef(ControlsBar);
		}

		if (Engine::UCommandSelectorWidget* CommandList{CreateAndAddWidget<Engine::UCommandSelectorWidget>()}) {
			CommandList->SetIntroDelay(CommandListIntroDelaySeconds);
			mCommandList = CoreUObject::MakeObjectRef(CommandList);
		}

		if (Engine::UCrowdCounterWidget* CrowdCounter{CreateAndAddWidget<Engine::UCrowdCounterWidget>()}) {
			mCrowdCounter = CoreUObject::MakeObjectRef(CrowdCounter);
		}

		if (Engine::UPlayerLivesWidget* PlayerLives{CreateAndAddWidget<Engine::UPlayerLivesWidget>()}) {
			mPlayerLives = CoreUObject::MakeObjectRef(PlayerLives);
		}

		if (Engine::UFallDirectionWidget* FallDirection{CreateAndAddWidget<Engine::UFallDirectionWidget>(FallDirectionZOrder)}) {
			mFallDirection = CoreUObject::MakeObjectRef(FallDirection);
		}

		if (Engine::UVipStatusWidget* VipStatus{CreateAndAddWidget<Engine::UVipStatusWidget>()}) {
			mVipStatus = CoreUObject::MakeObjectRef(VipStatus);
		}

		// 처음에는 숨겨 두고 레벨에 용암과 골이 있으면 띄운다
		if (Engine::ULavaGaugeWidget* LavaGauge{CreateAndAddWidget<Engine::ULavaGaugeWidget>()}) {
			LavaGauge->SetVisibility(Engine::ESlateVisibility::Collapsed);
			mLavaGauge = CoreUObject::MakeObjectRef(LavaGauge);
		}

		if (Engine::UFastForwardIndicatorWidget* FastForward{CreateAndAddWidget<Engine::UFastForwardIndicatorWidget>()}) {
			mFastForwardIndicator = CoreUObject::MakeObjectRef(FastForward);
		}

		// 처음에는 숨겨 두고 루트 아이템을 주우면 띄운다
		if (Engine::UPickupHelpOverlayWidget* PickupHelp{CreateAndAddWidget<Engine::UPickupHelpOverlayWidget>(PickupHelpZOrder)}) {
			mPickupHelp = CoreUObject::MakeObjectRef(PickupHelp);
		}

		// 처음에는 숨겨 두고 Esc로 띄운다
		if (Engine::UPauseMenuWidget* PauseMenu{CreateAndAddWidget<Engine::UPauseMenuWidget>(PauseMenuZOrder)}) {
			mPauseMenu = CoreUObject::MakeObjectRef(PauseMenu);
		}
	}

	void AGameplayHUD::Tick(float DeltaTime) {
		Engine::AGameHUD::Tick(DeltaTime);

		// 군중 효과음은 컷씬 중에도 낸다(누적 값을 계속 따라가야 컷씬이 끝날 때 한꺼번에 울리지 않는다)
		UpdateCrowdSounds(DeltaTime);
		UpdateCrowdWalkSound(DeltaTime);

		// 컷씬 중에는 일시정지만 받는다
		if (mCutsceneMode) {
			HandlePauseInput();
			return;
		}

		// 시작 연출 중에는 게임 위젯을 숨기고 연출만 다룬다. 연출 중에는 Esc 일시정지도 받지 않는다
		if (UpdateIntroTour(DeltaTime)) {
			UpdateCommandList();
			UpdateCrowdCounter();
			UpdateLavaGauge();
			return;
		}

		InitializeControlsHelp();
		UpdatePickupPrompt();
		ShowKeysAfterPickupHelp();
		HandleHelpInput();
		UpdateCommandSwitchHint(DeltaTime);
		UpdateStageClearPrompt();
		UpdateLevelSelectPrompt();
		UpdateControlsHelp();
		UpdateHelpHint();
		UpdateCommandList();
		UpdateCrowdCounter();
		UpdateLavaGauge();
		UpdateFastForwardIndicator();
		HandlePauseInput();
	}

	void AGameplayHUD::EndPlay() {
		// 반복음은 게임 인스턴스의 오디오가 들고 있어 월드가 바뀌어도 남으므로 여기서 멈춘다
		const Engine::UWorld* World{GetWorld()};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};

		if (Engine::UAudioSubsystem* Audio{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UAudioSubsystem>() : nullptr}) {
			Audio->StopLoop(mCrowdWalkLoop);
			Audio->StopLoop(mSizzleLoop);
		}

		mCrowdWalkLoop = 0;
		mSizzleLoop = 0;

		Engine::AGameHUD::EndPlay();
	}

	bool AGameplayHUD::UpdateIntroTour(float DeltaTime) {
		Engine::UWorld* World{GetWorld()};

		if (mIntroPhase == EIntroPhase::Done || World == nullptr) {
			return false;
		}

		if (mIntroPhase == EIntroPhase::Pending && !BeginIntroTour(*World)) {
			mIntroPhase = EIntroPhase::Done;

			return false;
		}

		Engine::APlayerCameraManager* CameraManager{World->GetPlayerCameraManager()};
		Engine::UControlsBarWidget* ControlsBar{mControlsBar.Get()};

		if (CameraManager == nullptr) {
			FinishIntroTour(*World);

			return false;
		}

		// 월드가 멈춰 있어 카메라 관리자가 스스로 갱신하지 않으므로 직접 갱신한다
		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, IntroMaxStepSeconds) : 0.0f};
		mIntroOrbit.Advance(Step);
		CameraManager->UpdateCamera(Core::FTime::FromBase(Step));

		if (mIntroPhase == EIntroPhase::Returning) {
			if (!CameraManager->IsBlending()) {
				FinishIntroTour(*World);

				return false;
			}

			return true;
		}

		// 화면 전환이 끝나 연출이 보이기 시작한 뒤에 안내를 올리고 입력을 받는다
		if (!IsScreenTransitioning()) {
			ShowControlsBar(Engine::EControlsPromptSet::StageClear, Engine::ControlsKey::All);

			const Core::FInput* Input{World->GetFrameInput()};
			const bool Continue{Input != nullptr && (Input->WasPressed(Core::EKey::MouseLeft, Core::EInputRoute::Game) ||
				Input->WasPressed(Core::EKey::Space, Core::EInputRoute::Game) ||
				Input->WasPressed(Core::EKey::Enter, Core::EInputRoute::Game))};

			if (Continue) {
				if (ControlsBar != nullptr) {
					ControlsBar->SlideOut();
				}

				Engine::AActor* ReturnTarget{mIntroReturnTarget.Get()};

				if (ReturnTarget != nullptr && !ReturnTarget->IsPendingDestroy() &&
					CameraManager->SetViewTargetWithBlend(ReturnTarget, Core::FTime::FromBase(IntroReturnBlendSeconds), Engine::EViewTargetBlendFunction::Cubic)) {
					mIntroPhase = EIntroPhase::Returning;
				} else {
					FinishIntroTour(*World);

					return false;
				}
			}
		}

		return true;
	}

	bool AGameplayHUD::IsIntroTourActive() const {
		return mIntroPhase == EIntroPhase::Orbiting || mIntroPhase == EIntroPhase::Returning;
	}

	bool AGameplayHUD::BeginIntroTour(Engine::UWorld& World) {
		Engine::APlayerCameraManager* CameraManager{World.GetPlayerCameraManager()};
		Engine::APlayerController* Controller{World.GetFirstPlayerController()};

		// 이미 멈춘 월드(편집 등)나 메인 메뉴, 컷씬이 있는 맵은 연출하지 않는다
		if (World.GetPlayState() != Engine::EWorldPlayState::Playing || CameraManager == nullptr || Controller == nullptr ||
			CoreUObject::Cast<Engine::AMainMenuGameMode>(World.GetAuthGameMode()) != nullptr ||
			FindFirstActor<Engine::AIntroCutsceneDirector>(World) != nullptr) {
			return false;
		}

		mIntroReturnTarget = CoreUObject::MakeObjectRef(CameraManager->GetViewTarget());

		// 플레이어가 보던 방향의 뒤쪽에서 공전을 시작한다
		const FRotator ViewRotation{CameraManager->GetCameraRotation()};

		if (!mIntroOrbit.Begin(World, *CameraManager, ViewRotation.yaw + 180.0f)) {
			return false;
		}

		// 화면 전환이 걷히면 곧바로 공전 화면이 보이도록 블렌드 없이 바꾼다
		if (!CameraManager->SetViewTarget(mIntroOrbit.GetCamera()) || !World.SetPaused(true)) {
			mIntroOrbit.Destroy();

			return false;
		}

		// 캐릭터 조작을 막는다. 연출이 끝나면 원래 모드로 돌린다
		mIntroInputMode = Controller->GetInputMode();
		Controller->SetInputMode(Engine::EPlayerInputMode::UIOnly);

		// 조작법 띠는 연출 안내를 올릴 때까지 내려 둔다
		if (Engine::UControlsBarWidget* ControlsBar{mControlsBar.Get()}) {
			ControlsBar->SlideOut();
		}

		mIntroPhase = EIntroPhase::Orbiting;

		return true;
	}

	void AGameplayHUD::FinishIntroTour(Engine::UWorld& World) {
		mIntroOrbit.Destroy();
		mIntroReturnTarget = {};

		if (Engine::APlayerCameraManager* CameraManager{World.GetPlayerCameraManager()}; CameraManager != nullptr && CameraManager->IsBlending()) {
			// 블렌드를 건너뛰는 경우에도 플레이어 카메라로 확실히 돌아간다
			CameraManager->UpdateCamera(Core::FTime::FromBase(IntroReturnBlendSeconds));
		}

		if (Engine::APlayerController* Controller{World.GetFirstPlayerController()}) {
			Controller->SetInputMode(mIntroInputMode);
		}

		World.SetPaused(false);
		mIntroPhase = EIntroPhase::Done;
		// 연출 동안 미뤄 둔 조작법 띠를 평소처럼 올린다
		mHelpDirty = true;
	}

	bool AGameplayHUD::OpenCommandPlacementHelp() {
		const Engine::UPauseMenuWidget* PauseMenu{mPauseMenu.Get()};
		const Engine::UStageClearSubsystem* StageClear{GetStageClear()};
		Engine::UPickupHelpOverlayWidget* Help{mPickupHelp.Get()};

		if (Help == nullptr || mCutsceneMode || IsIntroTourActive() || IsScreenTransitioning() || (PauseMenu != nullptr && PauseMenu->IsOpen()) ||
			(StageClear != nullptr && StageClear->IsStageClearActive())) {
			return false;
		}

		return Help->OpenPlacementHelp();
	}

	void AGameplayHUD::SetCutsceneMode(bool Active) {
		if (Active == mCutsceneMode) {
			return;
		}

		mCutsceneMode = Active;

		if (Active) {
			// 숨긴 위젯은 Tick이 돌지 않으므로 등장 연출은 컷씬이 끝난 뒤에 이어진다
			for (const auto& Widget : GetWidgets()) {
				if (Widget == nullptr || Widget.get() == mPauseMenu.Get()) {
					continue;
				}

				mCutsceneHidden.push_back({CoreUObject::MakeObjectRef(Widget.get()), Widget->GetVisibility()});
				Widget->SetVisibility(Engine::ESlateVisibility::Collapsed);
			}

			return;
		}

		for (const FHiddenWidget& Hidden : mCutsceneHidden) {
			if (Engine::UUserWidget* Widget{Hidden.mWidget.Get()}) {
				Widget->SetVisibility(Hidden.mVisibility);
			}
		}

		mCutsceneHidden.clear();
	}

	bool AGameplayHUD::IsCutsceneMode() const {
		return mCutsceneMode;
	}

	void AGameplayHUD::UpdateFastForwardIndicator() {
		Engine::UFastForwardIndicatorWidget* Widget{mFastForwardIndicator.Get()};

		if (Widget == nullptr) {
			return;
		}

		const Engine::UWorld* World{GetWorld()};
		const Engine::UFastForwardSubsystem* FastForward{World != nullptr ? World->GetSubsystem<Engine::UFastForwardSubsystem>() : nullptr};

		Widget->SetActive(FastForward != nullptr && FastForward->IsFastForwarding());
	}

	void AGameplayHUD::UpdateLavaGauge() {
		Engine::ULavaGaugeWidget* Widget{mLavaGauge.Get()};
		const Engine::UWorld* World{GetWorld()};

		if (Widget == nullptr || World == nullptr) {
			return;
		}

		// 레벨의 액터가 모두 준비된 첫 Tick에 한 번만 찾는다
		if (!mLavaGaugeSearched) {
			mLavaGaugeSearched = true;

			if (Engine::ALava* Lava{FindFirstActor<Engine::ALava>(*World)}) {
				mLava = CoreUObject::MakeObjectRef(Lava);
			}

			if (Engine::AEscapeGoalVolume* Goal{FindFirstActor<Engine::AEscapeGoalVolume>(*World)}) {
				mGoal = CoreUObject::MakeObjectRef(Goal);
			}
		}

		const Engine::ALava* Lava{mLava.Get()};
		const Engine::AEscapeGoalVolume* Goal{mGoal.Get()};
		const Engine::UStageClearSubsystem* StageClear{GetStageClear()};
		const bool Visible{Lava != nullptr && Goal != nullptr && !IsIntroTourActive() && (StageClear == nullptr || !StageClear->IsStageClearActive())};

		if (Visible) {
			// 골이 가장 높은 곳이 아닐 수 있으므로 용암이 멈추는 높이와 골 중 높은 쪽이 바의 위 끝이다
			const float GoalZ{Goal->GetActorLocation().z};
			const float TopZ{std::max(Lava->GetStartZ() + Lava->GetRiseHeight(), GoalZ)};
			Widget->SetHeights(Lava->GetStartZ(), TopZ, GoalZ, Lava->GetSurfaceZ());

			const Engine::APlayerController* Controller{World->GetFirstPlayerController()};
			const Engine::APawn* Pawn{Controller != nullptr ? Controller->GetPawn() : nullptr};

			// 용암은 플레이어의 발이 표면보다 낮아지면 부활시킨다
			if (Pawn != nullptr) {
				Widget->SetPlayerDeathZ(Pawn->GetActorTransform().mLocation.z - Engine::ALava::GetFootOffset(Pawn));
			} else {
				Widget->ClearPlayer();
			}
		}

		const Engine::ESlateVisibility Visibility{Visible ? Engine::ESlateVisibility::HitTestInvisible : Engine::ESlateVisibility::Collapsed};

		if (Widget->GetVisibility() != Visibility) {
			Widget->SetVisibility(Visibility);
		}
	}

	void AGameplayHUD::ShowControlsHint(Uint32 KeyMask) {
		const Uint32 Keys{mHelpKeys | (KeyMask & GetAvailableHelpKeys())};

		if (Keys == mHelpKeys) {
			return;
		}

		mHelpKeys = Keys;
		mHelpDirty = true;
	}

	void AGameplayHUD::InitializeControlsHelp() {
		const Engine::UWorld* World{GetWorld()};
		Engine::UControlsBarWidget* ControlsBar{mControlsBar.Get()};

		// 레벨의 액터가 모두 준비된 첫 Tick에 한 번만 정한다
		if (mHelpInitialized || World == nullptr || ControlsBar == nullptr) {
			return;
		}

		mHelpInitialized = true;

		bool ShowOnStart{};

		for (const Engine::ULevel* Level : World->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				const Engine::AHelpTriggerVolume* Help{CoreUObject::Cast<Engine::AHelpTriggerVolume>(Actor.get())};

				if (Help != nullptr && !Help->IsPendingDestroy()) {
					ShowOnStart = ShowOnStart || Help->IsShownOnLevelStart();
					mHiddenHelpKeys |= Help->GetHiddenKeyMask();
				}
			}
		}

		if (ShowOnStart && GetAvailableHelpKeys() != 0) {
			// 띠의 시작 연출(대기 후 올라오기)을 그대로 쓴다
			mHelpKeys = GetAvailableHelpKeys();
			mHelpDirty = false;
			ControlsBar->SetControlsKeys(mHelpKeys);

			return;
		}

		// 이보다 먼저 들어온 힌트에서도 이 레벨에서 숨기는 항목은 뺀다
		mHelpKeys &= GetAvailableHelpKeys();
		// 남은 힌트가 있으면 UpdateControlsHelp가 올리고, 그 전까지는 시작 연출 없이 내려 둔다
		ControlsBar->SlideOut();
	}

	void AGameplayHUD::UpdatePickupPrompt() {
		Engine::AEscapeCommandPickup* Pickup{GetPickupInRange()};
		const bool InRange{Pickup != nullptr};

		HandlePickupCollected();
		mTrackedPickup = Pickup;

		if (Pickup != nullptr) {
			mTrackedCommand = Pickup->GetCommand();
		}

		if (InRange == mPickupPrompt) {
			return;
		}

		mPickupPrompt = InRange;
		mHelpDirty = true;

		// 들어올 때 끄므로 벗어난 뒤에도 닫힌 채 남는다. 범위 안에서 새로 들어온 힌트는 벗어난 뒤에 뜬다
		if (InRange) {
			mHelpKeys = 0;
			mAutoHideKeys = 0;
		}
	}

	Engine::AEscapeCommandPickup* AGameplayHUD::GetPickupInRange() const {
		const Engine::UWorld* World{GetWorld()};
		const Engine::APlayerController* Controller{World != nullptr ? World->GetFirstPlayerController() : nullptr};
		const Engine::AEscapeCharacter* Character{Controller != nullptr ? CoreUObject::Cast<Engine::AEscapeCharacter>(Controller->GetPawn()) : nullptr};

		return Character != nullptr ? Character->GetNearbyPickup() : nullptr;
	}

	void AGameplayHUD::HandlePickupCollected() {
		// 지난 Tick에 범위 안에 아이템이 없었으면 볼 것이 없다
		if (!mPickupPrompt) {
			return;
		}

		// 범위를 벗어난 아이템은 레벨에 남아 있고, 주운 아이템은 파괴된다
		const Engine::AEscapeCommandPickup* Tracked{mTrackedPickup.Get()};

		if (Tracked != nullptr && !Tracked->IsPendingDestroy()) {
			return;
		}

		const Engine::UStageClearSubsystem* StageClear{GetStageClear()};
		Engine::UPickupHelpOverlayWidget* PickupHelp{mPickupHelp.Get()};

		if (PickupHelp == nullptr || IsScreenTransitioning() || (StageClear != nullptr && StageClear->IsStageClearActive())) {
			return;
		}

		PickupHelp->Open(mTrackedCommand);

		// 점프를 얻으면 가진 명령이 둘 이상이 되므로 명령 전환을 알려 준다
		if (mTrackedCommand == Engine::EEscapeCommand::Jump) {
			mKeysAfterPickupHelp = Engine::ControlsKey::ChangeCommand;
		}
	}

	void AGameplayHUD::ShowKeysAfterPickupHelp() {
		if (mKeysAfterPickupHelp == 0 || IsPickupHelpOpen()) {
			return;
		}

		mHiddenHelpKeys &= ~mKeysAfterPickupHelp;
		ShowControlsHint(mKeysAfterPickupHelp);
		mAutoHideKeys = mKeysAfterPickupHelp;
		mAutoHideCounting = false;
		mKeysAfterPickupHelp = 0;
	}

	void AGameplayHUD::UpdateCommandSwitchHint(float DeltaTime) {
		const Engine::UPauseMenuWidget* PauseMenu{mPauseMenu.Get()};
		const Engine::UStageClearSubsystem* StageClear{GetStageClear()};
		const Engine::UWorld* World{GetWorld()};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

		// 게임이 멈춰 있는 동안에는 입력을 보지 않고 시간도 재지 않는다
		if (mAutoHideKeys == 0 || IsPickupHelpOpen() || (PauseMenu != nullptr && PauseMenu->IsOpen()) ||
			(StageClear != nullptr && StageClear->IsStageClearActive())) {
			return;
		}

		if (!mAutoHideCounting) {
			if (Input != nullptr && (Input->WasPressed(Core::EKey::Q, Core::EInputRoute::Game) || Input->WasPressed(Core::EKey::E, Core::EInputRoute::Game))) {
				mAutoHideCounting = true;
				mAutoHideRemaining = CommandSwitchHintHideSeconds;
			}

			return;
		}

		mAutoHideRemaining -= DeltaTime;

		if (mAutoHideRemaining > 0.0f) {
			return;
		}

		// 함께 떠 있는 다른 항목은 남긴다
		mHelpKeys &= ~mAutoHideKeys;
		mAutoHideKeys = 0;
		mHelpDirty = true;
	}

	bool AGameplayHUD::IsPickupHelpOpen() const {
		const Engine::UPickupHelpOverlayWidget* PickupHelp{mPickupHelp.Get()};

		return PickupHelp != nullptr && PickupHelp->IsOpen();
	}

	Uint32 AGameplayHUD::GetAvailableHelpKeys() const {
		return Engine::ControlsKey::All & ~mHiddenHelpKeys;
	}

	void AGameplayHUD::HandleHelpInput() {
		const Engine::UPauseMenuWidget* PauseMenu{mPauseMenu.Get()};
		const Engine::UWorld* World{GetWorld()};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};
		const Engine::UStageClearSubsystem* StageClear{GetStageClear()};

		if (mPickupPrompt || IsPickupHelpOpen() || (StageClear != nullptr && StageClear->IsStageClearActive())) {
			return;
		}

		if ((PauseMenu != nullptr && PauseMenu->IsOpen()) || Input == nullptr || !Input->WasPressed(Core::EKey::H, Core::EInputRoute::Game)) {
			return;
		}

		mHelpKeys = mHelpKeys != 0 ? 0 : GetAvailableHelpKeys();
		// H로 직접 켜고 끈 도움말은 저절로 내리지 않는다
		mAutoHideKeys = 0;
		mHelpDirty = true;
	}

	void AGameplayHUD::UpdateControlsHelp() {
		Engine::UControlsBarWidget* ControlsBar{mControlsBar.Get()};
		const Engine::UStageClearSubsystem* StageClear{GetStageClear()};

		if (!mHelpDirty || ControlsBar == nullptr || mHiddenForLevelSelect || IsScreenTransitioning() ||
			(StageClear != nullptr && StageClear->IsStageClearActive())) {
			return;
		}

		if (mPickupPrompt) {
			if (ShowControlsBar(Engine::EControlsPromptSet::Pickup, Engine::ControlsKey::All)) {
				mHelpDirty = false;
			}
		} else if (mHelpKeys == 0) {
			ControlsBar->SlideOut();
			mHelpDirty = false;
		} else if (ShowControlsBar(Engine::EControlsPromptSet::Controls, mHelpKeys)) {
			mHelpDirty = false;
		}
	}

	void AGameplayHUD::UpdateHelpHint() {
		Engine::UControlsBarWidget* ControlsBar{mControlsBar.Get()};
		const Engine::UPauseMenuWidget* PauseMenu{mPauseMenu.Get()};
		const Engine::UStageClearSubsystem* StageClear{GetStageClear()};

		if (ControlsBar == nullptr) {
			return;
		}

		// H가 듣지 않는 동안과, 힌트 항목을 바꾸려고 띠를 잠시 내리는 동안에는 안내를 숨긴다
		const bool Blocked{(PauseMenu != nullptr && PauseMenu->IsOpen()) || IsPickupHelpOpen() || (StageClear != nullptr && StageClear->IsStageClearActive())};
		const bool Swapping{mHelpDirty && (mPickupPrompt || mHelpKeys != 0)};

		ControlsBar->SetHelpHintAllowed(!Blocked && !Swapping);
	}

	bool AGameplayHUD::IsScreenTransitioning() const {
		const Engine::UWorld* World{GetWorld()};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		const Engine::UScreenTransitionSubsystem* ScreenTransition{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UScreenTransitionSubsystem>() : nullptr};

		return ScreenTransition != nullptr && ScreenTransition->IsTransitioning();
	}

	void AGameplayHUD::UpdateCommandList() {
		Engine::UCommandSelectorWidget* CommandList{mCommandList.Get()};
		const Engine::UPauseMenuWidget* PauseMenu{mPauseMenu.Get()};
		const Engine::UStageClearSubsystem* StageClear{GetStageClear()};

		if (CommandList == nullptr) {
			return;
		}

		const bool StageClearActive{StageClear != nullptr && StageClear->IsStageClearActive()};
		const bool LevelSelectOpen{PauseMenu != nullptr && PauseMenu->IsLevelSelectOpen()};

		// 새로 얻은 명령은 루트 아이템 도움말 창이 닫힌 뒤에 나타나게 한다
		CommandList->SetTransitionHeld(IsPickupHelpOpen());
		CommandList->SetShouldShow(!StageClearActive && !LevelSelectOpen && !IsIntroTourActive());
	}

	void AGameplayHUD::UpdateCrowdCounter() {
		Engine::UCrowdCounterWidget* CrowdCounter{mCrowdCounter.Get()};
		Engine::UFallDirectionWidget* FallDirection{mFallDirection.Get()};
		const Engine::UPauseMenuWidget* PauseMenu{mPauseMenu.Get()};
		const Engine::UStageClearSubsystem* StageClear{GetStageClear()};

		const bool StageClearActive{StageClear != nullptr && StageClear->IsStageClearActive()};
		const bool LevelSelectOpen{PauseMenu != nullptr && PauseMenu->IsLevelSelectOpen()};
		const bool ShouldShow{!StageClearActive && !LevelSelectOpen && !IsIntroTourActive()};

		if (CrowdCounter != nullptr) {
			CrowdCounter->SetShouldShow(ShouldShow);
		}

		if (Engine::UPlayerLivesWidget* PlayerLives{mPlayerLives.Get()}) {
			PlayerLives->SetShouldShow(ShouldShow);
		}

		if (FallDirection != nullptr) {
			FallDirection->SetShouldShow(ShouldShow);
		}

		if (Engine::UVipStatusWidget* VipStatus{mVipStatus.Get()}) {
			VipStatus->SetShouldShow(ShouldShow);
		}
	}

	void AGameplayHUD::UpdateCrowdSounds(float DeltaTime) {
		const Engine::UWorld* World{GetWorld()};
		const Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};

		if (Crowd == nullptr) {
			return;
		}

		const Engine::UStageClearSubsystem* StageClear{GetStageClear()};
		const bool Muted{StageClear != nullptr && StageClear->IsStageClearActive()};

		// 출구 도착 폭죽은 스테이지에서 처음 도착할 때 한 번만 낸다
		if (!mFirstRescueHandled && Crowd->GetArrivedCount() > 0) {
			mFirstRescueHandled = true;

			if (mCrowdSoundsSynced && !Muted) {
				Engine::PlayWeek15Sound(World, Engine::Week15Sound::CrowdRescue, 0.7f);
			}
		}

		// 추락·용암 치익: 새로 빠진 사람이 있으면 크기를 가득 채우고, 없으면 SizzleFadeSeconds 동안 줄인다
		// 계속 빠지는 동안은 크기가 다시 채워져 소리가 끊기지 않고 이어진다
		constexpr float SizzleFadeSeconds{0.9f};
		constexpr float SizzleMaxVolume{0.3f};
		// 볼륨이 크기를 따라가는 빠르기(1/초). 갑자기 켜질 때 딸깍 소리가 나지 않을 만큼만 부드럽게
		constexpr float SizzleFollowRate{25.0f};
		const Uint32 SizzleSerial{Crowd->GetFallEventSerial() + Crowd->GetBurnEventSerial()};

		if (mCrowdSoundsSynced && !Muted && SizzleSerial > mLastSizzleSerial) {
			mSizzleLevel = 1.0f;
		}

		mLastSizzleSerial = SizzleSerial;
		mSizzleLevel = std::max(0.0f, mSizzleLevel - std::max(0.0f, DeltaTime) / SizzleFadeSeconds);
		mSizzleVolume += (SizzleMaxVolume * mSizzleLevel - mSizzleVolume) * std::min(1.0f, std::max(0.0f, DeltaTime) * SizzleFollowRate);

		const Engine::UGameInstance* GameInstance{World->GetGameInstance()};

		if (Engine::UAudioSubsystem* Audio{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UAudioSubsystem>() : nullptr}) {
			// 처음 들려야 할 때 0 볼륨으로 틀어 두고 이후로는 볼륨만 바꾼다
			if (mSizzleLoop == 0 && mSizzleLevel > 0.0f) {
				mSizzleLoop = Audio->PlayLoop2D(Engine::Week15Sound::CrowdSizzleLoop, 0.0f);
			}

			Audio->SetLoopVolume(mSizzleLoop, mSizzleVolume);
		}

		mCrowdSoundsSynced = true;
	}

	void AGameplayHUD::UpdateCrowdWalkSound(float DeltaTime) {
		// 발소리가 들리는 거리(m), 최대 볼륨이 되는 발소리 크기(UCrowdSubsystem::MeasureWalkingLoudness), 최대 볼륨
		constexpr float HearRadius{30.0f};
		constexpr float FullLoudness{6.0f};
		constexpr float MaxVolume{0.5f};
		// 목표 볼륨을 따라가는 빠르기(1/초)
		constexpr float FollowRate{4.0f};

		const Engine::UWorld* World{GetWorld()};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		Engine::UAudioSubsystem* Audio{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UAudioSubsystem>() : nullptr};

		if (Audio == nullptr) {
			return;
		}

		float Target{};
		const Engine::UCrowdSubsystem* Crowd{World->GetSubsystem<Engine::UCrowdSubsystem>()};
		const Engine::APlayerController* Controller{World->GetFirstPlayerController()};
		const Engine::APawn* Pawn{Controller != nullptr ? Controller->GetPawn() : nullptr};

		if (Crowd != nullptr && Pawn != nullptr && World->GetPlayState() == Engine::EWorldPlayState::Playing) {
			const float Loudness{Crowd->MeasureWalkingLoudness(Pawn->GetActorLocation(), HearRadius)};
			Target = MaxVolume * std::min(1.0f, Loudness / FullLoudness);
		}

		mCrowdWalkVolume += (Target - mCrowdWalkVolume) * std::min(1.0f, std::max(0.0f, DeltaTime) * FollowRate);

		// 처음 들릴 만해질 때 0 볼륨으로 틀어 두고 이후로는 볼륨만 바꾼다
		if (mCrowdWalkLoop == 0 && Target > 0.0f) {
			mCrowdWalkLoop = Audio->PlayLoop2D(Engine::Week15Sound::CrowdWalkLoop, 0.0f);
		}

		Audio->SetLoopVolume(mCrowdWalkLoop, mCrowdWalkVolume);
	}

	void AGameplayHUD::UpdateLevelSelectPrompt() {
		Engine::UControlsBarWidget* ControlsBar{mControlsBar.Get()};
		const Engine::UPauseMenuWidget* PauseMenu{mPauseMenu.Get()};

		if (ControlsBar == nullptr) {
			return;
		}

		const bool LevelSelectOpen{PauseMenu != nullptr && PauseMenu->IsLevelSelectOpen()};

		if (LevelSelectOpen && !mHiddenForLevelSelect) {
			ControlsBar->SlideOut();
			mHiddenForLevelSelect = true;
		} else if (!LevelSelectOpen && mHiddenForLevelSelect) {
			mHiddenForLevelSelect = false;
			mHelpDirty = true;
		}
	}

	void AGameplayHUD::UpdateStageClearPrompt() {
		const Engine::UControlsBarWidget* ControlsBar{mControlsBar.Get()};
		const Engine::UStageClearSubsystem* StageClear{GetStageClear()};

		if (ControlsBar == nullptr || StageClear == nullptr) {
			return;
		}

		if (StageClear->IsStageClearActive()) {
			mStageClearPrompt = true;

			if (StageClear->IsAwaitingContinue()) {
				ShowControlsBar(Engine::EControlsPromptSet::StageClear, Engine::ControlsKey::All);
			} else {
				mControlsBar.Get()->SlideOut();
			}
		} else if (mStageClearPrompt) {
			// 클리어 연출을 시작하지 못한 경우
			mStageClearPrompt = false;
			mHelpDirty = true;
		}
	}

	bool AGameplayHUD::ShowControlsBar(Engine::EControlsPromptSet Set, Uint32 KeyMask) {
		Engine::UControlsBarWidget* ControlsBar{mControlsBar.Get()};

		if (ControlsBar == nullptr) {
			return false;
		}

		const bool KeysDiffer{Set == Engine::EControlsPromptSet::Controls && ControlsBar->GetControlsKeys() != KeyMask};

		if (ControlsBar->GetPromptSet() != Set || KeysDiffer) {
			if (!ControlsBar->IsSlidDown()) {
				ControlsBar->SlideOut();

				return false;
			}

			ControlsBar->SetPromptSet(Set);
			ControlsBar->SetControlsKeys(KeyMask);
		}

		ControlsBar->SlideIn();

		return true;
	}

	const Engine::UStageClearSubsystem* AGameplayHUD::GetStageClear() const {
		const Engine::UWorld* World{GetWorld()};

		return World != nullptr ? World->GetSubsystem<Engine::UStageClearSubsystem>() : nullptr;
	}

	void AGameplayHUD::HandlePauseInput() {
		Engine::UPauseMenuWidget* PauseMenu{mPauseMenu.Get()};
		Engine::UWorld* World{GetWorld()};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

		// Shift를 함께 눌러도 Escape 눌림으로 잡힌다. 에디터 PIE는 Shift+Esc로 정지하지 않으므로 그걸로 시험한다
		// 루트 아이템 도움말 창이 떠 있으면 Esc는 그 창이 닫기로 처리한다
		if (PauseMenu == nullptr || PauseMenu->IsOpen() || IsPickupHelpOpen() || Input == nullptr || !Input->WasPressed(Core::EKey::Escape, Core::EInputRoute::Game)) {
			return;
		}

		// 화면 전환 중에는 띄우지 않는다
		if (IsScreenTransitioning()) {
			return;
		}

		PauseMenu->Open();
	}
}
