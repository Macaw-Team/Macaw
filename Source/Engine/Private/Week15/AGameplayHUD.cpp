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
#include "Engine/GameLogic/AEscapeConveyor.h"
#include "Engine/Component/UStaticMeshComponent.h"
#include "Core/Math/FMatrix.h"
#include "Engine/GameLogic/AEscapeGoalVolume.h"
#include "Engine/GameLogic/AEscapeSwitch.h"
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
#include "Engine/Week15/UHeavenTransitionSubsystem.h"
#include "Engine/Week15/UStageClearSubsystem.h"
#include "Engine/Week15/UStageFailSubsystem.h"
#include "Engine/Week15/UTutorialRecordSubsystem.h"
#include "Engine/Week15/ALava.h"
#include "Engine/Week15/ULavaGaugeWidget.h"
#include "Engine/Week15/UVipStatusWidget.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Engine {
	namespace {
		// 추락 방향 표시는 화면 가장자리를 붉게 덮으므로 다른 인게임 위젯 아래에 둔다
		constexpr Int32 FallDirectionZOrder{-100};
		// 루트 아이템 도움말 창은 클리어 배너(900) 위, 일시정지 메뉴 아래에 둔다
		constexpr Int32 PickupHelpZOrder{1050};
		// 플레이어가 안 눌린 구출 발판에 이 거리(m, 수평) 안으로 들어오면 구출 발판 안내를 띄운다
		constexpr float RescueSwitchHelpRadius{8.0f};
		// 구출 발판 안내는 발판이 처음 나오는 이 맵에서만 띄운다
		constexpr const char* RescueSwitchHelpScenePath{"Maps/FlowTest5.masset"};
		// 명령 전환 안내를 띄운 뒤 Q나 E를 누르고 나서 내리기까지의 시간(초)
		constexpr float CommandSwitchHintHideSeconds{1.0f};
		// 점프를 얻은 뒤 점프 도움말에 이어 띄우는 명령 전환 도움말
		constexpr const char* CommandSwitchHelpTitle{"명령 전환"};
		constexpr const char* CommandSwitchHelpBody{"QE로 명령어를 바꿀 수 있습니다"};
		constexpr const char* CommandSwitchHelpDemoPath{"UI/Demos/demo_qe.gif"};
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

		// 반복음 볼륨을 목표로 부드럽게 옮긴다. 처음 들려야 할 때 0 볼륨으로 틀어 두고 이후로는 볼륨만 바꾼다
		void FollowLoopVolume(Engine::UAudioSubsystem& Audio, const char* Path, Uint32& LoopId, float& Volume, float Target, float FollowRate, float DeltaTime) {
			Volume += (Target - Volume) * std::min(1.0f, std::max(0.0f, DeltaTime) * FollowRate);

			if (LoopId == 0 && Target > 0.0f) {
				LoopId = Audio.PlayLoop2D(Path, 0.0f);
			}

			Audio.SetLoopVolume(LoopId, Volume);
		}

		// 컨베이어 판(XY)까지의 수평 거리(m). 판 위면 0
		float GetDistanceToConveyor(const Engine::AEscapeConveyor& Conveyor, const FVector& Location) {
			const Engine::UStaticMeshComponent* Surface{Conveyor.GetSurface()};

			if (Surface == nullptr) {
				return std::numeric_limits<float>::max();
			}

			// 판의 월드 행렬로 단위 정육면체 공간에 옮겨 XY를 ±0.5 안으로 잘라 가장 가까운 점을 구한다
			const FMatrix World{Surface->GetWorldMatrix()};
			FMatrix Inverse{};

			if (!World.TryInverse(Inverse)) {
				return std::numeric_limits<float>::max();
			}

			FVector Local{Inverse.TransformPosition(Location)};
			Local.x = std::clamp(Local.x, -0.5f, 0.5f);
			Local.y = std::clamp(Local.y, -0.5f, 0.5f);

			const FVector Closest{World.TransformPosition(Local)};
			const float DeltaX{Closest.x - Location.x};
			const float DeltaY{Closest.y - Location.y};

			return std::sqrt(DeltaX * DeltaX + DeltaY * DeltaY);
		}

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

		if (const Engine::UGameInstance* GameInstance{GetWorld() != nullptr ? GetWorld()->GetGameInstance() : nullptr}) {
			mLoopAudio = CoreUObject::MakeObjectRef(GameInstance->GetSubsystem<Engine::UAudioSubsystem>());

			// 재시작하면 이 시점의 명령으로 되돌린다(이번 스테이지에서 얻은 명령은 다시 얻어야 함)
			if (Engine::UTutorialRecordSubsystem* Record{GameInstance->GetSubsystem<Engine::UTutorialRecordSubsystem>()}) {
				Record->SnapshotStageEntryCommands(*GameInstance);
			}
		}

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
		UpdateAmbientSounds(DeltaTime);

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
		OpenCommandSwitchHelp();
		UpdateRescueSwitchHelp();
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
		// 장면 전환·재시작 때는 월드가 게임 인스턴스와 먼저 끊긴 뒤 불리므로 BeginPlay에서 받아 둔 오디오를 쓴다
		if (Engine::UAudioSubsystem* Audio{mLoopAudio.Get()}) {
			Audio->StopLoop(mCrowdWalkLoop);
			Audio->StopLoop(mSizzleLoop);
			Audio->StopLoop(mLavaLoop);
			Audio->StopLoop(mConveyorLoop);
		}

		// 스테이지 음악은 다음 스테이지에서 이어지도록 멈추지 않는다
		mCrowdWalkLoop = 0;
		mSizzleLoop = 0;
		mLavaLoop = 0;
		mConveyorLoop = 0;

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

	bool AGameplayHUD::OpenCustomHelp(const Core::FString& Title, const Core::FString& Body, const Core::FString& DemoPath) {
		const Engine::UPauseMenuWidget* PauseMenu{mPauseMenu.Get()};
		const Engine::UStageClearSubsystem* StageClear{GetStageClear()};
		Engine::UPickupHelpOverlayWidget* Help{mPickupHelp.Get()};

		if (Help == nullptr || mCutsceneMode || IsIntroTourActive() || IsScreenTransitioning() || (PauseMenu != nullptr && PauseMenu->IsOpen()) ||
			(StageClear != nullptr && StageClear->IsStageClearActive())) {
			return false;
		}

		return Help->OpenCustomHelp(Title, Body, DemoPath);
	}

	bool AGameplayHUD::PreloadCustomHelpDemo(const Core::FString& DemoPath) {
		Engine::UPickupHelpOverlayWidget* Help{mPickupHelp.Get()};

		if (Help == nullptr) {
			return false;
		}

		Help->PreloadCustomDemo(DemoPath);

		return true;
	}

	bool AGameplayHUD::PreloadCommandPlacementHelp() {
		Engine::UPickupHelpOverlayWidget* Help{mPickupHelp.Get()};

		return Help != nullptr && Help->PreloadPlacementDemos();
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

	void AGameplayHUD::NotifyPickupCollected(Engine::EEscapeCommand Command) {
		mPendingPickupHelp = Command;
	}

	void AGameplayHUD::HandlePickupCollected() {
		if (mPendingPickupHelp == Engine::EEscapeCommand::None) {
			return;
		}

		const Engine::UStageClearSubsystem* StageClear{GetStageClear()};
		Engine::UPickupHelpOverlayWidget* PickupHelp{mPickupHelp.Get()};

		// 지금 못 열면 예약을 남겨 두고 다음 Tick에 다시 시도한다
		if (PickupHelp == nullptr || IsPickupHelpOpen() || IsScreenTransitioning() || (StageClear != nullptr && StageClear->IsStageClearActive())) {
			return;
		}

		const Engine::EEscapeCommand Command{mPendingPickupHelp};
		mPendingPickupHelp = Engine::EEscapeCommand::None;

		// 이번 실행에서 이미 도움말을 본 명령(재시작 후 다시 줍는 경우 등)은 띄우지 않는다
		const Engine::UWorld* World{GetWorld()};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		Engine::UTutorialRecordSubsystem* Record{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UTutorialRecordSubsystem>() : nullptr};

		if (Record != nullptr) {
			if (Record->IsPickupHelpShown(Command)) {
				return;
			}

			Record->MarkPickupHelpShown(Command);
		}

		PickupHelp->Open(Command);

		// 점프를 얻으면 가진 명령이 둘 이상이 되므로 명령 전환을 알려 준다
		if (Command == Engine::EEscapeCommand::Jump) {
			mKeysAfterPickupHelp = Engine::ControlsKey::ChangeCommand;
			mCommandSwitchHelpPending = true;
			// 점프 도움말을 보는 동안 읽어 두어 이어서 열 때 바로 보이게 한다
			PickupHelp->PreloadCustomDemo(CommandSwitchHelpDemoPath);
		}
	}

	void AGameplayHUD::OpenCommandSwitchHelp() {
		if (!mCommandSwitchHelpPending || IsPickupHelpOpen()) {
			return;
		}

		// 화면 전환·일시정지 메뉴 등으로 지금 못 열면 다음 Tick에 다시 시도한다
		if (OpenCustomHelp(CommandSwitchHelpTitle, CommandSwitchHelpBody, CommandSwitchHelpDemoPath)) {
			mCommandSwitchHelpPending = false;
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

	void AGameplayHUD::UpdateRescueSwitchHelp() {
		if (mRescueSwitchHelpDone) {
			return;
		}

		const Engine::UWorld* World{GetWorld()};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		Engine::UTutorialRecordSubsystem* Record{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UTutorialRecordSubsystem>() : nullptr};

		if (World == nullptr || Record == nullptr) {
			return;
		}

		// 이번 실행에서 이미 보여 줬으면(앞 맵·재시작 포함) 다시 띄우지 않는다
		if (Record->IsRescueSwitchHelpShown()) {
			mRescueSwitchHelpDone = true;
			return;
		}

		// 레벨의 액터가 모두 준비된 첫 Tick에 발판을 한 번만 찾는다
		if (!mRescueSwitchesSearched) {
			mRescueSwitchesSearched = true;

			// 발판이 처음 나오는 맵이 아니면 안내하지 않는다
			if (UStageFailSubsystem::ResolveCurrentScenePath(World) != RescueSwitchHelpScenePath) {
				mRescueSwitchHelpDone = true;
				return;
			}

			for (const Engine::ULevel* Level : World->GetActiveLevels()) {
				if (Level == nullptr) {
					continue;
				}

				for (const auto& Actor : Level->GetActors()) {
					Engine::AEscapeSwitch* Switch{CoreUObject::Cast<Engine::AEscapeSwitch>(Actor.get())};

					if (Switch != nullptr && !Switch->IsPendingDestroy()) {
						mRescueSwitches.push_back(CoreUObject::MakeObjectRef(Switch));
					}
				}
			}

			if (mRescueSwitches.empty()) {
				mRescueSwitchHelpDone = true;
				return;
			}
		}

		const Engine::APlayerController* Controller{World->GetFirstPlayerController()};
		const Engine::APawn* Pawn{Controller != nullptr ? Controller->GetPawn() : nullptr};

		if (Pawn == nullptr) {
			return;
		}

		const FVector PawnLocation{Pawn->GetActorLocation()};
		bool Near{};

		for (const auto& SwitchRef : mRescueSwitches) {
			const Engine::AEscapeSwitch* Switch{SwitchRef.Get()};

			if (Switch == nullptr || Switch->IsPendingDestroy() || Switch->IsPressed() || !Switch->IsSwitchEnabled()) {
				continue;
			}

			const FVector SwitchLocation{Switch->GetActorLocation()};
			const float DeltaX{SwitchLocation.x - PawnLocation.x};
			const float DeltaY{SwitchLocation.y - PawnLocation.y};

			if (DeltaX * DeltaX + DeltaY * DeltaY <= RescueSwitchHelpRadius * RescueSwitchHelpRadius) {
				Near = true;
				break;
			}
		}

		if (!Near) {
			return;
		}

		// 다른 창이 떠 있거나 화면 전환·클리어 중이면 다음 Tick에 다시 본다
		const Engine::UPauseMenuWidget* PauseMenu{mPauseMenu.Get()};
		const Engine::UStageClearSubsystem* StageClear{GetStageClear()};
		Engine::UPickupHelpOverlayWidget* Help{mPickupHelp.Get()};

		if (Help == nullptr || IsPickupHelpOpen() || IsScreenTransitioning() || (PauseMenu != nullptr && PauseMenu->IsOpen()) ||
			(StageClear != nullptr && StageClear->IsStageClearActive())) {
			return;
		}

		if (Help->OpenRescueSwitchHelp()) {
			Record->MarkRescueSwitchHelpShown();
			mRescueSwitchHelpDone = true;
		}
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

		// 클리어 연출이 시작되면 큰 불꽃놀이를 한 번 낸다(음악은 UpdateAmbientSounds가 끈다)
		if (Muted && !mStageClearSoundPlayed) {
			mStageClearSoundPlayed = true;
			Engine::PlayWeek15Sound(World, Engine::Week15Sound::StageClearFireworks, 0.8f);
		}

		// 탈출 종소리는 클리어 연출 중에도 이어서 낸다. 실패 연출 중에는 내지 않는다
		const Engine::UStageFailSubsystem* StageFail{World->GetSubsystem<Engine::UStageFailSubsystem>()};
		UpdateEscapePing(*Crowd, StageFail != nullptr && StageFail->IsStageFailed(), DeltaTime);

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

	void AGameplayHUD::UpdateEscapePing(const Engine::UCrowdSubsystem& Crowd, bool Muted, float DeltaTime) {
		// 종소리 사이의 최소 간격(초). 한꺼번에 들어와도 이 간격으로 한 번씩만 울린다
		constexpr float EscapePingInterval{0.08f};
		constexpr float EscapePingVolume{0.35f};
		// 0명일 때부터 전원 탈출까지 올라갈 5음 음계의 칸 수. 10이면 두 옥타브(반음 24개)
		constexpr Uint32 PentatonicSteps{10};
		// 5음 음계(도 레 미 솔 라)의 반음 위치
		constexpr float Pentatonic[]{0.0f, 2.0f, 4.0f, 7.0f, 9.0f};

		mEscapePingCooldown = std::max(0.0f, mEscapePingCooldown - std::max(0.0f, DeltaTime));

		const Uint32 Arrived{Crowd.GetArrivedCount()};
		const bool NewArrival{Arrived > mLastArrivedCount};

		// 처음 Tick에는 지금 값만 받아 두고(mCrowdSoundsSynced), 쿨다운 중이면 다음 기회에 최신 인원으로 낸다
		if (!NewArrival || mEscapePingCooldown > 0.0f) {
			mLastArrivedCount = std::min(mLastArrivedCount, Arrived);
			return;
		}

		mLastArrivedCount = Arrived;

		if (!mCrowdSoundsSynced || Muted) {
			return;
		}

		// 이번 스테이지 전체 인원: 남은 사람 + 아직 안 나온 사람 + 탈출·추락·용암으로 사라진 사람
		const Uint32 Total{Crowd.GetAgentCount() + Crowd.GetPendingSpawnCount() + Arrived + Crowd.GetFellCount() + Crowd.GetBurnedCount()};
		const float Ratio{Total > 0 ? std::min(1.0f, static_cast<float>(Arrived) / static_cast<float>(Total)) : 0.0f};
		const Uint32 Step{std::min(PentatonicSteps, static_cast<Uint32>(Ratio * static_cast<float>(PentatonicSteps)))};
		const float Semitones{12.0f * static_cast<float>(Step / 5) + Pentatonic[Step % 5]};
		const float Pitch{std::pow(2.0f, Semitones / 12.0f)};

		const Engine::UWorld* World{GetWorld()};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};

		if (Engine::UAudioSubsystem* Audio{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UAudioSubsystem>() : nullptr}) {
			Audio->PlaySound2D(Engine::Week15Sound::CrowdEscapePing, EscapePingVolume, Pitch);
		}

		mEscapePingCooldown = EscapePingInterval;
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

		if (Crowd != nullptr && Pawn != nullptr && World->GetPlayState() == Engine::EWorldPlayState::Playing && !IsStageOver()) {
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

	void AGameplayHUD::UpdateAmbientSounds(float DeltaTime) {
		// 용암: 플레이어가 표면 위 LavaNear(m) 안이면 가장 크고, LavaFar(m)부터는 가장 작게 깔린다
		constexpr float LavaNear{1.5f};
		constexpr float LavaFar{20.0f};
		constexpr float LavaMinVolume{0.08f};
		constexpr float LavaMaxVolume{0.45f};
		// 컨베이어: 움직이는 판 위면 가장 크고, ConveyorHearDistance(m) 밖에서는 들리지 않는다
		constexpr float ConveyorHearDistance{12.0f};
		constexpr float ConveyorMaxVolume{0.35f};
		// 스테이지 음악 볼륨
		constexpr float MusicVolume{0.3f};
		// 목표 볼륨을 따라가는 빠르기(1/초)
		constexpr float AmbientFollowRate{3.0f};
		constexpr float MusicFollowRate{1.5f};

		const Engine::UWorld* World{GetWorld()};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		Engine::UAudioSubsystem* Audio{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UAudioSubsystem>() : nullptr};

		if (Audio == nullptr) {
			return;
		}

		// 레벨의 액터가 모두 준비된 첫 Tick에 한 번만 찾는다
		if (!mAmbientSearched) {
			mAmbientSearched = true;

			if (Engine::ALava* Lava{FindFirstActor<Engine::ALava>(*World)}) {
				mAmbientLava = CoreUObject::MakeObjectRef(Lava);
			}

			for (const Engine::ULevel* Level : World->GetActiveLevels()) {
				if (Level == nullptr) {
					continue;
				}

				for (const auto& Actor : Level->GetActors()) {
					Engine::AEscapeConveyor* Conveyor{CoreUObject::Cast<Engine::AEscapeConveyor>(Actor.get())};

					if (Conveyor != nullptr && !Conveyor->IsPendingDestroy()) {
						mAmbientConveyors.push_back(CoreUObject::MakeObjectRef(Conveyor));
					}
				}
			}
		}

		float LavaTarget{};
		float ConveyorTarget{};
		const Engine::APlayerController* Controller{World->GetFirstPlayerController()};
		const Engine::APawn* Pawn{Controller != nullptr ? Controller->GetPawn() : nullptr};

		if (Pawn != nullptr && World->GetPlayState() == Engine::EWorldPlayState::Playing && !IsStageOver()) {
			const FVector Location{Pawn->GetActorLocation()};

			if (const Engine::ALava* Lava{mAmbientLava.Get()}) {
				const float Height{Location.z - Engine::ALava::GetFootOffset(Pawn) - Lava->GetSurfaceZ()};
				const float Closeness{std::clamp(1.0f - (Height - LavaNear) / (LavaFar - LavaNear), 0.0f, 1.0f)};
				LavaTarget = LavaMinVolume + (LavaMaxVolume - LavaMinVolume) * Closeness;
			}

			for (const auto& ConveyorRef : mAmbientConveyors) {
				const Engine::AEscapeConveyor* Conveyor{ConveyorRef.Get()};

				// 꺼져 있거나 속도가 0인 판은 소리를 내지 않는다
				if (Conveyor == nullptr || Conveyor->GetFlowVelocity().LengthSquared() <= 0.0f) {
					continue;
				}

				const float Distance{GetDistanceToConveyor(*Conveyor, Location)};
				ConveyorTarget = std::max(ConveyorTarget, ConveyorMaxVolume * std::clamp(1.0f - Distance / ConveyorHearDistance, 0.0f, 1.0f));
			}
		}

		FollowLoopVolume(*Audio, Engine::Week15Sound::LavaAmbientLoop, mLavaLoop, mLavaVolume, LavaTarget, AmbientFollowRate, DeltaTime);
		FollowLoopVolume(*Audio, Engine::Week15Sound::ConveyorLoop, mConveyorLoop, mConveyorVolume, ConveyorTarget, AmbientFollowRate, DeltaTime);

		// 클리어 연출이 시작되면 음악을 빠르게 줄여 멈춘다. 다음 스테이지 HUD가 처음부터 다시 튼다
		const Engine::UStageClearSubsystem* StageClear{GetStageClear()};

		if (StageClear != nullptr && StageClear->IsStageClearActive()) {
			constexpr float MusicStopRate{4.0f};
			mMusicVolume = std::max(0.0f, mMusicVolume - std::max(0.0f, DeltaTime) * MusicStopRate * MusicVolume);

			if (mMusicVolume <= 0.0f) {
				Audio->StopMusic();
			} else {
				Audio->SetMusicVolume(mMusicVolume);
			}

			return;
		}

		// 컷씬(시작 연출, 천국) 중에는 연출 소리가 잘 들리게 음악을 줄여 끈다
		const float MusicTarget{mCutsceneMode ? 0.0f : MusicVolume};

		if (mMusicVolume < 0.0f) {
			mMusicVolume = MusicTarget;
		}

		mMusicVolume += (MusicTarget - mMusicVolume) * std::min(1.0f, std::max(0.0f, DeltaTime) * MusicFollowRate);
		Audio->PlayMusic(Engine::Week15Sound::GameplayMusic, mMusicVolume);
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

			// 마지막 맵(맵 위 천국)은 클릭으로 다음 스테이지에 가지 않고 천국 연출로 끝나므로 계속 안내를 띄우지 않는다
			if (StageClear->IsAwaitingContinue() && !Engine::UHeavenTransitionSubsystem::IsHeavenStage(GetWorld())) {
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

	bool AGameplayHUD::IsStageOver() const {
		const Engine::UWorld* World{GetWorld()};
		const Engine::UStageClearSubsystem* StageClear{GetStageClear()};
		const Engine::UStageFailSubsystem* StageFail{World != nullptr ? World->GetSubsystem<Engine::UStageFailSubsystem>() : nullptr};

		return (StageClear != nullptr && StageClear->IsStageClearActive()) || (StageFail != nullptr && StageFail->IsStageFailed());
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
