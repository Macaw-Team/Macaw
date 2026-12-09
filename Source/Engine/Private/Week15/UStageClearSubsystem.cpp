#include "Engine/Week15/UStageClearSubsystem.h"

#include "Core/Input.h"
#include "Core/Log/Log.h"
#include "Core/Math/FBox.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "Core/Math/FTransform.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/ACameraActor.h"
#include "Engine/APawn.h"
#include "Engine/APlayerCameraManager.h"
#include "Engine/APlayerController.h"
#include "Engine/Component/UBoxComponent.h"
#include "Engine/Component/UCameraComponent.h"
#include "Engine/Component/UStaticMeshComponent.h"
#include "Engine/EPlayerInputMode.h"
#include "Engine/EViewTargetBlendFunction.h"
#include "Engine/FWorldContext.h"
#include "Engine/Crowd/ACrowdSpawner.h"
#include "Engine/Crowd/FCrowdSettings.h"
#include "Engine/GameLogic/AEscapeGoalVolume.h"
#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/ULevel.h"
#include "Engine/UWorld.h"
#include "Engine/UWorldSettings.h"
#include "Engine/Subsystem/UScreenTransitionSubsystem.h"
#include "Engine/AHUD.h"
#include "Engine/Week15/AMainMenuGameMode.h"
#include "Engine/Week15/AStageTimer.h"
#include "Engine/Week15/UFastForwardSubsystem.h"
#include "Engine/Week15/ULevelSelectOverlayWidget.h"
#include "Engine/Week15/AStageClearCameraArea.h"
#include "Engine/Week15/UStageClearBannerWidget.h"
#include "Engine/Week15/UStageFailSubsystem.h"
#include "Engine/Week15/AHeavenDirector.h"
#include "Engine/Week15/UHeavenTransitionSubsystem.h"
#include "Engine/Week15/UVipRecordSubsystem.h"
#include "Engine/Week15/Week15Levels.h"
#include "CoreUObject/Reflection/NewObject.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <string>

namespace Engine {

	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogStageClear, Log, All);

		// 플레이어 시점에서 궤도 카메라로 블렌드하는 시간(초)
		constexpr float BlendSeconds{1.5f};
		// 공전 속도(도/초)
		constexpr float OrbitDegreesPerSecond{30.0f};
		// 수평면에서 내려다보는 각도(도)
		constexpr float ElevationDegrees{35.0f};
		// 맵 바운딩 구가 화면에 딱 맞는 거리에 곱하는 배율
		constexpr float DistanceScale{0.5f};

		constexpr float RadiansPerDegree{3.14159265358979f / 180.0f};
		// 플레이어 카메라를 얻지 못했을 때 쓰는 수직 시야각(도)
		constexpr float FallbackFieldOfViewDegrees{60.0f};
		// 너무 작은 맵에서도 카메라가 중심에 붙지 않도록 하는 최소 반지름
		constexpr float MinimumRadius{1.0f};
		// 스테이지별 구출 인원 세션 키 앞부분. 뒤에 Week15 스테이지 목록 번호가 붙는다(예: "Week15.StageRescued.3")
		constexpr const char* StageRescuedKeyPrefix{"Week15.StageRescued."};

		// 스테이지별 추락(용암 포함) 인원 세션 키 앞부분
		constexpr const char* StageFellKeyPrefix{"Week15.StageFell."};

		Core::FString MakeStageRescuedKey(Int32 LevelIndex) {
			return Core::FString{StageRescuedKeyPrefix} + std::to_string(LevelIndex);
		}

		Core::FString MakeStageFellKey(Int32 LevelIndex) {
			return Core::FString{StageFellKeyPrefix} + std::to_string(LevelIndex);
		}

		// 스테이지 선택 오버레이를 다른 HUD 위젯보다 위에 둔다
		constexpr Int32 StageSelectZOrder{1000};
		// 클리어 배너는 다른 HUD 위젯보다 위, 스테이지 선택 오버레이보다 아래에 둔다
		constexpr Int32 BannerZOrder{900};
		// 수동 조작으로 더할 수 있는 높이각 범위(도)와, 최종 높이각의 한계(도)
		constexpr float ManualElevationLimitDegrees{50.0f};
		constexpr float MinimumElevationDegrees{-10.0f};
		constexpr float MaximumElevationDegrees{85.0f};

		// 우클릭 드래그 한 픽셀당 돌아가는 각도(도). 공전과 자유카메라 시선이 같이 쓴다
		constexpr float ManualDegreesPerPixel{0.25f};
		// 마지막 조작 뒤 자동 공전이 다시 시작하기까지의 시간(초)
		constexpr float ManualResumeSeconds{1.0f};
		// 자유카메라 이동 속도(초당 월드 단위). Shift를 누르면 FreeFastMultiplier배
		constexpr float FreeSpeed{30.0f};
		// 자유카메라 Shift 가속 배율, 휠 한 칸 이동 거리가 이동 속도의 몇 초 분량인지, 시선 피치 한계(도)
		constexpr float FreeFastMultiplier{3.0f};
		constexpr float FreeWheelSeconds{0.25f};
		constexpr float FreePitchLimitDegrees{89.0f};
	}

	UStageClearSubsystem::UStageClearSubsystem() = default;

	UStageClearSubsystem::~UStageClearSubsystem() = default;

	void UStageClearSubsystem::Deinitialize() {
		// 월드가 종료되며 액터를 정리하므로 참조만 비운다
		mPhase = EPhase::Idle;
		mClearConditionHandled = false;
		mGoalHandled = false;
		mAwaitingLava = false;
		mExhaustHandled = false;
		mAwaitingLavaSeconds = 0.0f;
		mAwaitingArrivedCount = 0;
		mNoRescueFailed = false;
		mBannerPending = false;
		mRecordedRescued = ~0u;
		mRecordedFell = ~0u;
		mRecordChecked = false;
		mOrbitCamera = {};
		mCameraArea = {};
		mStageSelect = {};
		mBanner = {};

		Engine::UWorldSubsystem::Deinitialize();
	}

	void UStageClearSubsystem::Tick(float DeltaTime) {
		Engine::UWorldSubsystem::Tick(DeltaTime);

		// 배속 중에도 공전은 원래 속도로 돈다
		const Engine::UWorld* TickWorld{GetWorld()};
		const Engine::UFastForwardSubsystem* FastForward{TickWorld != nullptr ? TickWorld->GetSubsystem<Engine::UFastForwardSubsystem>() : nullptr};
		const float TimeScale{FastForward != nullptr ? FastForward->GetScale() : 1.0f};
		const float Step{std::isfinite(DeltaTime) ? std::max(DeltaTime, 0.0f) / TimeScale : 0.0f};

		// TEMP: 골까지 가지 않고 클리어 연출을 확인하는 F9 트리거. 테스트가 끝나면 지운다
		if (mPhase == EPhase::Idle) {
			const Engine::UWorld* World{GetWorld()};
			const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

			// EKey에 F9가 없어 Win32 가상 키 코드(VK_F9)를 그대로 쓴다
			if (Input != nullptr && Input->WasPressed(static_cast<Core::EKey>(0x78), Core::EInputRoute::Game)) {
				StartStageClear();
			}
		}

		ApplyCarriedCrowd();

		mAwaitingLavaSeconds = mAwaitingLava ? mAwaitingLavaSeconds + Step : 0.0f;

		// 기다리는 동안 누가 새로 탈출했으면 아직 군중이 오고 있는 것이므로 늦은 배속(LavaRushLateScale)까지 남은 시간을 처음부터 다시 잰다
		if (const Engine::UCrowdSubsystem* AwaitCrowd{TickWorld != nullptr ? TickWorld->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr}) {
			const Uint32 Arrived{AwaitCrowd->GetArrivedCount()};

			if (mAwaitingLava && Arrived > mAwaitingArrivedCount) {
				mAwaitingLavaSeconds = 0.0f;
			}

			mAwaitingArrivedCount = Arrived;
		}

		if (mAwaitingLava) {
			const Engine::AStageTimer* Timer{Engine::AStageTimer::FindInWorld(GetWorld())};

			// 맵에 걷는 군중이 한 명도 안 남으면 용암이 다 차오르기를 기다리지 않는다
			if (Timer == nullptr || Timer->IsExpired() || IsCrowdExhausted()) {
				mAwaitingLava = false;

				// 스테이지가 끝났는데 한 명도 못 구했으면 클리어가 아니라 실패다
				// 천국으로 넘어가는 맵도 같다. 천국 연출(UHeavenTransitionSubsystem)은 이 대기가 끝난 뒤 시작한다
				// 디버그용 구출 인원(AHeavenDirector)을 정했으면 실패하지 않고 천국으로 간다
				if (!HasCrowdArrived() && Engine::AHeavenDirector::GetDebugRescuedOverride(GetWorld()) == 0) {
					FailNoRescue();
				} else {
					CommitVipRecord();
				}
			}
		}

		// 용암을 기다리는 동안 첫 구출이 나오면 미뤄 둔 클리어 배너를 띄운다
		if (mBannerPending && !mNoRescueFailed && HasCrowdArrived()) {
			mBannerPending = false;
			ShowBanner();
		}

		if (mPhase == EPhase::Idle && !mGoalHandled && IsPlayerInGoal()) {
			mGoalHandled = StartStageClear();
		}

		if (mPhase == EPhase::Idle && !mClearConditionHandled && IsClearConditionMet()) {
			mClearConditionHandled = StartStageClear();
		}

		// 맵에 걷는 군중이 한 명도 안 남았다(전원 구출·사망): 용암 타이머를 기다리지 않고 바로 끝낸다
		// 구출한 사람이 있으면 클리어(제한 시간을 기다리지 않음), 없으면 실패
		// 플레이어가 죽어 되살아나는 중이면 받아 주지 않으므로, 처리될 때까지 매 Tick 다시 시도한다
		if (mPhase == EPhase::Idle && !mExhaustHandled && IsCrowdExhausted()) {
			if (HasCrowdArrived() || Engine::AHeavenDirector::GetDebugRescuedOverride(GetWorld()) > 0) {
				// 제한 시간이 남았어도 용암을 기다리지 않는다. 기다리지 않는 판은 StartStageClear가 VIP 기록을 이미 남겼다
				mExhaustHandled = StartStageClear();

				if (mExhaustHandled && mAwaitingLava) {
					mAwaitingLava = false;
					CommitVipRecord();
				}
			} else {
				mExhaustHandled = FailNoRescue();
			}
		}

		UpdateRescuedRecord();

		switch (mPhase) {
			case EPhase::Idle:
			case EPhase::Leaving:
				break;

			case EPhase::Requested:
				if (!BeginOrbit()) {
					Reset();
				}
				break;

			case EPhase::Blending:
			case EPhase::WaitingForInput:
			case EPhase::SelectingStage: {
				// 오버레이 뒤에서도 공전을 계속해 흐린 배경이 천천히 움직이게 한다
				// 인간 구·로고가 있으면 그것을 본다: 구는 군중 설정의 속도로 둘레를 돌고, 로고는 정면에 멈춰 있다
				// 우클릭 드래그로 수동 조작한다. 스테이지 선택 오버레이가 입력을 쓰는 동안에는 받지 않는다
				if (mPhase == EPhase::SelectingStage) {
					mManualIdleSeconds += Step;
				} else if (mFreeCamera) {
					UpdateFreeCamera(Step);
				} else if (WasFreeMoveKeyDown()) {
					// WASD/QE를 누르면 지금 시점에서 자유카메라로 넘어간다
					EnterFreeCamera();
					UpdateFreeCamera(Step);
				} else {
					UpdateManualOrbit(Step);
				}

				// 수동 조작 중이거나 막 끝났을 때는 자동 공전을 멈춘다(재개하면 지금 시점에서 이어서 돈다). 자유카메라는 공전하지 않는다
				const bool AutoOrbit{!mFreeCamera && mManualIdleSeconds >= ManualResumeSeconds};

				{
					FVector CrowdCenter{};
					float CrowdWidth{};
					float CrowdHeight{};
					bool CrowdLogo{};
					const Engine::FCrowdSettings* CrowdSettings{};

					if (GetCrowdFocus(CrowdCenter, CrowdWidth, CrowdHeight, CrowdLogo, CrowdSettings)) {
						if (CrowdLogo) {
							mOrbitYawDegrees = CrowdSettings->mLogoYawDegrees;
						} else if (AutoOrbit) {
							mOrbitYawDegrees = std::fmod(mOrbitYawDegrees + CrowdSettings->mShowcaseSpinDegrees * Step, 360.0f);
						}
					} else if (AutoOrbit) {
						mOrbitYawDegrees = std::fmod(mOrbitYawDegrees + OrbitDegreesPerSecond * Step, 360.0f);
					}

					// 모든 맵에서 휠로 줌인·줌아웃한다. 스테이지 선택 오버레이가 떠 있을 때는 휠을 오버레이에 양보한다
					// 자유카메라에서는 휠이 앞뒤 이동이다
					if (mPhase != EPhase::SelectingStage && !mFreeCamera) {
						UpdateCrowdZoom(Step);
					}
				}

				if (!mFreeCamera) {
					UpdateOrbitCamera();
				}

				if (mPhase == EPhase::Blending) {
					const Engine::UWorld* World{GetWorld()};
					const Engine::APlayerCameraManager* CameraManager{World != nullptr ? World->GetPlayerCameraManager() : nullptr};

					if (CameraManager == nullptr || !CameraManager->IsBlending()) {
						mPhase = EPhase::WaitingForInput;
					}
				} else if (mPhase == EPhase::WaitingForInput && !mAwaitingLava && !mNoRescueFailed && !Engine::UHeavenTransitionSubsystem::IsHeavenStage(GetWorld())) {
					// 천국으로 넘어가는 맵(UHeavenTransitionSubsystem)은 스테이지 선택 창 없이 자동으로 넘어간다
					if (WasContinuePressed()) {
						DismissBanner();

						if (OpenStageSelect()) {
							mPhase = EPhase::SelectingStage;
						} else {
							const Engine::UWorld* World{GetWorld()};
							const Engine::UWorldSettings* WorldSettings{World != nullptr ? World->GetWorldSettings() : nullptr};
							LeaveStage(WorldSettings != nullptr ? WorldSettings->GetDefaultTargetMap() : Core::FString{});
						}
					}
				}
				// SelectingStage에서는 오버레이가 직접 입력을 받아 스테이지를 옮긴다
				break;
			}
		}
	}

	bool UStageClearSubsystem::StartStageClear() {
		const Engine::UWorld* World{GetWorld()};

		if (mPhase != EPhase::Idle || World == nullptr || World->GetPlayState() != Engine::EWorldPlayState::Playing) {
			return false;
		}

		// 메인 메뉴는 스테이지가 아니므로 클리어 연출을 하지 않는다
		if (CoreUObject::Cast<Engine::AMainMenuGameMode>(World->GetAuthGameMode()) != nullptr) {
			return false;
		}

		// 이미 실패해 타 죽는 중이거나 실패 화면이 떠 있으면 클리어하지 않는다
		if (const Engine::UStageFailSubsystem* StageFail{World->GetSubsystem<Engine::UStageFailSubsystem>()}; StageFail != nullptr && StageFail->IsStageFailed()) {
			return false;
		}

		mPhase = EPhase::Requested;

		const Engine::AStageTimer* Timer{Engine::AStageTimer::FindInWorld(World)};
		mAwaitingLava = Timer != nullptr && !Timer->IsExpired();

		// 용암이 차오르는 동안에도 VIP 결과가 바뀌므로, 기다리는 경우에는 다 차오른 뒤에 남긴다
		if (!mAwaitingLava) {
			CommitVipRecord();
		}

		return true;
	}

	bool UStageClearSubsystem::IsStageClearActive() const {
		return mPhase != EPhase::Idle;
	}

	bool UStageClearSubsystem::IsAwaitingContinue() const {
		return mPhase == EPhase::WaitingForInput && !mAwaitingLava && !mNoRescueFailed;
	}

	bool UStageClearSubsystem::FailNoRescue() {
		Engine::UWorld* World{GetWorld()};
		Engine::UStageFailSubsystem* StageFail{World != nullptr ? World->GetSubsystem<Engine::UStageFailSubsystem>() : nullptr};

		if (StageFail == nullptr || mNoRescueFailed) {
			return false;
		}

		if (!StageFail->StartNoRescueFail()) {
			return false;
		}

		// 클리어 연출 중이었으면 배너를 거두고, 궤도 카메라는 실패 화면 뒤에서 계속 돈다
		mNoRescueFailed = true;
		mBannerPending = false;
		mAwaitingLava = false;
		DismissBanner();

		MACAW_LOG(LogStageClear, Log, "[StageClear] The stage ended with nobody rescued; failing");

		return true;
	}

	Uint32 UStageClearSubsystem::GetCarriedFell(const Engine::UWorld* World) {
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};

		if (GameInstance == nullptr) {
			return 0;
		}

		const Int32 Current{Engine::Week15::FindCurrentLevelIndex(World)};
		const Int32 LevelCount{static_cast<Int32>(Engine::Week15::GetLevels().size())};
		Uint64 Total{};

		for (Int32 Index{}; Index < LevelCount; ++Index) {
			Core::FString Value{};

			if (Index >= Current && Current >= 0) {
				break;
			}

			if (!GameInstance->TryGetSessionValue(MakeStageFellKey(Index), Value) || Value.empty()) {
				continue;
			}

			Total += std::strtoull(Value.c_str(), nullptr, 10);
		}

		return static_cast<Uint32>(std::min<Uint64>(Total, std::numeric_limits<Uint32>::max()));
	}

	bool UStageClearSubsystem::GetStageRecord(const Engine::UWorld* World, Int32 LevelIndex, Uint32& OutRescued, Uint32& OutFell) {
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		Core::FString Rescued{};
		Core::FString Fell{};

		if (GameInstance == nullptr || LevelIndex < 0 || !GameInstance->TryGetSessionValue(MakeStageRescuedKey(LevelIndex), Rescued) || Rescued.empty()) {
			return false;
		}

		GameInstance->TryGetSessionValue(MakeStageFellKey(LevelIndex), Fell);
		OutRescued = static_cast<Uint32>(std::min<Uint64>(std::strtoull(Rescued.c_str(), nullptr, 10), std::numeric_limits<Uint32>::max()));
		OutFell = static_cast<Uint32>(std::min<Uint64>(std::strtoull(Fell.c_str(), nullptr, 10), std::numeric_limits<Uint32>::max()));

		return true;
	}

	void UStageClearSubsystem::ApplyCarriedCrowd() {
		if (mRecordChecked) {
			return;
		}

		Engine::UWorld* World{GetWorld()};
		Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};

		if (GameInstance == nullptr || World->GetPlayState() != Engine::EWorldPlayState::Playing) {
			return;
		}

		mRecordChecked = true;

		// 메인 메뉴는 스테이지가 아니다. 남긴 기록은 스테이지 선택 화면이 보여 주므로 지우지 않는다
		if (CoreUObject::Cast<Engine::AMainMenuGameMode>(World->GetAuthGameMode()) != nullptr) {
			return;
		}

		// 바로 앞 스테이지에서 구출한 사람들이 이 스테이지에 함께 온다. 다시 하기에도 같은 수가 온다
		const Int32 Current{Engine::Week15::FindCurrentLevelIndex(World)};
		Core::FString Value{};

		if (Current <= 0 || !GameInstance->TryGetSessionValue(MakeStageRescuedKey(Current - 1), Value) || Value.empty()) {
			return;
		}

		const Uint32 Carried{static_cast<Uint32>(std::min<Uint64>(std::strtoull(Value.c_str(), nullptr, 10), std::numeric_limits<Uint32>::max()))};

		if (Carried == 0) {
			return;
		}

		// 플레이 시작 때 사람을 만드는 첫 스포너(스위치를 기다리지 않는 것)에 더한다
		for (const Engine::ULevel* Level : World->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				Engine::ACrowdSpawner* Spawner{CoreUObject::Cast<Engine::ACrowdSpawner>(Actor.get())};

				if (Spawner == nullptr || Spawner->IsPendingDestroy() || !Spawner->SpawnsOnBeginPlay()) {
					continue;
				}

				if (Spawner->SpawnExtra(Carried)) {
					MACAW_LOG(LogStageClear, Log, "[StageClear] {} people rescued in the previous stage join at '{}'", Carried, Spawner->GetName());
				}

				return;
			}
		}

		MACAW_LOG(LogStageClear, Warning, "[StageClear] No begin-play crowd spawner; {} carried people are not added", Carried);
	}

	void UStageClearSubsystem::UpdateRescuedRecord() {
		const Engine::UWorld* World{GetWorld()};
		Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};

		// 클리어 연출 중에만 남긴다. 실패한 판(구출 0명, 제한 시간, 목숨)은 남기지 않으므로 다시 하기를 해도 앞 스테이지 값은 그대로다
		if (GameInstance == nullptr || mPhase == EPhase::Idle || mNoRescueFailed) {
			return;
		}

		if (const Engine::UStageFailSubsystem* StageFail{World->GetSubsystem<Engine::UStageFailSubsystem>()}; StageFail != nullptr && StageFail->IsStageFailed()) {
			return;
		}

		const Engine::UCrowdSubsystem* Crowd{World->GetSubsystem<Engine::UCrowdSubsystem>()};
		const Int32 Current{Engine::Week15::FindCurrentLevelIndex(World)};

		if (Crowd == nullptr || Current < 0) {
			return;
		}

		const Uint32 Rescued{Crowd->GetArrivedCount()};
		const Uint32 Fell{Crowd->GetFellCount() + Crowd->GetBurnedCount()};

		// 천국 연출이 군중을 치우면(Stop) 수가 0으로 돌아가므로 처음 쓴 뒤에는 줄어든 값으로 덮지 않는다
		bool Changed{};

		if (mRecordedRescued == ~0u || Rescued > mRecordedRescued) {
			mRecordedRescued = Rescued;
			const Core::FString Value{std::to_string(Rescued)};
			Core::FString Old{};
			Changed |= !GameInstance->TryGetSessionValue(MakeStageRescuedKey(Current), Old) || Old != Value;
			GameInstance->SetSessionValue(MakeStageRescuedKey(Current), Value);
		}

		if (mRecordedFell == ~0u || Fell > mRecordedFell) {
			mRecordedFell = Fell;
			const Core::FString Value{std::to_string(Fell)};
			Core::FString Old{};
			Changed |= !GameInstance->TryGetSessionValue(MakeStageFellKey(Current), Old) || Old != Value;
			GameInstance->SetSessionValue(MakeStageFellKey(Current), Value);
		}

		// 앞 스테이지를 다시 해 기록이 바뀌었으면 뒤 스테이지들의 기록(구출·추락, 다음 판으로 넘길 인원)은 더 이상 맞지 않으므로 지운다
		if (Changed) {
			const Int32 LevelCount{static_cast<Int32>(Engine::Week15::GetLevels().size())};

			for (Int32 Index{Current + 1}; Index < LevelCount; ++Index) {
				GameInstance->RemoveSessionValue(MakeStageRescuedKey(Index));
				GameInstance->RemoveSessionValue(MakeStageFellKey(Index));
			}

			// 뒤 스테이지들의 VIP 구출 기록도 함께 지운다
			if (Engine::UVipRecordSubsystem* Records{GameInstance->GetSubsystem<Engine::UVipRecordSubsystem>()}) {
				Records->ResetLevelsAfter(Current);
			}
		}
	}

	bool UStageClearSubsystem::IsCrowdExhausted() const {
		const Engine::UWorld* World{GetWorld()};
		const Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};

		if (Crowd == nullptr || World->GetPlayState() != Engine::EWorldPlayState::Playing) {
			return false;
		}

		// 한 번도 사람이 나온 적 없는 맵(메인 메뉴, 이벤트로 군중을 만들기 전)은 끝난 것으로 보지 않는다
		const Uint64 Finished{static_cast<Uint64>(Crowd->GetArrivedCount()) + Crowd->GetFellCount() + Crowd->GetBurnedCount()};

		// 우리에 갇힌 사람은 스스로 나올 수 없으므로, 스위치를 밟을 수 있는 사람이 없으면 끝난 것이다
		if (Finished == 0 || Crowd->GetFreeCrowdCount() != 0) {
			return false;
		}

		// 스위치가 방금 눌려 우리가 열리는 중이면 곧 사람이 나오므로 기다린다
		for (const Engine::ULevel* Level : World->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				const Engine::ACrowdSpawner* Spawner{CoreUObject::Cast<Engine::ACrowdSpawner>(Actor.get())};

				if (Spawner != nullptr && !Spawner->IsPendingDestroy() && Spawner->IsReleasePending()) {
					return false;
				}
			}
		}

		return true;
	}

	bool UStageClearSubsystem::IsAwaitingLava() const {
		return mAwaitingLava;
	}

	float UStageClearSubsystem::GetAwaitingLavaSeconds() const {
		return mAwaitingLava ? mAwaitingLavaSeconds : 0.0f;
	}

	bool UStageClearSubsystem::IsPlayerInGoal() const {
		const Engine::UWorld* World{GetWorld()};
		const Engine::APlayerController* Controller{World != nullptr ? World->GetFirstPlayerController() : nullptr};
		const Engine::APawn* Pawn{Controller != nullptr ? Controller->GetPawn() : nullptr};

		if (Pawn == nullptr) {
			return false;
		}

		const FVector Location{Pawn->GetActorTransform().mLocation};

		for (const Engine::ULevel* Level : World->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				const Engine::AEscapeGoalVolume* Goal{CoreUObject::Cast<Engine::AEscapeGoalVolume>(Actor.get())};

				if (Goal == nullptr || Goal->IsPendingDestroy() || !Goal->IsGoalEnabled()) {
					continue;
				}

				const Engine::UBoxComponent* TriggerBox{Goal->GetTriggerBox()};

				if (TriggerBox == nullptr) {
					continue;
				}

				const FBox Bounds{TriggerBox->GetWorldBounds()};

				if (Location.x >= Bounds.mMinimum.x && Location.x <= Bounds.mMaximum.x &&
					Location.y >= Bounds.mMinimum.y && Location.y <= Bounds.mMaximum.y &&
					Location.z >= Bounds.mMinimum.z && Location.z <= Bounds.mMaximum.z) {
					return true;
				}
			}
		}

		return false;
	}

	void UStageClearSubsystem::CommitVipRecord() const {
		const Engine::UWorld* World{GetWorld()};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};

		if (Engine::UVipRecordSubsystem* Records{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UVipRecordSubsystem>() : nullptr}) {
			Records->CommitRun(World);

			// 다음 스테이지를 연다. 다음 맵이 목록에 없으면(마지막 스테이지) 모두 연다
			const Engine::UWorldSettings* WorldSettings{World->GetWorldSettings()};
			Records->UnlockLevel(WorldSettings != nullptr ? Engine::Week15::FindLevelIndex(WorldSettings->GetDefaultTargetMap()) : -1);
		}
	}

	bool UStageClearSubsystem::IsClearConditionMet() const {
		// 타이머가 있는 맵은 플레이어가 골에 들어가야만 클리어한다. 군중이 도착해도 끝나지 않고,
		// 골에 못 들어간 채 제한 시간이 끝나면(용암이 다 차오르면) 클리어가 아니라 실패다(UStageFailSubsystem)
		if (Engine::AStageTimer::FindInWorld(GetWorld()) != nullptr) {
			return false;
		}

		return HasCrowdArrived();
	}

	bool UStageClearSubsystem::HasCrowdArrived() const {
		const Engine::UWorld* World{GetWorld()};
		const Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};

		return Crowd != nullptr && Crowd->GetArrivedCount() > 0;
	}

	bool UStageClearSubsystem::BeginOrbit() {
		Engine::UWorld* World{GetWorld()};

		if (World == nullptr) {
			return false;
		}

		Engine::APlayerCameraManager* CameraManager{World->GetPlayerCameraManager()};

		if (CameraManager == nullptr) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] No player camera manager; cannot start the clear camera");
			return false;
		}

		float Radius{};
		Engine::AStageClearCameraArea* Area{Engine::AStageClearCameraArea::FindInWorld(World)};
		mCameraArea = CoreUObject::MakeObjectRef(Area);

		// 영역을 지정한 맵은 그 안에서 돌므로 맵 전체 크기를 구하지 않는다
		if (Area == nullptr && !ComputeMapBounds(mOrbitCenter, Radius)) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] No visible static mesh found; cannot frame the map");
			return false;
		}

		Engine::ACameraActor* Camera{CoreUObject::Cast<Engine::ACameraActor>(World->SpawnActor(Engine::ACameraActor::StaticClass()))};
		Engine::UCameraComponent* CameraComponent{Camera != nullptr ? Camera->GetCameraComponent() : nullptr};

		if (CameraComponent == nullptr) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] Could not spawn the orbit camera");
			return false;
		}

		mOrbitCamera = CoreUObject::MakeObjectRef(Camera);

		// 블렌드 중 시야각이 바뀌지 않도록 플레이어 카메라의 시야각을 그대로 쓴다
		float FieldOfViewDegrees{FallbackFieldOfViewDegrees};

		if (CameraManager->HasCameraCache()) {
			FieldOfViewDegrees = Core::Math::ToDegrees(CameraManager->GetFieldOfView());
			CameraComponent->SetFieldOfView(CameraManager->GetFieldOfView());
		}

		// 바운딩 구가 수직 시야각 안에 들어오는 거리. 가로 시야각은 보통 더 넓으므로 세로 기준으로 맞춘다
		const float HalfFieldOfView{std::clamp(FieldOfViewDegrees, 1.0f, 179.0f) * 0.5f * RadiansPerDegree};
		mFitDistance = std::max(Radius, MinimumRadius) / std::sin(HalfFieldOfView);
		mFieldOfViewDegrees = FieldOfViewDegrees;
		mCrowdZoom = 1.0f;
		mCrowdZoomTarget = 1.0f;
		mManualYawDegrees = 0.0f;
		mManualElevationDegrees = 0.0f;
		mManualIdleSeconds = 1.0e9f;
		mFreeCamera = false;

		// 플레이어가 보던 방향의 뒤쪽에서 공전을 시작해 블렌드가 자연스럽게 이어지게 한다
		const FRotator ViewRotation{CameraManager->GetCameraRotation()};
		mOrbitYawDegrees = std::fmod(ViewRotation.yaw + 180.0f, 360.0f);

		// 인간 구·로고가 있으면 로고는 정면에서 시작한다(구는 위처럼 플레이어가 보던 쪽에서)
		{
			FVector CrowdCenter{};
			float CrowdWidth{};
			float CrowdHeight{};
			bool CrowdLogo{};
			const Engine::FCrowdSettings* CrowdSettings{};

			if (GetCrowdFocus(CrowdCenter, CrowdWidth, CrowdHeight, CrowdLogo, CrowdSettings) && CrowdLogo) {
				mOrbitYawDegrees = CrowdSettings->mLogoYawDegrees;
			}
		}

		UpdateOrbitCamera();

		// 블렌드 시간은 월드 시간으로 흐르므로, 배속할 때는 그만큼 늘려 원래 속도로 보이게 한다
		// 천국으로 넘어가는 맵도 용암을 기다리는 동안 배속한다(천국 연출은 대기가 끝난 뒤 시작)
		const bool Rushing{mAwaitingLava};
		const float BlendWorldSeconds{Rushing ? BlendSeconds * Engine::UFastForwardSubsystem::LavaRushScale : BlendSeconds};

		// 맵 위 천국이 있는 맵(마지막 맵)은 공전 대신 출구를 비춘다. 남은 사람을 기다리는 동안 승천을 보여 주고, 끝나면 그 자리에서 하늘로 고개를 든다(AHeavenDirector)
		Engine::AHeavenDirector* StageHeaven{Engine::AHeavenDirector::FindStageDirector(World)};

		if ((StageHeaven == nullptr || !StageHeaven->StartStageFinale()) && !CameraManager->SetViewTargetWithBlend(Camera, Core::FTime::FromBase(BlendWorldSeconds), Engine::EViewTargetBlendFunction::Cubic)) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] Could not blend to the orbit camera");
			return false;
		}

		// 캐릭터 조작을 막는다. 다음 스테이지는 새 컨트롤러로 시작하므로 되돌리지 않는다
		if (Engine::APlayerController* Controller{World->GetFirstPlayerController()}) {
			Controller->SetInputMode(Engine::EPlayerInputMode::UIOnly);
		}

		const Engine::UWorldSettings* WorldSettings{World->GetWorldSettings()};

		if (WorldSettings == nullptr || WorldSettings->GetDefaultTargetMap().empty()) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] WorldSettings has no DefaultTargetMap; input will not leave this stage");
		}

		// 용암을 기다려야 하는데 아직 구출이 없으면 실패할 수도 있으므로 배너는 첫 구출 때 띄운다
		if (mAwaitingLava && !HasCrowdArrived() && Engine::AHeavenDirector::GetDebugRescuedOverride(World) == 0) {
			mBannerPending = true;
		} else {
			ShowBanner();
		}

		mPhase = EPhase::Blending;

		return true;
	}

	bool UStageClearSubsystem::ComputeMapBounds(FVector& OutCenter, float& OutRadius) const {
		const Engine::UWorld* World{GetWorld()};

		if (World == nullptr) {
			return false;
		}

		constexpr float Infinity{std::numeric_limits<float>::infinity()};
		FVector Minimum{Infinity, Infinity, Infinity};
		FVector Maximum{-Infinity, -Infinity, -Infinity};
		bool Found{};

		for (const Engine::ULevel* Level : World->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				if (Actor == nullptr || Actor->IsPendingDestroy()) {
					continue;
				}

				for (const auto& Component : Actor->GetComponents()) {
					const Engine::UStaticMeshComponent* Mesh{CoreUObject::Cast<Engine::UStaticMeshComponent>(Component.get())};

					if (Mesh == nullptr || Mesh->IsHiddenInGame()) {
						continue;
					}

					const FBox Bounds{Mesh->GetWorldBounds()};

					if (!std::isfinite(Bounds.mMinimum.x) || !std::isfinite(Bounds.mMinimum.y) || !std::isfinite(Bounds.mMinimum.z) ||
						!std::isfinite(Bounds.mMaximum.x) || !std::isfinite(Bounds.mMaximum.y) || !std::isfinite(Bounds.mMaximum.z)) {
						continue;
					}

					Minimum = {std::min(Minimum.x, Bounds.mMinimum.x), std::min(Minimum.y, Bounds.mMinimum.y), std::min(Minimum.z, Bounds.mMinimum.z)};
					Maximum = {std::max(Maximum.x, Bounds.mMaximum.x), std::max(Maximum.y, Bounds.mMaximum.y), std::max(Maximum.z, Bounds.mMaximum.z)};
					Found = true;
				}
			}
		}

		if (!Found) {
			return false;
		}

		OutCenter = {(Minimum.x + Maximum.x) * 0.5f, (Minimum.y + Maximum.y) * 0.5f, (Minimum.z + Maximum.z) * 0.5f};

		const float HalfX{(Maximum.x - Minimum.x) * 0.5f};
		const float HalfY{(Maximum.y - Minimum.y) * 0.5f};
		const float HalfZ{(Maximum.z - Minimum.z) * 0.5f};
		OutRadius = std::sqrt(HalfX * HalfX + HalfY * HalfY + HalfZ * HalfZ);

		return true;
	}

	bool UStageClearSubsystem::GetCrowdFocus(FVector& OutCenter, float& OutWidth, float& OutHeight, bool& OutLogo, const Engine::FCrowdSettings*& OutSettings) const {
		const Engine::UWorld* World{GetWorld()};
		const Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};

		if (Crowd == nullptr || !Crowd->GetOrbitFocus(OutCenter, OutWidth, OutHeight, OutLogo)) {
			return false;
		}

		OutSettings = &Crowd->GetSettings();

		return true;
	}

	void UStageClearSubsystem::UpdateCrowdZoom(float DeltaTime) {
		// 휠 한 칸 비율·범위·따라가는 빠르기는 군중 설정("Crowd Showcase")을 쓴다. 군중이 없는 맵은 같은 기본값을 쓴다
		float StepSetting{0.12f};
		float MinSetting{0.25f};
		float MaxSetting{3.0f};
		float SmoothSetting{6.0f};

		{
			const Engine::UWorld* World{GetWorld()};
			const Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};

			if (Crowd != nullptr) {
				const Engine::FCrowdSettings& Settings{Crowd->GetSettings()};
				StepSetting = Settings.mShowcaseZoomStep;
				MinSetting = Settings.mShowcaseMinZoom;
				MaxSetting = Settings.mShowcaseMaxZoom;
				SmoothSetting = Settings.mShowcaseZoomSmooth;
			}
		}

		// 클리어 중에는 조작을 UI 전용으로 막으므로 게임 경로 휠이 0일 수 있다. 그때는 원본(애플리케이션) 경로 휠을 쓴다
		const Engine::UWorld* World{GetWorld()};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};
		float Wheel{};

		if (Input != nullptr) {
			Wheel = Input->GetMouseWheel(Core::EInputRoute::Game);

			if (Wheel == 0.0f) {
				Wheel = Input->GetMouseWheel(Core::EInputRoute::Application);
			}
		}

		// 위로 굴리면 다가가고(줌인) 아래로 굴리면 멀어진다. 비율로 바꿔 가까울 때도 멀 때도 같은 느낌이다
		if (Wheel != 0.0f && std::isfinite(Wheel)) {
			const float StepRatio{std::clamp(StepSetting, 0.01f, 0.9f)};
			const float MinZoom{std::max(std::min(MinSetting, MaxSetting), 0.05f)};
			const float MaxZoom{std::max(MinSetting, MaxSetting)};
			mCrowdZoomTarget = std::clamp(mCrowdZoomTarget * std::pow(1.0f - StepRatio, Wheel), MinZoom, MaxZoom);
		}

		const float Follow{1.0f - std::exp(-std::max(SmoothSetting, 0.0f) * DeltaTime)};
		mCrowdZoom += (mCrowdZoomTarget - mCrowdZoom) * Follow;
	}

	bool UStageClearSubsystem::UpdateCrowdCamera() {
		Engine::ACameraActor* Camera{mOrbitCamera.Get()};
		FVector Center{};
		float Width{};
		float Height{};
		bool Logo{};
		const Engine::FCrowdSettings* Settings{};

		if (Camera == nullptr || Camera->IsPendingDestroy() || !GetCrowdFocus(Center, Width, Height, Logo, Settings)) {
			return false;
		}

		// 구·로고가 화면에 꽉 차는 거리를 1로 두고 휠 비율을 곱한다. 가로 시야각은 16:9로 본다
		// 구는 사람이 모일수록 커지므로 매 프레임 다시 구해 카메라가 함께 물러난다
		const float HalfVertical{std::clamp(mFieldOfViewDegrees, 1.0f, 179.0f) * 0.5f * RadiansPerDegree};
		const float TanVertical{std::tan(HalfVertical)};
		const float TanHorizontal{TanVertical * 16.0f / 9.0f};
		const float Fit{std::max(Height * 0.5f / TanVertical, Width * 0.5f / TanHorizontal) * 1.15f};
		const float Distance{Fit * mCrowdZoom};
		const float Pitch{std::clamp(Settings->mShowcasePitchDegrees + mManualElevationDegrees, MinimumElevationDegrees, MaximumElevationDegrees)};
		const float YawDegrees{mOrbitYawDegrees + mManualYawDegrees};
		const float Elevation{Pitch * RadiansPerDegree};
		const float Yaw{YawDegrees * RadiansPerDegree};

		FTransform Transform{};
		Transform.mLocation = {
			Center.x + Distance * std::cos(Elevation) * std::cos(Yaw),
			Center.y + Distance * std::cos(Elevation) * std::sin(Yaw),
			Center.z + Distance * std::sin(Elevation)
		};
		Transform.mRotation = FRotator{-Pitch, YawDegrees + 180.0f, 0.0f}.Quaternion();
		Camera->SetActorTransform(Transform);

		return true;
	}

	void UStageClearSubsystem::UpdateOrbitCamera() {
		Engine::ACameraActor* Camera{mOrbitCamera.Get()};

		if (Camera == nullptr || Camera->IsPendingDestroy()) {
			return;
		}

		// 인간 구·로고를 켠 맵은 맵 전체 대신 그것을 본다
		if (UpdateCrowdCamera()) {
			return;
		}

		if (const Engine::AStageClearCameraArea* Area{mCameraArea.Get()}) {
			FVector Location{};
			FRotator Rotation{};

			if (Area->GetCameraPose(mOrbitYawDegrees + mManualYawDegrees, Location, Rotation)) {
				// 휠 줌: 카메라가 바라보는 점(영역 가운데, 내려다보는 각으로 구한 높이)에서 카메라까지의 거리를 줌 비율만큼 늘이고 줄인다
				if (const Engine::UBoxComponent* Box{Area->GetAreaBox()}) {
					const FVector BoxCenter{Box->GetTransform().mLocation};
					const float Horizontal{std::sqrt((Location.x - BoxCenter.x) * (Location.x - BoxCenter.x) + (Location.y - BoxCenter.y) * (Location.y - BoxCenter.y))};
					const FVector LookAt{BoxCenter.x, BoxCenter.y, Location.z + Horizontal * std::tan(Rotation.pitch * RadiansPerDegree)};
					Location = {
						LookAt.x + (Location.x - LookAt.x) * mCrowdZoom,
						LookAt.y + (Location.y - LookAt.y) * mCrowdZoom,
						LookAt.z + (Location.z - LookAt.z) * mCrowdZoom
					};

					// 수동 높이각: 바라보는 점을 중심으로 카메라를 위아래로 돌린다
					const float OffsetX{Location.x - LookAt.x};
					const float OffsetY{Location.y - LookAt.y};
					const float OffsetZ{Location.z - LookAt.z};
					const float Reach{std::sqrt(OffsetX * OffsetX + OffsetY * OffsetY)};

					if (mManualElevationDegrees != 0.0f && Reach > 1.0e-3f) {
						const float Length{std::sqrt(Reach * Reach + OffsetZ * OffsetZ)};
						const float NewElevationDegrees{std::clamp(std::atan2(OffsetZ, Reach) / RadiansPerDegree + mManualElevationDegrees, MinimumElevationDegrees, MaximumElevationDegrees)};
						const float NewElevation{NewElevationDegrees * RadiansPerDegree};
						const float NewReach{Length * std::cos(NewElevation)};

						Location = {
							LookAt.x + OffsetX / Reach * NewReach,
							LookAt.y + OffsetY / Reach * NewReach,
							LookAt.z + Length * std::sin(NewElevation)
						};
						Rotation.pitch = -NewElevationDegrees;
					}
				}

				FTransform AreaPose{};
				AreaPose.mLocation = Location;
				AreaPose.mRotation = Rotation.Quaternion();
				Camera->SetActorTransform(AreaPose);
			}

			return;
		}

		const float Distance{mFitDistance * DistanceScale * mCrowdZoom};
		const float ElevationAngle{std::clamp(ElevationDegrees + mManualElevationDegrees, MinimumElevationDegrees, MaximumElevationDegrees)};
		const float YawDegrees{mOrbitYawDegrees + mManualYawDegrees};
		const float Elevation{ElevationAngle * RadiansPerDegree};
		const float Yaw{YawDegrees * RadiansPerDegree};

		// 중심에서 공전 방위각 방향으로 물러나 Elevation만큼 올라간 위치
		const FVector Offset{
			Distance * std::cos(Elevation) * std::cos(Yaw),
			Distance * std::cos(Elevation) * std::sin(Yaw),
			Distance * std::sin(Elevation)
		};

		FTransform Transform{};
		Transform.mLocation = {mOrbitCenter.x + Offset.x, mOrbitCenter.y + Offset.y, mOrbitCenter.z + Offset.z};
		// 전방이 +X인 회전에서 중심을 향하도록 방위는 반대쪽, 피치는 아래로 둔다
		Transform.mRotation = FRotator{-ElevationAngle, YawDegrees + 180.0f, 0.0f}.Quaternion();

		Camera->SetActorTransform(Transform);
	}

	void UStageClearSubsystem::UpdateManualOrbit(float DeltaTime) {
		const Engine::UWorld* World{GetWorld()};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

		if (Input == nullptr) {
			mManualIdleSeconds += DeltaTime;
			return;
		}

		// 클리어 중에는 조작을 UI 전용으로 막으므로 게임 경로가 막힐 수 있다. 그때는 원본(애플리케이션) 경로를 쓴다
		const bool Dragging{Input->IsDown(Core::EKey::MouseRight, Core::EInputRoute::Game) || Input->IsDown(Core::EKey::MouseRight, Core::EInputRoute::Application)};

		if (!Dragging) {
			mManualIdleSeconds += DeltaTime;
			return;
		}

		// 누르고 있는 동안은 움직이지 않아도 자동 공전을 멈춘다
		mManualIdleSeconds = 0.0f;

		FVector2 Delta{Input->GetMouseDelta(Core::EInputRoute::Game)};

		if (Delta.x == 0.0f && Delta.y == 0.0f) {
			Delta = Input->GetMouseDelta(Core::EInputRoute::Application);
		}

		if (!std::isfinite(Delta.x) || !std::isfinite(Delta.y)) {
			return;
		}

		const float PerPixel{ManualDegreesPerPixel};

		// 장면을 잡아끄는 느낌: 오른쪽으로 끌면 장면이 오른쪽으로 밀리고(카메라는 반대로 돌고), 아래로 끌면 카메라가 올라간다
		// 엔진은 +Y가 오른쪽인 왼손 좌표계라 방위각이 커지는 쪽이 카메라 기준 왼쪽이다
		mManualYawDegrees = std::fmod(mManualYawDegrees + Delta.x * PerPixel, 360.0f);
		mManualElevationDegrees = std::clamp(mManualElevationDegrees + Delta.y * PerPixel, -ManualElevationLimitDegrees, ManualElevationLimitDegrees);
	}

	bool UStageClearSubsystem::WasFreeMoveKeyDown() const {
		const Engine::UWorld* World{GetWorld()};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

		if (Input == nullptr) {
			return false;
		}

		for (const Core::EKey Key : {Core::EKey::W, Core::EKey::A, Core::EKey::S, Core::EKey::D, Core::EKey::Q, Core::EKey::E}) {
			// 누르고 있는 키가 아니라 새로 누른 키만 센다. 골로 달려가던 WASD가 그대로 눌려 있어도 연출 시작과 함께 자유카메라로 넘어가지 않게 한다
			if (Input->WasPressed(Key, Core::EInputRoute::Game) || Input->WasPressed(Key, Core::EInputRoute::Application)) {
				return true;
			}
		}

		return false;
	}

	void UStageClearSubsystem::EnterFreeCamera() {
		const Engine::ACameraActor* Camera{mOrbitCamera.Get()};

		if (Camera == nullptr || Camera->IsPendingDestroy()) {
			return;
		}

		// 지금 카메라 자리·방향에서 시작해 화면이 튀지 않게 한다
		const FTransform Pose{Camera->GetActorTransform()};
		const FRotator Rotation{Pose.mRotation.Rotator()};

		mFreeLocation = Pose.mLocation;
		mFreeYawDegrees = Rotation.yaw;
		mFreePitchDegrees = std::clamp(Rotation.pitch, -FreePitchLimitDegrees, FreePitchLimitDegrees);
		mFreeCamera = true;
	}

	void UStageClearSubsystem::UpdateFreeCamera(float DeltaTime) {
		Engine::ACameraActor* Camera{mOrbitCamera.Get()};
		const Engine::UWorld* World{GetWorld()};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

		if (Camera == nullptr || Camera->IsPendingDestroy() || Input == nullptr) {
			return;
		}

		// 클리어 중에는 조작을 UI 전용으로 막으므로 게임 경로가 막힐 수 있다. 그때는 원본(애플리케이션) 경로를 쓴다
		const auto Down{[Input](Core::EKey Key) {
			return Input->IsDown(Key, Core::EInputRoute::Game) || Input->IsDown(Key, Core::EInputRoute::Application);
		}};

		// R: 공전 카메라로 돌아간다. 곧바로 다시 공전한다
		if (Input->WasPressed(Core::EKey::R, Core::EInputRoute::Game) || Input->WasPressed(Core::EKey::R, Core::EInputRoute::Application)) {
			mFreeCamera = false;
			mManualIdleSeconds = 1.0e9f;
			return;
		}

		// 우클릭 드래그로 시선을 돌린다(FPS 방식: 오른쪽이면 오른쪽으로, 아래면 아래로)
		if (Down(Core::EKey::MouseRight)) {
			FVector2 Delta{Input->GetMouseDelta(Core::EInputRoute::Game)};

			if (Delta.x == 0.0f && Delta.y == 0.0f) {
				Delta = Input->GetMouseDelta(Core::EInputRoute::Application);
			}

			if (std::isfinite(Delta.x) && std::isfinite(Delta.y)) {
				const float PerPixel{ManualDegreesPerPixel};
				mFreeYawDegrees = std::fmod(mFreeYawDegrees + Delta.x * PerPixel, 360.0f);
				mFreePitchDegrees = std::clamp(mFreePitchDegrees - Delta.y * PerPixel, -FreePitchLimitDegrees, FreePitchLimitDegrees);
			}
		}

		const FRotator Look{mFreePitchDegrees, mFreeYawDegrees, 0.0f};
		const FVector Forward{Look.Vector()};
		const FVector Right{Look.RightVector()};

		float MoveForward{};
		float MoveRight{};
		float MoveUp{};

		if (Down(Core::EKey::W)) { MoveForward += 1.0f; }
		if (Down(Core::EKey::S)) { MoveForward -= 1.0f; }
		if (Down(Core::EKey::D)) { MoveRight += 1.0f; }
		if (Down(Core::EKey::A)) { MoveRight -= 1.0f; }
		if (Down(Core::EKey::E)) { MoveUp += 1.0f; }
		if (Down(Core::EKey::Q)) { MoveUp -= 1.0f; }

		const float Speed{FreeSpeed * (Down(Core::EKey::Shift) ? FreeFastMultiplier : 1.0f)};

		// 휠: 바라보는 쪽으로 앞뒤 이동(위로 굴리면 앞으로)
		float Wheel{Input->GetMouseWheel(Core::EInputRoute::Game)};

		if (Wheel == 0.0f) {
			Wheel = Input->GetMouseWheel(Core::EInputRoute::Application);
		}

		if (!std::isfinite(Wheel)) {
			Wheel = 0.0f;
		}

		const float Forward_{MoveForward * Speed * DeltaTime + Wheel * Speed * FreeWheelSeconds};
		const float Right_{MoveRight * Speed * DeltaTime};
		const float Up_{MoveUp * Speed * DeltaTime};

		mFreeLocation = {
			mFreeLocation.x + Forward.x * Forward_ + Right.x * Right_,
			mFreeLocation.y + Forward.y * Forward_ + Right.y * Right_,
			mFreeLocation.z + Forward.z * Forward_ + Right.z * Right_ + Up_
		};

		FTransform Transform{};
		Transform.mLocation = mFreeLocation;
		Transform.mRotation = Look.Quaternion();
		Camera->SetActorTransform(Transform);
	}

	bool UStageClearSubsystem::WasContinuePressed() const {
		const Engine::UWorld* World{GetWorld()};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

		if (Input == nullptr) {
			return false;
		}

		return Input->WasPressed(Core::EKey::MouseLeft, Core::EInputRoute::Game) ||
			Input->WasPressed(Core::EKey::Space, Core::EInputRoute::Game) ||
			Input->WasPressed(Core::EKey::Enter, Core::EInputRoute::Game);
	}

	void UStageClearSubsystem::ShowBanner() {
		Engine::UWorld* World{GetWorld()};
		Engine::AHUD* Hud{World != nullptr ? World->GetHUD() : nullptr};

		if (Hud == nullptr) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] No HUD; skipping the stage clear banner");
			return;
		}

		std::unique_ptr<Engine::UStageClearBannerWidget> Widget{CoreUObject::NewObject<Engine::UStageClearBannerWidget>()};

		if (Widget == nullptr) {
			return;
		}

		Engine::UStageClearBannerWidget* RawWidget{Widget.get()};

		if (!Hud->AddWidget(std::move(Widget), BannerZOrder)) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] Could not add the stage clear banner to the HUD");
			return;
		}

		mBanner = CoreUObject::MakeObjectRef(RawWidget);
	}

	void UStageClearSubsystem::DismissBanner() {
		if (Engine::UStageClearBannerWidget* Banner{mBanner.Get()}) {
			Banner->Dismiss();
		}
	}

	bool UStageClearSubsystem::OpenStageSelect() {
		Engine::UWorld* World{GetWorld()};
		Engine::AHUD* Hud{World != nullptr ? World->GetHUD() : nullptr};

		if (Hud == nullptr) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] No HUD; skipping the stage select overlay");
			return false;
		}

		std::unique_ptr<Engine::ULevelSelectOverlayWidget> Widget{CoreUObject::NewObject<Engine::ULevelSelectOverlayWidget>()};

		if (Widget == nullptr) {
			return false;
		}

		const Engine::UWorldSettings* WorldSettings{World->GetWorldSettings()};
		Widget->SetNextLevelIndex(WorldSettings != nullptr ? Engine::Week15::FindLevelIndex(WorldSettings->GetDefaultTargetMap()) : -1);

		// 위에 일시정지 메뉴가 떠 있는 동안에는 키 입력을 받지 않는다
		Widget->SetIgnoreInputWhilePaused(true);

		Engine::ULevelSelectOverlayWidget* RawWidget{Widget.get()};

		if (!Hud->AddWidget(std::move(Widget), StageSelectZOrder)) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] Could not add the stage select overlay to the HUD");
			return false;
		}

		mStageSelect = CoreUObject::MakeObjectRef(RawWidget);

		// 오버레이를 마우스로 고를 수 있게 커서를 보인다. 다음 스테이지는 새 컨트롤러로 시작하므로 되돌리지 않는다
		if (Engine::APlayerController* Controller{World->GetFirstPlayerController()}) {
			Controller->SetShowMouseCursor(true);
		}

		return true;
	}

	void UStageClearSubsystem::LeaveStage(const Core::FString& TargetScenePath) {
		Engine::UWorld* World{GetWorld()};
		const Engine::UWorldSettings* WorldSettings{World != nullptr ? World->GetWorldSettings() : nullptr};

		if (WorldSettings == nullptr || TargetScenePath.empty()) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] No target stage; staying on this stage");
			return;
		}

		Engine::FLevelTransitionRequest Request{};
		Request.mMode = WorldSettings->GetDefaultTransitionMode();
		Request.mTargetScenePath = TargetScenePath;

		Engine::UGameInstance* GameInstance{World->GetGameInstance()};
		Engine::UScreenTransitionSubsystem* ScreenTransition{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UScreenTransitionSubsystem>() : nullptr};

		bool Accepted{};

		if (ScreenTransition != nullptr) {
			Accepted = ScreenTransition->StartWipeTransition(Request);
		} else {
			Accepted = World->RequestLevelTransitionWithConfig(Request);
		}

		if (!Accepted) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] Transition to '{}' was rejected", Request.mTargetScenePath);
			return;
		}

		mPhase = EPhase::Leaving;
	}

	void UStageClearSubsystem::Reset() {
		if (Engine::ACameraActor* Camera{mOrbitCamera.Get()}) {
			Camera->Destroy();
		}

		mOrbitCamera = {};
		mCameraArea = {};
		mAwaitingLava = false;
		mPhase = EPhase::Idle;
	}

}
