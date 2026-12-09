#include "Engine/Week15/UStageFailSubsystem.h"

#include "Asset/UMaterial.h"
#include "Asset/UStaticMesh.h"
#include "Core/Input.h"
#include "Core/Log/Log.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "Core/Math/FTransform.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/ACameraActor.h"
#include "Engine/AHUD.h"
#include "Engine/APawn.h"
#include "Engine/AParticleSystemActor.h"
#include "Engine/APlayerCameraManager.h"
#include "Engine/APlayerController.h"
#include "Engine/Component/UCameraComponent.h"
#include "Engine/Component/UCharacterMovementComponent.h"
#include "Engine/Component/UCapsuleComponent.h"
#include "Engine/Component/UParticleSystemComponent.h"
#include "Engine/Component/USkeletalMeshComponent.h"
#include "Engine/Component/USpringArmComponent.h"
#include "Engine/Crowd/FCrowdSettings.h"
#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Engine/EPlayerInputMode.h"
#include "Engine/FWorldContext.h"
#include "Engine/GameLogic/AEscapeCharacter.h"
#include "Engine/GameLogic/AEscapeController.h"
#include "Engine/Particles/FParticleEmitterInstance.h"
#include "Engine/Subsystem/UScreenTransitionSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/Week15/UTutorialRecordSubsystem.h"
#include "Engine/ULevel.h"
#include "Engine/UWorld.h"
#include "Engine/UWorldSettings.h"
#include "Engine/Week15/ALava.h"
#include "Engine/Week15/AMainMenuGameMode.h"
#include "Engine/Week15/AStageTimer.h"
#include "Engine/Week15/MenuButtonSounds.h"
#include "Engine/Week15/UFastForwardSubsystem.h"
#include "Engine/Week15/UStageClearSubsystem.h"
#include "Engine/Week15/UStageFailedWidget.h"
#include "Engine/Week15/UVipRecordSubsystem.h"
#include "Engine/Week15/Week15Levels.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace Engine {

	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogStageFail, Log, All);

		// 레벨 전환을 요청할 때 UWorld가 게임 인스턴스에 남기는 목적지 장면 경로(UWorld::RequestLevelTransitionWithConfig)
		constexpr const char* CurrentScenePathSessionKey{"Engine.CurrentScenePath"};

		// 몸이 다 타는 시간(초). 이 동안 색이 바뀌고 가라앉는다
		constexpr float BurnSeconds{2.6f};
		// 타기 시작하고 가라앉기 시작할 때까지 제자리에서 버둥거리는 시간(초)
		constexpr float SinkDelaySeconds{0.5f};
		// 몸 높이(캡슐 전체)에 더해 가라앉는 깊이(m). 다 가라앉으면 메시를 숨긴다
		constexpr float ExtraSinkDepth{0.4f};
		// 다 타고 나서 실패 화면이 뜰 때까지(초). 그동안 연기만 조금 더 피어오른다
		constexpr float FailScreenDelaySeconds{0.5f};
		// 고정 카메라가 타는 몸 쪽으로 다가가는 비율(0이면 그대로, 1이면 몸까지)
		constexpr float CameraPushRatio{0.2f};
		// 파티클을 뿌리는 몸통 반지름(m)
		constexpr float BodyRadius{0.35f};
		// 첫 프레임처럼 긴 프레임이 연출을 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float MaxStepSeconds{1.0f / 30.0f};
		// 실패 화면을 다른 HUD 위젯보다 위(클리어 배너와 같은 층)에 둔다
		constexpr Int32 FailedScreenZOrder{950};
		// 부활 칸의 바닥이 용암 표면보다 이만큼(m) 높아야 한다. 용암이 올라오는 동안 떨어지자마자 잠기지 않게 한다
		constexpr float ReviveLavaMargin{1.5f};
		// 새 강아지가 이 시간(초) 안에 착지하지 못하면 그냥 조작을 돌려준다
		constexpr float DropTimeoutSeconds{5.0f};

		// 새 강아지가 부활 칸 위 이 높이(m)에서 떨어진다
		constexpr float ReviveDropHeight{20.0f};
		// 목숨을 쓴 죽음에서 몸이 타는 시간(초). 실패 때는 BurnSeconds
		constexpr float ReviveBurnSeconds{0.8f};
		// 카메라가 부활 자리로 옮겨 가는 시간(초)
		constexpr float ReviveCameraSeconds{0.6f};

		// 군중이 용암에 빠질 때 쓰는 파티클 에셋. 에미터 0 연기, 1 불꽃, 2 불씨, 3 떠오르는 불똥
		constexpr const char* DefaultBurnTemplate{"Particles/LavaBurn/P_LavaBurn.masset"};
		constexpr Index_t SmokeEmitter{0};
		constexpr Index_t FlameEmitter{1};
		constexpr Index_t SparkEmitter{2};
		constexpr Index_t RisingEmitter{3};

		// 처음 불이 붙을 때 한 번에 뿌리는 수. 사람 하나보다 크게 보이도록 군중 기본값보다 조금 많다
		constexpr Uint32 FlameBurst{20};
		constexpr Uint32 SmokeBurst{6};
		constexpr Uint32 SparkBurst{150};
		constexpr Uint32 RisingBurst{40};
		// 타는 동안 이어서 뿌리는 간격(초)과 수
		constexpr float FlameInterval{0.06f};
		constexpr Uint32 FlamePuff{4};
		constexpr float SmokeInterval{0.15f};
		constexpr Uint32 SmokePuff{3};
		constexpr float SparkInterval{0.12f};
		constexpr Uint32 SparkPuff{20};
		constexpr float RisingInterval{0.07f};
		constexpr Uint32 RisingPuff{10};

		// 타는 색: 처음 색 → 달아오른 주황 → 빨강 → 숯 검정. 진행값(0~1)과 기본 색(RGB), 발광 색(RGB)
		struct FBurnColorKey {
			float mAlpha;
			FVector mBase;
			FVector mEmissive;
		};

		const FBurnColorKey BurnColorKeys[]{
			{0.18f, {1.0f, 0.55f, 0.25f}, {2.0f, 0.7f, 0.12f}},
			{0.5f, {0.7f, 0.12f, 0.05f}, {1.2f, 0.15f, 0.02f}},
			{0.85f, {0.05f, 0.04f, 0.035f}, {0.08f, 0.01f, 0.0f}},
		};

		// 키 프레임 사이에서 쓰는 부드러운 보간
		float SmoothStep(float Alpha) {
			const float Clamped{std::clamp(Alpha, 0.0f, 1.0f)};

			return Clamped * Clamped * (3.0f - 2.0f * Clamped);
		}

		FVector LerpVector(const FVector& From, const FVector& To, float Alpha) {
			return {From.x + (To.x - From.x) * Alpha, From.y + (To.y - From.y) * Alpha, From.z + (To.z - From.z) * Alpha};
		}

		// 진행값 Alpha의 색. Start는 키 프레임 앞(진행값 0)의 색이다
		FVector SampleBurnColor(float Alpha, const FVector& Start, bool Emissive) {
			float PreviousAlpha{0.0f};
			FVector Previous{Start};

			for (const FBurnColorKey& Key : BurnColorKeys) {
				const FVector& Next{Emissive ? Key.mEmissive : Key.mBase};

				if (Alpha <= Key.mAlpha) {
					const float Span{Key.mAlpha - PreviousAlpha};
					return LerpVector(Previous, Next, SmoothStep(Span > 0.0f ? (Alpha - PreviousAlpha) / Span : 1.0f));
				}

				PreviousAlpha = Key.mAlpha;
				Previous = Next;
			}

			return Previous;
		}

		Engine::UParticleSystemComponent* GetEffect(Engine::AActor* Actor) {
			auto* Particles{CoreUObject::Cast<Engine::AParticleSystemActor>(Actor)};

			return Particles != nullptr ? Particles->GetParticleSystemComponent() : nullptr;
		}

		Engine::ALava* FindLava(const Engine::UWorld* World) {
			for (const Engine::ULevel* Level : World->GetActiveLevels()) {
				if (Level == nullptr) {
					continue;
				}

				for (const auto& Actor : Level->GetActors()) {
					if (Actor == nullptr || Actor->IsPendingDestroy()) {
						continue;
					}

					if (Engine::ALava* Lava{CoreUObject::Cast<Engine::ALava>(Actor.get())}) {
						return Lava;
					}
				}
			}

			return nullptr;
		}

		// 불꽃이 용암 물결에 가려지지 않게 표면에서 띄우는 높이(m)
		constexpr float LavaEmitLift{0.15f};
	}

	UStageFailSubsystem::UStageFailSubsystem() = default;

	UStageFailSubsystem::~UStageFailSubsystem() = default;

	void UStageFailSubsystem::Deinitialize() {
		// 머티리얼은 에셋 매니저가 월드보다 오래 들고 있으므로, 다음 판(다시 하기 포함)에 탄 색이 남지 않게 꼭 되돌린다
		RestoreMaterials();

		if (Engine::UParticleSystemComponent* Effect{GetEffect(mEffectActor.Get())}) {
			Effect->ResetParticles();
		}

		// 액터와 위젯은 월드가 정리하므로 참조만 비운다
		mPhase = EPhase::Idle;
		mFailHandled = false;
		mPlayer = {};
		mDeathCamera = {};
		mEffectActor = {};
		mWidget = {};

		Engine::UWorldSubsystem::Deinitialize();
	}

	void UStageFailSubsystem::Tick(float DeltaTime) {
		Engine::UWorldSubsystem::Tick(DeltaTime);

		// 배속 중에도 연출은 원래 속도로 재생한다
		const Engine::UWorld* World{GetWorld()};
		const Engine::UFastForwardSubsystem* FastForward{World != nullptr ? World->GetSubsystem<Engine::UFastForwardSubsystem>() : nullptr};
		const float TimeScale{FastForward != nullptr ? std::max(FastForward->GetScale(), 1.0f) : 1.0f};
		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime / TimeScale, 0.0f, MaxStepSeconds) : 0.0f};

		// TEMP: 제한 시간을 기다리지 않고 실패 연출을 확인하는 F10 트리거. 테스트가 끝나면 지운다
		if (mPhase == EPhase::Idle) {
			const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

			// EKey에 F10이 없어 Win32 가상 키 코드(VK_F10)를 그대로 쓴다
			if (Input != nullptr && Input->WasPressed(static_cast<Core::EKey>(0x79), Core::EInputRoute::Game)) {
				StartStageFail();
			}
		}

		if (mPhase == EPhase::Idle && !mFailHandled) {
			if (IsFailConditionMet()) {
				mFailHandled = true;
				StartStageFail();
			} else if (IsPlayerInLava()) {
				// 목숨이 남아 있으면 되살아나고, 없으면 실패한다
				if (!BeginLifeLoss(true)) {
					// 마지막 목숨을 잃었다
					mLives = std::max(mLives - 1, 0);
					mFailHandled = true;
					StartStageFail();
				}
			}
		}

		switch (mPhase) {
			case EPhase::Idle:
			case EPhase::Leaving:
				break;

			case EPhase::Burning:
				mElapsed += Step;
				UpdateBurn(Step);

				if (mElapsed >= mBurnDuration + FailScreenDelaySeconds) {
					if (mReviveAfterBurn) {
						BeginRevive();
					} else {
						ShowFailedScreen();
						mPhase = EPhase::AwaitingRetry;
					}
				}
				break;

			case EPhase::Reviving:
				UpdateRevive(Step);
				break;

			case EPhase::Dropping:
				UpdateDrop(Step);
				break;

			case EPhase::AwaitingRetry: {
				mElapsed += Step;
				// 연기가 조금 더 남아 흩어지게 한다
				UpdateBurn(Step);

				const Engine::UStageFailedWidget* Widget{mWidget.Get()};

				if ((Widget == nullptr || Widget->IsInteractive()) && WasRetryKeyPressed()) {
					RetryStage();
				}
				break;
			}
		}
	}

	bool UStageFailSubsystem::IsStageFailed() const {
		return mPhase != EPhase::Idle;
	}

	bool UStageFailSubsystem::IsAwaitingRetry() const {
		return mPhase == EPhase::AwaitingRetry;
	}

	Int32 UStageFailSubsystem::GetLives() const {
		return mLives;
	}

	bool UStageFailSubsystem::HandleOffMapFall() {
		// 이미 죽는 중이거나 실패한 뒤라면 몸을 그대로 두고 컨트롤러가 순간이동하지 않게 한다
		if (mPhase != EPhase::Idle) {
			return true;
		}

		if (!CanBeginDeath()) {
			return false;
		}

		if (BeginLifeLoss(false)) {
			return true;
		}

		// 마지막 목숨을 잃었다. 실패. 허공에서는 태울 것이 없으니 불 없이 사라진 뒤 실패 화면을 띄운다
		mLives = std::max(mLives - 1, 0);
		mFailHandled = true;
		mBurnEffects = false;

		return StartStageFail();
	}

	bool UStageFailSubsystem::CanBeginDeath() const {
		const Engine::UWorld* World{GetWorld()};

		if (World == nullptr || World->GetPlayState() != Engine::EWorldPlayState::Playing) {
			return false;
		}

		// 메인 메뉴는 스테이지가 아니다
		if (CoreUObject::Cast<Engine::AMainMenuGameMode>(World->GetAuthGameMode()) != nullptr) {
			return false;
		}

		const Engine::UStageClearSubsystem* StageClear{World->GetSubsystem<Engine::UStageClearSubsystem>()};

		return StageClear == nullptr || !StageClear->IsStageClearActive();
	}

	bool UStageFailSubsystem::BeginLifeLoss(bool Burn) {
		Engine::UWorld* World{GetWorld()};

		if (mPhase != EPhase::Idle || mLives <= 1 || !CanBeginDeath()) {
			return false;
		}

		Engine::APlayerController* Controller{World->GetFirstPlayerController()};

		if (Controller == nullptr || CoreUObject::Cast<Engine::AEscapeCharacter>(Controller->GetPawn()) == nullptr) {
			return false;
		}

		// 되살아날 안전한 칸이 없으면 목숨이 남아 있어도 이번 죽음이 마지막이다
		FTransform Spot{};

		if (auto* EscapeController{CoreUObject::Cast<Engine::AEscapeController>(Controller)}; EscapeController != nullptr && !FindReviveSpot(*EscapeController, Spot)) {
			MACAW_LOG(LogStageFail, Log, "[StageFail] No safe cell to revive on; failing the stage");
			mLives = 0;
			return false;
		}

		--mLives;
		mElapsed = 0.0f;
		mBurnDuration = std::max(ReviveBurnSeconds, SinkDelaySeconds + 0.1f);
		mPhase = EPhase::Burning;
		mReviveAfterBurn = true;
		mBurnEffects = Burn;

		// 죽는 동안 조작을 막고, 되살아날 때 원래 입력 모드로 돌린다
		mSavedInputMode = Controller->GetInputMode();
		Controller->SetInputMode(Engine::EPlayerInputMode::UIOnly);

		if (!BeginPlayerBurn() || !Burn) {
			// 태울 것이 없거나 허공에서 떨어진 경우: 연출 없이 곧바로 사라진 뒤로 건너뛴다
			mElapsed = mBurnDuration;
		}

		MACAW_LOG(LogStageFail, Log, "[StageFail] The player died; {} lives left", mLives);

		return true;
	}

	bool UStageFailSubsystem::FindReviveSpot(Engine::AEscapeController& Controller, FTransform& OutTransform) const {
		float MinFloorZ{std::numeric_limits<float>::lowest()};

		if (const Engine::UWorld* World{GetWorld()}) {
			if (const Engine::ALava* Lava{FindLava(World)}) {
				MinFloorZ = Lava->GetSurfaceZ() + ReviveLavaMargin;
			}
		}

		return Controller.TryResolveReviveTransform(MinFloorZ, OutTransform);
	}

	void UStageFailSubsystem::BeginRevive() {
		Engine::UWorld* World{GetWorld()};
		Engine::AEscapeCharacter* Player{mPlayer.Get()};
		auto* Controller{World != nullptr ? CoreUObject::Cast<Engine::AEscapeController>(World->GetFirstPlayerController()) : nullptr};

		if (Player == nullptr || Player->IsPendingDestroy() || Controller == nullptr) {
			// 되살릴 수 없으면 목숨이 없을 때와 같이 실패 화면으로 간다
			mReviveAfterBurn = false;
			ShowFailedScreen();
			mPhase = EPhase::AwaitingRetry;
			return;
		}

		// 용암에 잠긴 칸에서는 되살리지 않는다. 그 사이 칸이 모두 잠겼으면 실패한다
		if (!FindReviveSpot(*Controller, mReviveTransform)) {
			MACAW_LOG(LogStageFail, Log, "[StageFail] No safe cell to revive on; failing the stage");
			mLives = 0;
			mReviveAfterBurn = false;
			ShowFailedScreen();
			mPhase = EPhase::AwaitingRetry;
			return;
		}

		mReviveElapsed = 0.0f;
		mPhase = EPhase::Reviving;

		// 카메라가 지금 자리에서 부활 자리 쪽으로 같은 간격을 유지한 채 옮겨 간다
		if (const Engine::ACameraActor* Camera{mDeathCamera.Get()}; Camera != nullptr && !Camera->IsPendingDestroy()) {
			mCameraStart = Camera->GetActorTransform().mLocation;
			// 플레이어 카메라가 착지한 자리에서 놓일 자리: 팔 시작점(발 위치 + 목표 오프셋)에서 보는 방향 뒤로 팔 길이만큼
			// 떼어 낼 때의 간격을 그대로 쓰면 카메라 지연 때문에 어긋나므로, 스프링 암의 값으로 직접 계산한다
			FVector Offset{mCameraOffset};

			if (const Engine::USpringArmComponent* Boom{Player->GetCameraBoom()}) {
				const FVector Back{Camera->GetActorTransform().mRotation.RotateVector(FVector{-1.0f, 0.0f, 0.0f})};
				const FVector& Pivot{Boom->GetTargetOffset()};
				const float Length{Boom->GetTargetArmLength()};
				Offset = FVector{Pivot.x + Back.x * Length, Pivot.y + Back.y * Length, Pivot.z + Back.z * Length};
			}

			mCameraFocus = FVector{mReviveTransform.mLocation.x + Offset.x, mReviveTransform.mLocation.y + Offset.y,
				mReviveTransform.mLocation.z + Offset.z};
		}
	}

	void UStageFailSubsystem::UpdateRevive(float Step) {
		mReviveElapsed += Step;

		const float Duration{std::max(ReviveCameraSeconds, 0.01f)};
		const float Alpha{SmoothStep(std::clamp(mReviveElapsed / Duration, 0.0f, 1.0f))};

		if (Engine::ACameraActor* Camera{mDeathCamera.Get()}; Camera != nullptr && !Camera->IsPendingDestroy()) {
			FTransform Transform{Camera->GetActorTransform()};
			Transform.mLocation = LerpVector(mCameraStart, mCameraFocus, Alpha);
			Camera->SetActorTransform(Transform);
		}

		if (mReviveElapsed >= Duration) {
			FinishRevive();
		}
	}

	void UStageFailSubsystem::FinishRevive() {
		Engine::UWorld* World{GetWorld()};
		Engine::AEscapeCharacter* Player{mPlayer.Get()};

		if (Player == nullptr || Player->IsPendingDestroy()) {
			FinishDrop();
			return;
		}

		// 태우며 바꾼 색을 되돌리고 새 강아지를 부활 칸 위 허공에 놓는다. 카메라는 부활 자리에 둔 채 착지를 기다린다
		RestoreMaterials();

		FTransform Transform{mReviveTransform};
		Transform.mLocation.z += ReviveDropHeight;
		Transform.mScale = Player->GetActorTransform().mScale;
		Player->SetActorTransform(Transform);

		if (Engine::USkeletalMeshComponent* Mesh{Player->GetMesh()}) {
			Mesh->SetHiddenInGame(false);
		}

		Player->EndLavaDeath();
		Engine::PlayWeek15Sound(World, Engine::Week15Sound::PlayerRespawn, 0.7f);

		mDropElapsed = 0.0f;
		mPhase = EPhase::Dropping;
	}

	void UStageFailSubsystem::UpdateDrop(float Step) {
		mDropElapsed += Step;

		const Engine::AEscapeCharacter* Player{mPlayer.Get()};
		const Engine::UCharacterMovementComponent* Movement{Player != nullptr ? Player->GetCharacterMovement() : nullptr};

		// 막 놓은 첫 프레임에는 아직 바닥 판정이 없으니 잠깐 기다리고, 끼어 멈추는 경우를 위해 시간 제한을 둔다
		const bool Landed{Movement == nullptr || (mDropElapsed > 0.3f && Movement->IsMovingOnGround())};

		if (Landed || mDropElapsed > DropTimeoutSeconds) {
			FinishDrop();
		}
	}

	void UStageFailSubsystem::FinishDrop() {
		Engine::UWorld* World{GetWorld()};
		Engine::AEscapeCharacter* Player{mPlayer.Get()};
		Engine::APlayerController* Controller{World != nullptr ? World->GetFirstPlayerController() : nullptr};
		Engine::ACameraActor* Camera{mDeathCamera.Get()};

		if (Player != nullptr && !Player->IsPendingDestroy()) {
			// 플레이어 카메라가 지금 화면 방향 그대로 이어받게 맞춘 뒤 시점을 돌려준다
			if (Engine::USpringArmComponent* Boom{Player->GetCameraBoom()}; Boom != nullptr && Camera != nullptr && !Camera->IsPendingDestroy()) {
				const FRotator View{Camera->GetActorTransform().mRotation};
				Boom->SetControlRotation(FRotator{View.pitch, View.yaw, 0.0f});
				Boom->UpdateDesiredArmLocation(0.0f);
			}

			if (Engine::APlayerCameraManager* CameraManager{World != nullptr ? World->GetPlayerCameraManager() : nullptr}) {
				CameraManager->SetViewTarget(Player);
			}
		}

		if (Camera != nullptr) {
			Camera->Destroy();
		}

		if (Controller != nullptr) {
			Controller->SetInputMode(mSavedInputMode);
		}

		mPhase = EPhase::Idle;
		mReviveAfterBurn = false;
		mBurnEffects = true;
		mPlayer = {};
		mDeathCamera = {};
	}

	bool UStageFailSubsystem::IsFailConditionMet() const {
		const Engine::UWorld* World{GetWorld()};

		if (World == nullptr || World->GetPlayState() != Engine::EWorldPlayState::Playing) {
			return false;
		}

		// 타이머가 없는 맵은 시간 제한이 없으므로 실패하지 않는다
		const Engine::AStageTimer* Timer{Engine::AStageTimer::FindInWorld(World)};

		if (Timer == nullptr || !Timer->IsExpired()) {
			return false;
		}

		// 골에 들어가 클리어 연출이 시작된 판은 용암이 다 차올라도 실패가 아니다
		const Engine::UStageClearSubsystem* StageClear{World->GetSubsystem<Engine::UStageClearSubsystem>()};

		return StageClear == nullptr || !StageClear->IsStageClearActive();
	}

	bool UStageFailSubsystem::IsPlayerInLava() const {
		const Engine::UWorld* World{GetWorld()};

		if (World == nullptr || World->GetPlayState() != Engine::EWorldPlayState::Playing) {
			return false;
		}

		const Engine::APlayerController* Controller{World->GetFirstPlayerController()};
		const Engine::APawn* Pawn{Controller != nullptr ? Controller->GetPawn() : nullptr};
		const Engine::ALava* Lava{Pawn != nullptr ? FindLava(World) : nullptr};

		if (Lava == nullptr || Pawn->IsPendingDestroy()) {
			return false;
		}

		// 골에 들어가 클리어 연출 중이면 용암에 잠겨도 죽지 않는다
		const Engine::UStageClearSubsystem* StageClear{World->GetSubsystem<Engine::UStageClearSubsystem>()};

		if (StageClear != nullptr && StageClear->IsStageClearActive()) {
			return false;
		}

		// 폰 위치는 캡슐 중심이므로 발까지 내려 비교한다. 군중과 같이 발이 표면에 닿으면 빠진 것으로 본다
		const float FootZ{Pawn->GetActorTransform().mLocation.z - Engine::ALava::GetFootOffset(Pawn)};

		return FootZ < Lava->GetSurfaceZ();
	}

	bool UStageFailSubsystem::StartStageFail() {
		Engine::UWorld* World{GetWorld()};

		if (mPhase != EPhase::Idle || World == nullptr || World->GetPlayState() != Engine::EWorldPlayState::Playing) {
			return false;
		}

		// 메인 메뉴는 스테이지가 아니다
		if (CoreUObject::Cast<Engine::AMainMenuGameMode>(World->GetAuthGameMode()) != nullptr) {
			return false;
		}

		const Engine::UStageClearSubsystem* StageClear{World->GetSubsystem<Engine::UStageClearSubsystem>()};

		if (StageClear != nullptr && StageClear->IsStageClearActive()) {
			return false;
		}

		mElapsed = 0.0f;
		mBurnDuration = BurnSeconds;
		mPhase = EPhase::Burning;

		// 캐릭터 조작을 막는다. 다시 하기는 새 컨트롤러로 시작하므로 되돌리지 않는다
		if (Engine::APlayerController* Controller{World->GetFirstPlayerController()}) {
			Controller->SetInputMode(Engine::EPlayerInputMode::UIOnly);
		}

		// 용암이 없는 맵이나 태울 플레이어가 없으면 태우지 않고 곧바로 실패 화면으로 간다
		if (FindLava(World) == nullptr || !BeginPlayerBurn() || !mBurnEffects) {
			mElapsed = mBurnDuration;
		}

		MarkVipsDead();

		MACAW_LOG(LogStageFail, Log, "[StageFail] Stage failed: the player fell into the lava or it reached the top before the goal");

		return true;
	}

	void UStageFailSubsystem::MarkVipsDead() const {
		const Engine::UWorld* World{GetWorld()};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};

		// 실패로 스테이지가 끝났으니 구출하지 못한 VIP는 사망이다(HUD가 바로 보인다)
		if (Engine::UVipRecordSubsystem* Records{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UVipRecordSubsystem>() : nullptr}) {
			Records->MarkUnrescuedDead(World);
		}
	}

	bool UStageFailSubsystem::StartNoRescueFail() {
		Engine::UWorld* World{GetWorld()};

		if (mPhase != EPhase::Idle || World == nullptr || World->GetPlayState() != Engine::EWorldPlayState::Playing) {
			return false;
		}

		// 메인 메뉴는 스테이지가 아니다
		if (CoreUObject::Cast<Engine::AMainMenuGameMode>(World->GetAuthGameMode()) != nullptr) {
			return false;
		}

		mFailHandled = true;
		mBurnEffects = false;
		mReviveAfterBurn = false;
		mElapsed = 0.0f;
		mBurnDuration = BurnSeconds;
		mFailSubtitle = "실패 - 인간들이 다 죽었습니다";

		if (Engine::APlayerController* Controller{World->GetFirstPlayerController()}) {
			Controller->SetInputMode(Engine::EPlayerInputMode::UIOnly);
		}

		ShowFailedScreen();
		mPhase = EPhase::AwaitingRetry;

		MarkVipsDead();

		MACAW_LOG(LogStageFail, Log, "[StageFail] Stage failed: nobody was rescued");

		return true;
	}

	bool UStageFailSubsystem::BeginPlayerBurn() {
		Engine::UWorld* World{GetWorld()};
		Engine::APlayerController* Controller{World != nullptr ? World->GetFirstPlayerController() : nullptr};
		Engine::AEscapeCharacter* Player{Controller != nullptr ? CoreUObject::Cast<Engine::AEscapeCharacter>(Controller->GetPawn()) : nullptr};

		if (Player == nullptr || Player->IsPendingDestroy()) {
			return false;
		}

		mPlayer = CoreUObject::MakeObjectRef(Player);
		mBurnStartLocation = Player->GetActorLocation();
		mBodyHalfHeight = std::max(Engine::ALava::GetFootOffset(Player), 0.3f);
		mBodyRadius = BodyRadius;
		mEmitFloorZ = mBurnStartLocation.z - mBodyHalfHeight;

		if (const Engine::ALava* Lava{FindLava(World)}) {
			mEmitFloorZ = std::max(mEmitFloorZ, Lava->GetSurfaceZ() + LavaEmitLift);
		}

		// 카메라를 먼저 떼어 내야 가라앉는 몸을 따라 땅속으로 들어가지 않는다
		DetachCamera();

		// 이동을 멈추고 Fall 클립으로 버둥거린다
		Player->BeginLavaDeath();

		// 강아지 메시의 슬롯 머티리얼 색을 저장해 둔다. 같은 머티리얼을 여러 슬롯이 쓰면 한 번만 넣는다
		mBurnedMaterials.clear();

		if (const Engine::USkeletalMeshComponent* Mesh{Player->GetMesh()}) {
			const Asset::UStaticMesh* Geometry{Mesh->GetStaticMesh()};
			const Index_t SlotCount{Geometry != nullptr ? Geometry->GetMeshData().GetMaterialSlots().size() : 0};

			for (Index_t Slot{}; Slot < std::max<Index_t>(SlotCount, 1); ++Slot) {
				Asset::UMaterial* Material{Mesh->GetSlotMaterial(Slot)};

				if (Material == nullptr) {
					continue;
				}

				const bool AlreadySaved{std::any_of(mBurnedMaterials.begin(), mBurnedMaterials.end(), [Material](const FBurnedMaterial& Saved) {
					return Saved.mMaterial.Get() == Material;
				})};

				if (AlreadySaved) {
					continue;
				}

				FBurnedMaterial Saved{};
				Saved.mMaterial = CoreUObject::MakeObjectRef(Material);
				Saved.mBaseColor = Material->GetBaseColor();
				Saved.mEmissiveColor = Material->GetEmissiveColor();
				mBurnedMaterials.push_back(Saved);
			}
		}

		if (mBurnedMaterials.empty()) {
			MACAW_LOG(LogStageFail, Warning, "[StageFail] The player mesh has no material to char; burning without the color change");
		}

		// 불이 붙는 순간 한꺼번에 피어오르게 한다
		mFlameTimer = FlameInterval;
		mSmokeTimer = SmokeInterval;
		mSparkTimer = SparkInterval;
		mRisingTimer = RisingInterval;

		if (Engine::UParticleSystemComponent* Effect{mBurnEffects ? EnsureEffect() : nullptr}) {
			EmitOnBody(*Effect, SmokeEmitter, SmokeBurst, 0.0f);
			EmitOnBody(*Effect, FlameEmitter, FlameBurst, 0.0f);
			EmitOnBody(*Effect, SparkEmitter, SparkBurst, 0.0f);
			EmitOnBody(*Effect, RisingEmitter, RisingBurst, 0.0f);
		}

		return true;
	}

	void UStageFailSubsystem::DetachCamera() {
		Engine::UWorld* World{GetWorld()};
		Engine::APlayerCameraManager* CameraManager{World != nullptr ? World->GetPlayerCameraManager() : nullptr};

		if (CameraManager == nullptr || !CameraManager->HasCameraCache()) {
			return;
		}

		Engine::ACameraActor* Camera{CoreUObject::Cast<Engine::ACameraActor>(World->SpawnActor(Engine::ACameraActor::StaticClass()))};
		Engine::UCameraComponent* CameraComponent{Camera != nullptr ? Camera->GetCameraComponent() : nullptr};

		if (CameraComponent == nullptr) {
			MACAW_LOG(LogStageFail, Warning, "[StageFail] Could not spawn the death camera; the camera will follow the sinking body");
			return;
		}

		// 지금 플레이어 카메라와 같은 자리·방향·시야각에서 시작해 화면이 튀지 않는다
		// 플레이어 카메라와 같은 방식(시야각 직접 지정)으로 맞춘다
		CameraComponent->SetUseFieldOfView(true);
		CameraComponent->SetFieldOfView(CameraManager->GetFieldOfView());

		FTransform Transform{};
		Transform.mLocation = CameraManager->GetCameraLocation();
		Transform.mRotation = CameraManager->GetCameraRotation();
		Camera->SetActorTransform(Transform);

		if (!CameraManager->SetViewTarget(Camera)) {
			Camera->Destroy();
			return;
		}

		mDeathCamera = CoreUObject::MakeObjectRef(Camera);
		mCameraStart = Transform.mLocation;
		mCameraFocus = mBurnStartLocation;
		mCameraOffset = FVector{Transform.mLocation.x - mBurnStartLocation.x, Transform.mLocation.y - mBurnStartLocation.y,
			Transform.mLocation.z - mBurnStartLocation.z};
	}

	void UStageFailSubsystem::UpdateBurn(float Step) {
		const float Alpha{std::clamp(mElapsed / mBurnDuration, 0.0f, 1.0f)};

		// 버둥거리다가 점점 빠르게 가라앉는다
		const float SinkAlpha{std::clamp((mElapsed - SinkDelaySeconds) / (mBurnDuration - SinkDelaySeconds), 0.0f, 1.0f)};
		const float SinkDepth{(mBodyHalfHeight * 2.0f + ExtraSinkDepth) * SinkAlpha * SinkAlpha};

		if (Engine::AEscapeCharacter* Player{mPlayer.Get()}; Player != nullptr && !Player->IsPendingDestroy()) {
			if (mPhase == EPhase::Burning) {
				ApplyBurnColor(Alpha);

				FVector Location{mBurnStartLocation};
				Location.z -= SinkDepth;
				Player->SetActorLocation(Location);
			}

			// 다 가라앉으면 바닥 아래로 비치지 않게 숨긴다
			if (Engine::USkeletalMeshComponent* Mesh{Player->GetMesh()}; Mesh != nullptr && Alpha >= 1.0f && !Mesh->IsHiddenInGame()) {
				Mesh->SetHiddenInGame(true);
			}
		}

		// 고정 카메라는 타는 자리로 천천히 다가간다(방향은 그대로)
		if (Engine::ACameraActor* Camera{mDeathCamera.Get()}; Camera != nullptr && !Camera->IsPendingDestroy()) {
			const float Push{CameraPushRatio * SmoothStep(std::clamp(mElapsed / (mBurnDuration + FailScreenDelaySeconds), 0.0f, 1.0f))};
			FTransform Transform{Camera->GetActorTransform()};
			Transform.mLocation = LerpVector(mCameraStart, mCameraFocus, Push);
			Camera->SetActorTransform(Transform);
		}

		if (mPlayer.Get() == nullptr || !mBurnEffects) {
			return;
		}

		Engine::UParticleSystemComponent* Effect{EnsureEffect()};

		if (Effect == nullptr) {
			return;
		}

		mFlameTimer -= Step;
		mSmokeTimer -= Step;
		mSparkTimer -= Step;
		mRisingTimer -= Step;

		// 몸이 다 타면 불꽃·불씨는 멈추고 연기만 조금 더 오른다
		const bool StillBurning{mElapsed < mBurnDuration};

		if (mSmokeTimer <= 0.0f) {
			mSmokeTimer += SmokeInterval;
			EmitOnBody(*Effect, SmokeEmitter, StillBurning ? SmokePuff : 1u, SinkDepth);
		}

		if (!StillBurning) {
			return;
		}

		if (mFlameTimer <= 0.0f) {
			mFlameTimer += FlameInterval;
			EmitOnBody(*Effect, FlameEmitter, FlamePuff, SinkDepth);
		}

		if (mSparkTimer <= 0.0f) {
			mSparkTimer += SparkInterval;
			EmitOnBody(*Effect, SparkEmitter, SparkPuff, SinkDepth);
		}

		if (mRisingTimer <= 0.0f) {
			mRisingTimer += RisingInterval;
			EmitOnBody(*Effect, RisingEmitter, RisingPuff, SinkDepth);
		}
	}

	void UStageFailSubsystem::ApplyBurnColor(float Alpha) {
		for (const FBurnedMaterial& Saved : mBurnedMaterials) {
			Asset::UMaterial* Material{Saved.mMaterial.Get()};

			if (Material == nullptr) {
				continue;
			}

			const FVector Base{SampleBurnColor(Alpha, {Saved.mBaseColor.x, Saved.mBaseColor.y, Saved.mBaseColor.z}, false)};
			const FVector Emissive{SampleBurnColor(Alpha, {Saved.mEmissiveColor.x, Saved.mEmissiveColor.y, Saved.mEmissiveColor.z}, true)};

			// 알파는 원래 값을 그대로 둬 불투명·반투명 판정이 바뀌지 않게 한다
			Material->SetBaseColor({Base.x, Base.y, Base.z, Saved.mBaseColor.w});
			Material->SetEmissiveColor({Emissive.x, Emissive.y, Emissive.z, Saved.mEmissiveColor.w});
		}
	}

	void UStageFailSubsystem::RestoreMaterials() {
		for (const FBurnedMaterial& Saved : mBurnedMaterials) {
			if (Asset::UMaterial* Material{Saved.mMaterial.Get()}) {
				Material->SetBaseColor(Saved.mBaseColor);
				Material->SetEmissiveColor(Saved.mEmissiveColor);
			}
		}

		mBurnedMaterials.clear();
	}

	Engine::UParticleSystemComponent* UStageFailSubsystem::EnsureEffect() {
		if (Engine::UParticleSystemComponent* Existing{GetEffect(mEffectActor.Get())}) {
			return Existing;
		}

		Engine::UWorld* World{GetWorld()};

		if (mEffectFailed || World == nullptr) {
			return nullptr;
		}

		// 군중과 같은 에셋을 쓴다. 스포너 Settings "Crowd Lava"에서 경로를 바꿨으면 그 경로를 따른다
		Core::FString TemplatePath{DefaultBurnTemplate};

		if (const Engine::UCrowdSubsystem* Crowd{World->GetSubsystem<Engine::UCrowdSubsystem>()}; Crowd != nullptr && !Crowd->GetSettings().mBurnEffectTemplate.empty()) {
			TemplatePath = Crowd->GetSettings().mBurnEffectTemplate;
		}

		auto* Actor{CoreUObject::Cast<Engine::AParticleSystemActor>(World->SpawnActor(Engine::AParticleSystemActor::StaticClass()))};
		Engine::UParticleSystemComponent* Effect{Actor != nullptr ? Actor->GetParticleSystemComponent() : nullptr};

		if (Effect == nullptr) {
			mEffectFailed = true;
			MACAW_LOG(LogStageFail, Warning, "[StageFail] Cannot spawn the burn particle actor");
			return nullptr;
		}

		Actor->SetName("PlayerBurnFx");

		// 파티클은 월드 좌표로 넣으므로 액터 위치는 상관없다
		Effect->SetTemplatePath(TemplatePath);

		if (Effect->GetTemplate() == nullptr || Effect->GetEmitterInstances().size() <= RisingEmitter) {
			mEffectFailed = true;
			MACAW_LOG(LogStageFail, Warning, "[StageFail] {} is missing or has fewer than 4 emitters (smoke, flames, sparks, rising embers)", TemplatePath);
			World->DestroyActor(CoreUObject::MakeObjectRef<Engine::AActor>(Actor));
			return nullptr;
		}

		mEffectActor = CoreUObject::MakeObjectRef<Engine::AActor>(Actor);
		Effect->ActivateSystem(true);

		return Effect;
	}

	void UStageFailSubsystem::EmitOnBody(Engine::UParticleSystemComponent& Effect, Index_t Emitter, Uint32 Count, float SinkDepth) {
		const auto& Instances{Effect.GetEmitterInstances()};

		if (Emitter >= Instances.size() || Instances[Emitter] == nullptr || Count == 0) {
			return;
		}

		// 가라앉는 몸 안의 무작위 자리에서 하나씩 피운다. 몸이 바닥(또는 용암) 아래로 내려가도 불은 바닥·용암 표면 바로 위에서 난다
		std::uniform_real_distribution<float> Unit{-1.0f, 1.0f};

		for (Uint32 Index{}; Index < Count; ++Index) {
			FVector Location{mBurnStartLocation};
			Location.x += Unit(mRandom) * mBodyRadius;
			Location.y += Unit(mRandom) * mBodyRadius;
			Location.z = std::max(mBurnStartLocation.z - SinkDepth + Unit(mRandom) * mBodyHalfHeight, mEmitFloorZ + 0.1f);
			Instances[Emitter]->ForceSpawn(1, Location, FVector{0.0f, 0.0f, 0.0f});
		}
	}

	void UStageFailSubsystem::ShowFailedScreen() {
		Engine::UWorld* World{GetWorld()};
		Engine::AHUD* Hud{World != nullptr ? World->GetHUD() : nullptr};

		// 실패 화면의 RETRY 버튼을 마우스로 누를 수 있게 커서를 보인다
		if (Engine::APlayerController* Controller{World != nullptr ? World->GetFirstPlayerController() : nullptr}) {
			Controller->SetShowMouseCursor(true);
		}

		if (Hud == nullptr) {
			MACAW_LOG(LogStageFail, Warning, "[StageFail] No HUD; showing no failed screen (press R to retry)");
			return;
		}

		std::unique_ptr<Engine::UStageFailedWidget> Widget{CoreUObject::NewObject<Engine::UStageFailedWidget>()};

		if (Widget == nullptr) {
			return;
		}

		Engine::UStageFailedWidget* RawWidget{Widget.get()};

		if (!Hud->AddWidget(std::move(Widget), FailedScreenZOrder)) {
			MACAW_LOG(LogStageFail, Warning, "[StageFail] Could not add the failed screen to the HUD (press R to retry)");
			return;
		}

		mWidget = CoreUObject::MakeObjectRef(RawWidget);

		if (!mFailSubtitle.empty()) {
			RawWidget->SetSubtitle(mFailSubtitle);
		}
	}

	bool UStageFailSubsystem::WasRetryKeyPressed() const {
		const Engine::UWorld* World{GetWorld()};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

		if (Input == nullptr) {
			return false;
		}

		// 조작을 UI 전용으로 막아 두었으므로 게임 경로가 비면 원본(애플리케이션) 경로도 본다
		for (const Core::EInputRoute Route : {Core::EInputRoute::Game, Core::EInputRoute::Application}) {
			if (Input->WasPressed(Core::EKey::R, Route) || Input->WasPressed(Core::EKey::Enter, Route) || Input->WasPressed(Core::EKey::Space, Route)) {
				return true;
			}
		}

		return false;
	}

	bool UStageFailSubsystem::RetryStage() {
		Engine::UWorld* World{GetWorld()};

		if (mPhase != EPhase::AwaitingRetry || World == nullptr) {
			return false;
		}

		const Core::FString ScenePath{ResolveCurrentScenePath(World)};

		if (ScenePath.empty()) {
			MACAW_LOG(LogStageFail, Warning, "[StageFail] Cannot retry: the current stage's scene path is unknown");
			return false;
		}

		Engine::FLevelTransitionRequest Request{};
		Request.mMode = Engine::ELevelTransitionMode::Direct;
		Request.mTargetScenePath = ScenePath;

		Engine::UGameInstance* GameInstance{World->GetGameInstance()};
		Engine::UScreenTransitionSubsystem* ScreenTransition{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UScreenTransitionSubsystem>() : nullptr};
		const bool Accepted{ScreenTransition != nullptr ? ScreenTransition->StartWipeTransition(Request) : World->RequestLevelTransitionWithConfig(Request)};

		if (!Accepted) {
			MACAW_LOG(LogStageFail, Warning, "[StageFail] Retry transition to '{}' was rejected", ScenePath);
			return false;
		}

		// 이번 스테이지에서 얻은 명령은 잃고 입장 시점의 명령으로 다시 시작한다
		if (GameInstance != nullptr) {
			if (const Engine::UTutorialRecordSubsystem* Record{GameInstance->GetSubsystem<Engine::UTutorialRecordSubsystem>()}) {
				Record->RestoreStageEntryCommands(*GameInstance);
			}
		}

		MACAW_LOG(LogStageFail, Log, "[StageFail] Retrying '{}'", ScenePath);
		mPhase = EPhase::Leaving;

		return true;
	}

	Core::FString UStageFailSubsystem::ResolveCurrentScenePath(const Engine::UWorld* World) {
		if (World == nullptr) {
			return {};
		}

		// 레벨 전환으로 들어온 판: 전환을 요청할 때 남긴 목적지가 지금 장면이다
		if (const Engine::UGameInstance* GameInstance{World->GetGameInstance()}) {
			Core::FString Path{};

			if (GameInstance->TryGetSessionValue(CurrentScenePathSessionKey, Path) && !Path.empty()) {
				return Path;
			}
		}

		// 에디터에서 바로 Play한 판: 스테이지 목록에서 다음 맵 바로 앞 스테이지로 찾는다
		const Int32 Index{Engine::Week15::FindCurrentLevelIndex(World)};
		const Core::TArray<Engine::Week15::FLevelInfo>& Levels{Engine::Week15::GetLevels()};

		if (Index >= 0 && static_cast<std::size_t>(Index) < Levels.size()) {
			return Levels[static_cast<std::size_t>(Index)].mScenePath; 
		}

		return {};
	}

}
