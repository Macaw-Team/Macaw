#include "Engine/Week15/AHeavenDirector.h"

#include "Core/Input.h"
#include "Core/Log/Log.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "Core/Math/FTransform.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/ACameraActor.h"
#include "Engine/AParticleSystemActor.h"
#include "Engine/ACharacter.h"
#include "Engine/AHUD.h"
#include "Engine/APlayerCameraManager.h"
#include "Engine/APlayerController.h"
#include "Engine/Audio/UAudioSubsystem.h"
#include "Engine/Component/UAmbientLightComponent.h"
#include "Engine/Component/UCameraComponent.h"
#include "Engine/Component/UCharacterMovementComponent.h"
#include "Engine/Component/UDirectionalLightComponent.h"
#include "Engine/Component/UHeightFogComponent.h"
#include "Engine/Component/UParticleSystemComponent.h"
#include "Engine/Component/UPrimitiveComponent.h"
#include "Engine/Component/USceneComponent.h"
#include "Engine/Crowd/ACrowdSpawner.h"
#include "Engine/Crowd/FCrowdSettings.h"
#include "Engine/ULevel.h"
#include "Engine/Subsystem/UScreenTransitionSubsystem.h"
#include "Engine/Particles/FParticleEmitterInstance.h"
#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Engine/EMovementMode.h"
#include "Engine/EPlayerInputMode.h"
#include "Engine/GameLogic/AEscapeGoalVolume.h"
#include "Engine/GameLogic/AEscapeGrid.h"
#include "Engine/Component/UBoxComponent.h"
#include "Engine/EViewTargetBlendFunction.h"
#include "Engine/UGameInstance.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/AGameplayHUD.h"
#include "Engine/Week15/UFastForwardSubsystem.h"
#include "Engine/Week15/UHeavenFadeWidget.h"
#include "Engine/Week15/UHeavenRescuedWidget.h"
#include "Engine/Week15/UHeavenTransitionSubsystem.h"
#include "Engine/Week15/UStageClearSubsystem.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace Engine {

	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogHeaven, Log, All);

		constexpr float RadiansPerDegree{3.14159265358979f / 180.0f};
		constexpr float DegreesPerRadian{180.0f / 3.14159265358979f};
		// 흰 덮개는 다른 HUD 위젯보다 위에 둔다
		constexpr Int32 FadeZOrder{1500};
		// 살린 사람 수는 게임 HUD 위젯 위, 흰 덮개 아래에 둔다
		constexpr Int32 RescuedZOrder{1400};
		// 배경음을 다시 틀 때 앞 소리의 끝과 겹치는 시간(초). 소리 파일은 반복 길이보다 이만큼 길다
		constexpr float AmbientOverlapSeconds{3.0f};
		// 로고 크기를 아직 모를 때 쓰는 높이(m). 160칸 × 0.5 m 로고는 약 32 m다
		constexpr float FallbackLogoHeight{32.0f};

		float SmoothStep(float T) {
			const float X{std::clamp(T, 0.0f, 1.0f)};
			return X * X * (3.0f - 2.0f * X);
		}

		FVector Lerp(const FVector& A, const FVector& B, float T) {
			return {A.x + (B.x - A.x) * T, A.y + (B.y - A.y) * T, A.z + (B.z - A.z) * T};
		}

		float Lerp(float A, float B, float T) {
			return A + (B - A) * T;
		}

		FVector4 ToColor(const FVector& Color) {
			return {Color.x, Color.y, Color.z, 1.0f};
		}

		// From에서 To를 보는 회전. 전방이 +X다
		FRotator LookAt(const FVector& From, const FVector& To) {
			const float DX{To.x - From.x};
			const float DY{To.y - From.y};
			const float DZ{To.z - From.z};
			const float Horizontal{std::sqrt(DX * DX + DY * DY)};
			return FRotator{std::atan2(DZ, std::max(Horizontal, 0.0001f)) * DegreesPerRadian, std::atan2(DY, DX) * DegreesPerRadian, 0.0f};
		}
	}

	AHeavenDirector::AHeavenDirector() = default;

	AHeavenDirector::~AHeavenDirector() = default;

	bool AHeavenDirector::InitializeDefaultComponents() {
		if (!GetComponents().empty()) {
			return false;
		}

		// 위치만 쓰는 액터: 이 자리가 로고의 기준점(가운데 아래)이다
		std::unique_ptr<Engine::USceneComponent> Root{CoreUObject::NewObject<Engine::USceneComponent>()};
		Root->SetName("Root");

		return AddComponent(std::move(Root));
	}

	void AHeavenDirector::BeginPlay() {
		Engine::AActor::BeginPlay();

		mStarted = false;
		mTime = 0.0f;
		mZoom = 1.0f;
		mZoomTarget = 1.0f;
		mRevealed = false;
		mMoodTime = 0.0f;
		mFinale = false;
		mAscendRising = false;
		mAscendVanished = false;

		// 스테이지 위 천국은 클리어 전까지 숨겨 둔다. 숨긴 메시는 그림자와 클리어 카메라의 맵 범위에도 잡히지 않는다
		if (mStartOnStageClear) {
			SetSceneHidden(true);
		}
	}

	void AHeavenDirector::EndPlay() {
		// 일시정지 메뉴로 다른 맵에 가도 조작이 잠긴 채 남지 않게 한다
		Engine::APlayerController* Controller{GetWorld() != nullptr ? GetWorld()->GetFirstPlayerController() : nullptr};

		if (mInputLocked && Controller != nullptr) {
			Controller->SetInputMode(mSavedInputMode);
		}

		mInputLocked = false;

		Engine::AActor::EndPlay();
	}

	void AHeavenDirector::Tick(float DeltaTime) {
		Engine::AActor::Tick(DeltaTime);

		if (GetWorld() == nullptr) {
			return;
		}

		// 월드 시간 배율을 빼서 실제 시간으로 잰다(스테이지 위 천국은 남은 게임을 배속으로 끝내는 동안 드러난다)
		const Engine::UFastForwardSubsystem* FastForward{GetWorld()->GetSubsystem<Engine::UFastForwardSubsystem>()};
		const float Scale{FastForward != nullptr ? std::max(FastForward->GetScale(), 0.0001f) : 1.0f};
		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime / Scale, 0.0f, 0.1f) : 0.0f};

		if (mStartOnStageClear) {
			UpdateMood(Step);
			UpdateFinale(Step);

			// 이 맵에서는 출구에 닿은 사람이 사라지지 않고 사람 모습 그대로 하늘로 솟는다(인간 구·로고 맵 제외).
			// 스포너가 군중을 시작할 때 설정을 덮으므로 매 Tick 켠다
			if (Engine::UCrowdSubsystem* Crowd{GetWorld()->GetSubsystem<Engine::UCrowdSubsystem>()}; Crowd != nullptr && !Crowd->GetSettings().mOrbitEnabled) {
				Crowd->GetSettings().mAscendEnabled = true;
			}

			// 클리어 뒤 UHeavenTransitionSubsystem이 StartFromStage를 부를 때까지 기다린다
			if (!mStarted) {
				return;
			}
		} else if (!mStarted) {
			Begin(ReadRescued(), false);
		}

		mTime += Step;

		if (Engine::UHeavenFadeWidget* Fade{mFade.Get()}) {
			Fade->SetAmount(mFadeInSeconds > 0.0f ? 1.0f - mTime / mFadeInSeconds : 0.0f);
		}

		// 왼쪽 위 숫자는 로고 자리에 박힌 인원을 따라 오르고, 모두 내보낸 뒤 자리에 다 박히면 최종 인원에서 멈춘다
		{
			const Engine::UCrowdSubsystem* Crowd{GetWorld()->GetSubsystem<Engine::UCrowdSubsystem>()};
			const Uint32 Seated{Crowd != nullptr ? Crowd->GetOrbitSeatedCount() : mRescued};
			const bool AllOut{Crowd == nullptr || Crowd->GetPendingShowcaseFlyers() == 0};
			const bool Done{AllOut && (Seated >= mRescued || mTime > mFillSeconds + 3.0f)};
			Engine::UHeavenRescuedWidget* RescuedWidget{mRescuedWidget.Get()};

			if (RescuedWidget != nullptr) {
				RescuedWidget->SetCount(Done ? mRescued : std::min(Seated, mRescued));
			}

			// 로고가 다 차면 안내를 띄우고, 그 뒤의 클릭만 받아 처음 화면으로 간다
			if (Done && !mLogoDone) {
				mLogoDone = true;

				if (RescuedWidget != nullptr) {
					RescuedWidget->ShowReturnHint();
				}
			}

			const Core::FInput* Input{GetWorld()->GetFrameInput()};

			if (mLogoDone && !mReturning && Input != nullptr &&
				(Input->WasPressed(Core::EKey::MouseLeft, Core::EInputRoute::Game) || Input->WasPressed(Core::EKey::MouseLeft, Core::EInputRoute::Application))) {
				ReturnToMainMenu();
			}
		}

		UpdateZoom(Step);
		UpdateCamera(Step);
		UpdateSounds(Step);
	}

	Uint32 AHeavenDirector::ReadRescued() const {
		const Engine::UGameInstance* GameInstance{GetWorld()->GetGameInstance()};
		Core::FString Value{};

		if (GameInstance != nullptr && GameInstance->TryGetSessionValue(Engine::UHeavenTransitionSubsystem::RescuedSessionKey, Value) && !Value.empty()) {
			try {
				return static_cast<Uint32>(std::max(0LL, std::stoll(Value)));
			} catch (...) {
			}
		}

		return 0;
	}

	namespace {
		// 이름이 Prefix로 시작하는 스포너를 먼저 고른다(스테이지 위 천국에서는 스테이지의 스포너와 섞여 있다). 없으면 처음 스포너
		const Engine::ACrowdSpawner* FindLookSpawner(const Engine::UWorld* World, const Core::FString& Prefix) {
			const Engine::ACrowdSpawner* First{};

			for (const Engine::ULevel* Level : World->GetActiveLevels()) {
				if (Level == nullptr) {
					continue;
				}

				for (const auto& Actor : Level->GetActors()) {
					if (Actor == nullptr || Actor->IsPendingDestroy()) {
						continue;
					}

					if (const auto* Spawner{CoreUObject::Cast<Engine::ACrowdSpawner>(Actor.get())}) {
						if (!Prefix.empty() && Spawner->GetName().starts_with(Prefix)) {
							return Spawner;
						}

						if (First == nullptr) {
							First = Spawner;
						}
					}
				}
			}

			return First;
		}
	}

	AHeavenDirector* AHeavenDirector::FindStageDirector(const Engine::UWorld* World) {
		if (World == nullptr) {
			return nullptr;
		}

		for (const Engine::ULevel* Level : World->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				auto* Director{CoreUObject::Cast<AHeavenDirector>(Actor.get())};

				if (Director != nullptr && !Director->IsPendingDestroy() && Director->mStartOnStageClear) {
					return Director;
				}
			}
		}

		return nullptr;
	}

	Uint32 AHeavenDirector::GetDebugRescuedOverride(const Engine::UWorld* World) {
		const AHeavenDirector* Director{FindStageDirector(World)};
		return Director != nullptr ? Director->mDebugRescuedOverride : 0;
	}

	float AHeavenDirector::GetStartCameraHeight() const {
		return GetActorTransform().mLocation.z + mStartHeight;
	}

	void AHeavenDirector::SetSceneHidden(bool Hidden) {
		if (mStageScenePrefix.empty()) {
			return;
		}

		for (const Engine::ULevel* Level : GetWorld()->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				if (Actor == nullptr || Actor->IsPendingDestroy() || !Actor->GetName().starts_with(mStageScenePrefix)) {
					continue;
				}

				// 스카이돔처럼 메시가 아닌 것은 액터 가시성으로, 메시는 게임 중 숨김으로 가린다
				Actor->SetVisible(!Hidden);

				// 처음부터 게임 중 숨김이던 것(스포너 방향 화살표 등)은 건드리지 않는다. 숨긴 것만 기억했다가 드러낸다
				if (Hidden) {
					for (const auto& Component : Actor->GetComponents()) {
						auto* Primitive{CoreUObject::Cast<Engine::UPrimitiveComponent>(Component.get())};

						if (Primitive != nullptr && !Primitive->IsHiddenInGame()) {
							Primitive->SetHiddenInGame(true);
							mSceneHiddenPrimitives.push_back(CoreUObject::MakeObjectRef(Primitive));
						}
					}
				}
			}
		}

		if (!Hidden) {
			for (const auto& Handle : mSceneHiddenPrimitives) {
				if (Engine::UPrimitiveComponent* Primitive{Handle.Get()}) {
					Primitive->SetHiddenInGame(false);
				}
			}

			mSceneHiddenPrimitives.clear();
		}
	}

	void AHeavenDirector::RevealScene() {
		if (mRevealed || GetWorld() == nullptr) {
			return;
		}

		mRevealed = true;
		mMoodTime = 0.0f;
		SetSceneHidden(false);

		// 맵의 해·주변광·안개를 찾아 지금 값을 기억한다. 천국 쪽 액터(이름 앞부분)는 건너뛴다
		mSun = nullptr;
		mAmbient = nullptr;
		mFog = nullptr;

		for (const Engine::ULevel* Level : GetWorld()->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				if (Actor == nullptr || Actor->IsPendingDestroy() || (!mStageScenePrefix.empty() && Actor->GetName().starts_with(mStageScenePrefix))) {
					continue;
				}

				for (const auto& Component : Actor->GetComponents()) {
					if (auto* Sun{CoreUObject::Cast<Engine::UDirectionalLightComponent>(Component.get())}; Sun != nullptr && mSun == nullptr) {
						mSun = Sun;
						mSunStartIntensity = Sun->GetIntensity();
						mSunStartColor = FVector{Sun->GetLightColor().x, Sun->GetLightColor().y, Sun->GetLightColor().z};
					} else if (auto* Ambient{CoreUObject::Cast<Engine::UAmbientLightComponent>(Component.get())}; Ambient != nullptr && mAmbient == nullptr) {
						mAmbient = Ambient;
						mAmbientStartIntensity = Ambient->GetIntensity();
						mAmbientStartColor = FVector{Ambient->GetLightColor().x, Ambient->GetLightColor().y, Ambient->GetLightColor().z};
					} else if (auto* Fog{CoreUObject::Cast<Engine::UHeightFogComponent>(Component.get())}; Fog != nullptr && mFog == nullptr) {
						mFog = Fog;
						mFogStartDensity = Fog->GetFogDensity().GetBase();
						mFogStartOpacity = Fog->GetFogMaxOpacity();
						mFogStartColor = FVector{Fog->GetFogInscatteringColor().x, Fog->GetFogInscatteringColor().y, Fog->GetFogInscatteringColor().z};
					}
				}
			}
		}

		MACAW_LOG(LogHeaven, Log, "[Heaven] Heaven above the stage is revealed");
	}

	void AHeavenDirector::UpdateMood(float DeltaTime) {
		if (!mRevealed || mMoodTime > mMoodBlendSeconds) {
			return;
		}

		mMoodTime += DeltaTime;
		const float T{SmoothStep(mMoodBlendSeconds > 0.0f ? mMoodTime / mMoodBlendSeconds : 1.0f)};

		if (mSun != nullptr) {
			mSun->SetIntensity(Lerp(mSunStartIntensity, mSunIntensity, T));
			mSun->SetLightColor(ToColor(Lerp(mSunStartColor, mSunColor, T)));
		}

		if (mAmbient != nullptr) {
			mAmbient->SetIntensity(Lerp(mAmbientStartIntensity, mAmbientIntensity, T));
			mAmbient->SetLightColor(ToColor(Lerp(mAmbientStartColor, mAmbientColor, T)));
		}

		if (mFog != nullptr) {
			mFog->SetFogDensity(Core::FInverseLength::FromBase(Lerp(mFogStartDensity, mFogDensity, T)));
			mFog->SetFogMaxOpacity(Lerp(mFogStartOpacity, mFogMaxOpacity, T));
			mFog->SetFogInscatteringColor(ToColor(Lerp(mFogStartColor, mFogColor, T)));
		}
	}

	float AHeavenDirector::GetClearHoldSeconds() const {
		return std::max(mClearHoldSeconds, 0.0f);
	}

	bool AHeavenDirector::IsFinaleLookingUp() const {
		return !mFinale || mFinaleTime >= mGoalWatchSeconds + mSkyTiltSeconds * 0.5f;
	}

	bool AHeavenDirector::IsFinaleDone() const {
		return !mFinale || mFinaleTime >= mGoalWatchSeconds + mSkyTiltSeconds;
	}

	bool AHeavenDirector::StartStageFinale() {
		Engine::UWorld* World{GetWorld()};
		Engine::APlayerCameraManager* CameraManager{World != nullptr ? World->GetPlayerCameraManager() : nullptr};

		if (mFinale || CameraManager == nullptr || !CameraManager->HasCameraCache()) {
			return false;
		}

		Engine::ACameraActor* Camera{CoreUObject::Cast<Engine::ACameraActor>(World->SpawnActor(Engine::ACameraActor::StaticClass()))};
		Engine::UCameraComponent* CameraComponent{Camera != nullptr ? Camera->GetCameraComponent() : nullptr};

		if (CameraComponent == nullptr) {
			MACAW_LOG(LogHeaven, Warning, "[Heaven] Could not spawn the finale camera");
			return false;
		}

		Engine::APlayerController* Controller{World->GetFirstPlayerController()};
		Engine::ACharacter* Player{Controller != nullptr ? CoreUObject::Cast<Engine::ACharacter>(Controller->GetPawn()) : nullptr};
		const FVector PlayerLocation{Player != nullptr ? Player->GetActorLocation() : CameraManager->GetCameraLocation()};

		// 목적지: 플레이어에서 가장 가까운 출구(클리어는 보통 플레이어가 출구에 들어가서 일어난다). 출구가 없으면 플레이어 자리
		mGoal = PlayerLocation;
		FBox GoalBounds{};
		bool HasGoal{};
		float BestDistance{-1.0f};

		for (const Engine::ULevel* Level : World->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				const auto* Goal{CoreUObject::Cast<Engine::AEscapeGoalVolume>(Actor.get())};

				if (Goal == nullptr || Goal->IsPendingDestroy() || !Goal->IsGoalEnabled() || Goal->GetTriggerBox() == nullptr) {
					continue;
				}

				const FBox Bounds{Goal->GetTriggerBox()->GetWorldBounds()};
				const FVector Center{(Bounds.mMinimum.x + Bounds.mMaximum.x) * 0.5f, (Bounds.mMinimum.y + Bounds.mMaximum.y) * 0.5f, Bounds.mMinimum.z};
				const float DX{Center.x - PlayerLocation.x};
				const float DY{Center.y - PlayerLocation.y};
				const float Distance{DX * DX + DY * DY};

				if (BestDistance < 0.0f || Distance < BestDistance) {
					BestDistance = Distance;
					mGoal = Center;
					GoalBounds = Bounds;
					HasGoal = true;
				}
			}
		}

		// 맵 가운데는 천국 기준점 아래(천국을 맵 가운데 위에 띄운다). 장면 2는 목적지에서 맵 바깥쪽으로 물러나 맵을 내려다본다
		const FVector Anchor{GetActorTransform().mLocation};
		mMapCenter = FVector{Anchor.x, Anchor.y, mGoal.z};
		float OutX{mGoal.x - mMapCenter.x};
		float OutY{mGoal.y - mMapCenter.y};
		const float OutLength{std::sqrt(OutX * OutX + OutY * OutY)};

		if (OutLength < 1.0f) {
			const FVector View{CameraManager->GetCameraLocation()};
			OutX = View.x - mGoal.x;
			OutY = View.y - mGoal.y;
		}

		const float OutYaw{std::atan2(OutY, OutX)};
		mFinaleOut = FVector{std::cos(OutYaw), std::sin(OutYaw), 0.0f};

		// 장면 1은 출구 입구(사람들이 걸어 들어오는 쪽) 정면에서 본다. 출구 상자의 네 면 바깥으로 걷기 가능한 칸이 가장 길게 이어진 쪽이 입구다.
		// 같으면 맵 가운데 쪽, 걸을 칸을 못 찾으면 맵 가운데 쪽을 입구로 본다
		float InYaw{OutYaw + 3.14159265358979f};
		const Engine::AEscapeGrid* Grid{Engine::AEscapeGrid::Find(World)};

		if (HasGoal && Grid != nullptr && Grid->HasCells()) {
			const float Cell{std::max(Grid->GetCellSize(), 0.1f)};
			const float HalfX{(GoalBounds.mMaximum.x - GoalBounds.mMinimum.x) * 0.5f};
			const float HalfY{(GoalBounds.mMaximum.y - GoalBounds.mMinimum.y) * 0.5f};
			const FVector Sides[4]{{1.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, -1.0f, 0.0f}};
			Int32 BestCount{};
			float BestToCenter{-2.0f};

			for (const FVector& Side : Sides) {
				const float Edge{Side.x != 0.0f ? HalfX : HalfY};
				Int32 Count{};

				for (Int32 Step{1}; Step <= 4; ++Step) {
					const float Reach{Edge + Cell * (static_cast<float>(Step) - 0.5f)};
					const FVector Probe{mGoal.x + Side.x * Reach, mGoal.y + Side.y * Reach, mGoal.z};
					Engine::FEscapeCellIndex Found{};

					if (!Grid->FindBestCell(Probe, Cell * 0.5f, Found)) {
						break;
					}

					++Count;
				}

				const float ToCenter{-(Side.x * mFinaleOut.x + Side.y * mFinaleOut.y)};

				if (Count > BestCount || (Count == BestCount && Count > 0 && ToCenter > BestToCenter)) {
					BestCount = Count;
					BestToCenter = ToCenter;
					InYaw = std::atan2(Side.y, Side.x);
				}
			}
		}

		InYaw += mGoalCameraYawOffset * RadiansPerDegree;
		mFinaleIn = FVector{std::cos(InYaw), std::sin(InYaw), 0.0f};

		// 플레이어도 군중과 함께 승천한다: 중력·바닥 판정·흐름 없이 이 액터가 위치를 옮긴다(멈춰 있으니 Idle 자세)
		mAscender = CoreUObject::MakeObjectRef(Player);
		mAscendRising = false;
		mAscendVanished = false;
		mAscendRise = 0.0f;

		if (Player != nullptr) {
			mAscendStart = PlayerLocation;

			if (Engine::UCharacterMovementComponent* Movement{Player->GetCharacterMovement()}) {
				Movement->StopMovementImmediately();
				Movement->SetMovementMode(Engine::EMovementMode::None);
			}
		}

		mFinaleCamera = CoreUObject::MakeObjectRef(Camera);
		mFinaleTime = 0.0f;
		mFinale = true;
		mFinaleHold = true;

		CameraComponent->SetFieldOfView(CameraManager->GetFieldOfView());
		UpdateFinale(0.0f);

		if (!CameraManager->SetViewTargetWithBlend(Camera, Core::FTime::FromBase(std::max(mGoalBlendSeconds, 0.0f)), Engine::EViewTargetBlendFunction::Cubic)) {
			MACAW_LOG(LogHeaven, Warning, "[Heaven] Could not blend to the finale camera");
		}

		MACAW_LOG(LogHeaven, Log, "[Heaven] Showing the crowd ascending at the destination");
		return true;
	}

	bool AHeavenDirector::ContinueStageFinale() {
		if (!mFinale && !StartStageFinale()) {
			return false;
		}

		mFinaleHold = false;
		return true;
	}

	void AHeavenDirector::UpdateFinale(float DeltaTime) {
		if (!mFinale) {
			return;
		}

		mFinaleTime += DeltaTime;

		// 남은 사람을 기다리는 동안은 장면 1(출구를 내려다봄)에 머문다
		if (mFinaleHold) {
			mFinaleTime = std::min(mFinaleTime, mGoalWatchSeconds);
		}
		const Engine::UCrowdSubsystem* Crowd{GetWorld()->GetSubsystem<Engine::UCrowdSubsystem>()};

		// 플레이어 승천: 군중 설정 "Crowd Ascend"의 빠르기로 떠올라 같은 높이에서 빛 속으로 사라진다
		Engine::ACharacter* Ascender{mAscender.Get()};

		if (Ascender != nullptr && !Ascender->IsPendingDestroy() && !mAscendVanished && mPlayerAscendDelaySeconds >= 0.0f && mFinaleTime >= mPlayerAscendDelaySeconds && Crowd != nullptr) {
			const Engine::FCrowdSettings& Settings{Crowd->GetSettings()};

			if (!mAscendRising) {
				mAscendRising = true;
				mAscendSpeed = std::max(Settings.mAscendStartSpeed, 0.0f);

				if (mPlayerColumnRadius > 0.0f) {
					const FVector Base{mAscendStart.x, mAscendStart.y, mAscendStart.z - 1.0f};
					const_cast<Engine::UCrowdSubsystem*>(Crowd)->AddLightColumn(Base, std::max(Settings.mAscendVanishHeight, 1.0f) + 10.0f, mPlayerColumnRadius);
				}
			}

			mAscendSpeed = std::min(mAscendSpeed + Settings.mAscendAcceleration * DeltaTime, std::max(Settings.mAscendMaxSpeed, Settings.mAscendStartSpeed));
			mAscendRise += mAscendSpeed * DeltaTime;
			Ascender->SetActorLocation(FVector{mAscendStart.x, mAscendStart.y, mAscendStart.z + mAscendRise});
			SpawnPlayerBeam(FVector{mAscendStart.x, mAscendStart.y, mAscendStart.z + mAscendRise + 0.9f}, Settings, DeltaTime);

			if (mAscendRise >= Settings.mAscendVanishHeight) {
				Ascender->SetVisible(false);
				mAscendVanished = true;
			}
		}

		Engine::ACameraActor* Camera{mFinaleCamera.Get()};

		if (Camera == nullptr || Camera->IsPendingDestroy()) {
			return;
		}

		// 장면 1: 출구 입구 쪽 대각선 위에서 출구를 내려다본다. 보는 동안 천천히 오른다
		const float Watch{SmoothStep(mFinaleTime / std::max(mGoalWatchSeconds, 0.01f))};
		const FVector GoalPosition{mGoal.x + mFinaleIn.x * mGoalCameraDistance, mGoal.y + mFinaleIn.y * mGoalCameraDistance, mGoal.z + mGoalCameraHeight + mGoalDriftHeight * Watch};
		const FVector GoalLook{mGoal.x, mGoal.y, mGoal.z + mGoalLookHeight};

		const FVector Position{GoalPosition};
		FVector Look{GoalLook};

		if (mFinaleTime > mGoalWatchSeconds) {
			if (!mRevealed) {
				// 아직 내려다보는 동안(하늘이 화면 밖) 천국을 드러내고 빛·안개를 바꾸기 시작한다
				RevealScene();
			}

			// 장면 2: 자리와 좌우 방향은 그대로, 내려다보던 각에서 하늘 쪽 각까지 고개만 든다
			const float DX{GoalLook.x - Position.x};
			const float DY{GoalLook.y - Position.y};
			const float Flat{std::max(std::sqrt(DX * DX + DY * DY), 0.001f)};
			const float StartPitch{std::atan2(GoalLook.z - Position.z, Flat)};
			const float Tilt{SmoothStep((mFinaleTime - mGoalWatchSeconds) / std::max(mSkyTiltSeconds, 0.01f))};
			const float Pitch{Lerp(StartPitch, std::clamp(mSkyPitchDegrees, -89.0f, 89.0f) * 3.14159265f / 180.0f, Tilt)};
			Look = FVector{Position.x + DX / Flat * std::cos(Pitch), Position.y + DY / Flat * std::cos(Pitch), Position.z + std::sin(Pitch)};
		}

		FTransform Transform{};
		Transform.mLocation = Position;
		Transform.mRotation = LookAt(Position, Look).Quaternion();
		Camera->SetActorTransform(Transform);
	}

	void AHeavenDirector::ReturnToMainMenu() {
		// 일시정지 메뉴의 "메인 메뉴"와 같은 화면 전환을 쓴다
		constexpr const char* MainMenuScenePath{"Maps/MainMenu.masset"};
		const Engine::UGameInstance* GameInstance{GetWorld()->GetGameInstance()};
		Engine::UScreenTransitionSubsystem* ScreenTransition{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UScreenTransitionSubsystem>() : nullptr};

		if (ScreenTransition == nullptr) {
			MACAW_LOG(LogHeaven, Warning, "[Heaven] Cannot return to the main menu: no screen transition subsystem");
			return;
		}

		Engine::FLevelTransitionRequest Request{};
		Request.mMode = Engine::ELevelTransitionMode::Direct;
		Request.mTargetScenePath = MainMenuScenePath;

		if (!ScreenTransition->StartWipeTransition(Request)) {
			MACAW_LOG(LogHeaven, Warning, "[Heaven] Could not start the transition to '{}'", MainMenuScenePath);
			return;
		}

		mReturning = true;
		MACAW_LOG(LogHeaven, Log, "[Heaven] Returning to the main menu");
	}

	void AHeavenDirector::SpawnPlayerBeam(const FVector& BodyCenter, const Engine::FCrowdSettings& Settings, float DeltaTime) {
		// 에셋의 빛기둥 에미터 번호(FCrowdTrailEffects와 같다)
		constexpr std::size_t BeamEmitter{3};

		// 군중 꼬리와 같은 간격으로 뿌린다
		mBeamTimer -= DeltaTime;

		if (mBeamTimer > 0.0f || Settings.mAscendBeamBurst == 0 || Settings.mAscendTrailTemplate.empty()) {
			return;
		}

		mBeamTimer = std::max(Settings.mAscendTrailInterval, 0.01f);

		auto* Actor{CoreUObject::Cast<Engine::AParticleSystemActor>(mBeamActor.Get())};

		if (Actor == nullptr) {
			Actor = CoreUObject::Cast<Engine::AParticleSystemActor>(GetWorld()->SpawnActor(Engine::AParticleSystemActor::StaticClass()));

			if (Actor == nullptr || Actor->GetParticleSystemComponent() == nullptr) {
				return;
			}

			// 파티클은 월드 좌표로 넣으므로 액터 위치는 상관없다
			Actor->GetParticleSystemComponent()->SetTemplatePath(Settings.mAscendTrailTemplate);
			Actor->GetParticleSystemComponent()->ActivateSystem(true);
			mBeamActor = CoreUObject::MakeObjectRef<Engine::AActor>(Actor);
		}

		const auto& Instances{Actor->GetParticleSystemComponent()->GetEmitterInstances()};

		if (BeamEmitter < Instances.size() && Instances[BeamEmitter] != nullptr) {
			Instances[BeamEmitter]->ForceSpawn(static_cast<Int32>(std::min<Uint32>(Settings.mAscendBeamBurst, 64u)), BodyCenter, FVector{0.0f, 0.0f, 0.0f});
		}
	}

	void AHeavenDirector::StartFromStage(Uint32 Rescued) {
		if (mStarted || GetWorld() == nullptr) {
			return;
		}

		RevealScene();

		// 클리어 배너를 걷어 낸다
		if (Engine::UStageClearSubsystem* StageClear{GetWorld()->GetSubsystem<Engine::UStageClearSubsystem>()}) {
			StageClear->DismissBanner();
		}

		mTime = 0.0f;
		Begin(Rescued, true);
	}

	void AHeavenDirector::Begin(Uint32 Rescued, bool FromStage) {
		mStarted = true;
		mAnchor = GetActorTransform().mLocation;

		Engine::UWorld* World{GetWorld()};

		// 디버그 확인용: 아무도 못 살렸거나 인원이 없으면 정한 인원으로 로고를 만든다
		if (Rescued == 0 && mDebugEmptyRescuedCount > 0) {
			Rescued = mDebugEmptyRescuedCount;
		}

		// 디버그용: 구출 0명일 때만 정한 인원으로 로고를 만든다(1명 이상이면 실제 구출 수)
		if (Rescued == 0 && mDebugRescuedOverride > 0) {
			Rescued = mDebugRescuedOverride;
		}

		mRescued = Rescued;

		// 다음에 이 맵을 바로 열었을 때 예전 판의 인원을 쓰지 않도록 읽은 뒤 지운다
		if (Engine::UGameInstance* GameInstance{World->GetGameInstance()}) {
			GameInstance->RemoveSessionValue(Engine::UHeavenTransitionSubsystem::RescuedSessionKey);
		}

		// 군중: 걷는 사람 없이 로고만. 무작위 순서로 채우고, 날아가는 동안 빛 꼬리를 남긴다(몸은 사람으로 보이게 살짝만 빛난다)
		if (Engine::UCrowdSubsystem* Crowd{World->GetSubsystem<Engine::UCrowdSubsystem>()}) {
			Engine::FCrowdSettings& Settings{Crowd->GetSettings()};

			// 맵에 둔 스포너(사람은 만들지 않음)의 Settings를 겉모습 기준으로 빌린다: 캐릭터 방향, 로고 칸 수·간격, 사람 크기 등
			if (const Engine::ACrowdSpawner* Look{FindLookSpawner(World, mStageScenePrefix)}) {
				Settings = Look->GetSettings();
			}

			Settings.mOrbitShape = Engine::ECrowdOrbitShape::Logo;
			Settings.mLogoRandomOrder = true;
			Settings.mLogoYawDegrees = mLogoYawDegrees;
			Settings.mOrbitLift = mLogoLift;
			Settings.mOrbitFollowSpeed = mFlightFollowSpeed;
			Settings.mOrbitFlightGlow = mFlyerGlow;
			Settings.mOrbitArriveBlendDistance = mFlyerArriveDistance;
			Settings.mAscendColumnHaze = mLightColumnHaze;
			Settings.mAscendColumnMotes = mLightColumnMotes;
			Settings.mOrbitFlightTrail = mFlyerTrailMax > 0;
			Settings.mAscendTrailMax = mFlyerTrailMax;
			Settings.mOrbitMaxMembers = std::max(Settings.mOrbitMaxMembers, Rescued);
			Settings.mShowcaseEnabled = true;

			if (Crowd->StartShowcase(mAnchor)) {
				const FVector Normal{GetLogoNormal()};
				const FVector From{mAnchor.x + Normal.x * mFlyerForward, mAnchor.y + Normal.y * mFlyerForward, mAnchor.z - mFlyerDepth};
				Crowd->QueueShowcaseFlyers(Rescued, From, mFlyerRadius, mFillSeconds);

				// 승천 빛줄기: 사람들이 나타나는 구름 아래부터 광장 높이까지 빛이 내려온다. 로고 앞은 가리지 않게 광장 위 6 m에서 끊는다
				if (mLightColumnHaze > 0 || mLightColumnMotes > 0) {
					const FVector Base{From.x, From.y, From.z - 10.0f};
					Crowd->AddLightColumn(Base, mAnchor.z + 6.0f - Base.z, mLightColumnRadius);
				}
			}
		}

		MACAW_LOG(LogHeaven, Log, "[Heaven] {} rescued people rise to the logo", Rescued);

		Engine::APlayerController* Controller{World->GetFirstPlayerController()};

		// 조작과 게임 HUD를 막는다(Esc 일시정지는 된다)
		if (Controller != nullptr) {
			mSavedInputMode = Controller->GetInputMode();
			Controller->SetInputMode(Engine::EPlayerInputMode::UIOnly);
			mInputLocked = true;

			if (auto* GameplayHud{CoreUObject::Cast<Engine::AGameplayHUD>(Controller->GetHUD())}) {
				GameplayHud->SetCutsceneMode(true);
			}
		}

		// 왼쪽 위 살린 사람 수. 게임 HUD 위, 흰 덮개 아래에 둔다
		if (Engine::AHUD* Hud{World->GetHUD()}) {
			std::unique_ptr<Engine::UHeavenRescuedWidget> Widget{CoreUObject::NewObject<Engine::UHeavenRescuedWidget>()};

			if (Widget != nullptr) {
				Engine::UHeavenRescuedWidget* RawWidget{Widget.get()};

				if (Hud->AddWidget(std::move(Widget), RescuedZOrder)) {
					mRescuedWidget = CoreUObject::MakeObjectRef(RawWidget);
				}
			}
		}

		// 연출 카메라
		Engine::ACameraActor* Camera{CoreUObject::Cast<Engine::ACameraActor>(World->SpawnActor(Engine::ACameraActor::StaticClass()))};

		if (Camera != nullptr) {
			mCamera = CoreUObject::MakeObjectRef(Camera);
			UpdateCamera(0.0f);

			Engine::APlayerCameraManager* CameraManager{World->GetPlayerCameraManager()};

			if (FromStage) {
				// 스테이지에서 이어질 때는 지금 화면(고개 든 카메라)에서 천국 카메라로 부드럽게 옮겨 간다
				if (CameraManager == nullptr || !CameraManager->SetViewTargetWithBlend(Camera, Core::FTime::FromBase(std::max(mStageCameraBlendSeconds, 0.0f)), Engine::EViewTargetBlendFunction::Cubic)) {
					MACAW_LOG(LogHeaven, Warning, "[Heaven] Could not blend to the heaven camera");
				}
			} else {
				if (CameraManager != nullptr) {
					CameraManager->SetViewTarget(Camera);
				}

				if (Engine::UCameraComponent* Component{Camera->GetCameraComponent()}) {
					World->SetActiveCamera(Component);
				}
			}
		} else {
			MACAW_LOG(LogHeaven, Warning, "[Heaven] Could not spawn the heaven camera");
		}

		// 마지막 스테이지의 흰 화면에서 이어지도록 흰빛으로 덮고 시작해 걷어 낸다. 스테이지 위 천국은 덮개 없이 이어진다
		if (Engine::AHUD* Hud{FromStage ? nullptr : World->GetHUD()}) {
			std::unique_ptr<Engine::UHeavenFadeWidget> Widget{CoreUObject::NewObject<Engine::UHeavenFadeWidget>()};

			if (Widget != nullptr) {
				Widget->SetAmount(1.0f);
				Engine::UHeavenFadeWidget* RawWidget{Widget.get()};

				if (Hud->AddWidget(std::move(Widget), FadeZOrder)) {
					mFade = CoreUObject::MakeObjectRef(RawWidget);
				}
			}
		}

		PlaySound(mWindSoundPath, mWindVolume);
		PlaySound(mChoirSoundPath, mChoirVolume);
		mAmbientTimer = 0.0f;
	}

	FVector AHeavenDirector::GetLogoNormal() const {
		return {std::cos(mLogoYawDegrees * RadiansPerDegree), std::sin(mLogoYawDegrees * RadiansPerDegree), 0.0f};
	}

	FVector AHeavenDirector::GetLogoCenter() const {
		const Engine::UCrowdSubsystem* Crowd{GetWorld()->GetSubsystem<Engine::UCrowdSubsystem>()};
		FVector Center{};
		float Width{};
		float Height{};
		bool Logo{};

		if (Crowd != nullptr && Crowd->GetOrbitFocus(Center, Width, Height, Logo)) {
			return Center;
		}

		return {mAnchor.x, mAnchor.y, mAnchor.z + mLogoLift + FallbackLogoHeight * 0.5f};
	}

	void AHeavenDirector::UpdateZoom(float DeltaTime) {
		// 조작을 UI 전용으로 막으므로 게임 경로 휠이 0일 수 있다. 그때는 원본(애플리케이션) 경로 휠을 쓴다
		const Core::FInput* Input{GetWorld()->GetFrameInput()};
		float Wheel{};

		if (Input != nullptr) {
			Wheel = Input->GetMouseWheel(Core::EInputRoute::Game);

			if (Wheel == 0.0f) {
				Wheel = Input->GetMouseWheel(Core::EInputRoute::Application);
			}
		}

		if (Wheel != 0.0f && std::isfinite(Wheel)) {
			const float StepRatio{std::clamp(mZoomStep, 0.01f, 0.9f)};
			const float MinZoom{std::max(std::min(mMinZoom, mMaxZoom), 0.05f)};
			const float MaxZoom{std::max(mMinZoom, mMaxZoom)};
			mZoomTarget = std::clamp(mZoomTarget * std::pow(1.0f - StepRatio, Wheel), MinZoom, MaxZoom);
		}

		mZoom += (mZoomTarget - mZoom) * (1.0f - std::exp(-6.0f * DeltaTime));
	}

	void AHeavenDirector::UpdateCamera(float) {
		Engine::ACameraActor* Camera{mCamera.Get()};

		if (Camera == nullptr || Camera->IsPendingDestroy()) {
			return;
		}

		const FVector Normal{GetLogoNormal()};
		const FVector Center{GetLogoCenter()};
		const float Back{mFlyerForward + 30.0f};

		// 1) 구름 아래: 무리가 나타나는 곳 앞에서 위를 올려다본다
		const FVector StartPos{mAnchor.x + Normal.x * Back, mAnchor.y + Normal.y * Back, mAnchor.z + mStartHeight};
		const FVector StartLook{mAnchor.x + Normal.x * mFlyerForward, mAnchor.y + Normal.y * mFlyerForward, mAnchor.z + mStartHeight + 40.0f};
		// 2) 구름을 뚫는 순간: 위의 로고 쪽을 본다
		const FVector CloudPos{StartPos.x, StartPos.y, mAnchor.z + mCloudHeight};
		// 3) 전경: 로고 정면에서 좌우로 천천히 흔들린다. 휠로 거리를 바꾼다
		const float Sway{mTime > mRiseSeconds + mRevealSeconds && mSwayPeriodSeconds > 0.0f ?
			std::sin((mTime - mRiseSeconds - mRevealSeconds) / mSwayPeriodSeconds * 6.28318530717959f) * mSwayDegrees * RadiansPerDegree : 0.0f};
		const float SwayCos{std::cos(Sway)};
		const float SwaySin{std::sin(Sway)};
		const FVector SwayNormal{Normal.x * SwayCos - Normal.y * SwaySin, Normal.x * SwaySin + Normal.y * SwayCos, 0.0f};
		const float Distance{mViewDistance * mZoom};
		const FVector FinalPos{Center.x + SwayNormal.x * Distance, Center.y + SwayNormal.y * Distance, Center.z + mViewHeight * mZoom};

		FVector Position{};
		FVector Look{};

		if (mTime < mRiseSeconds) {
			const float T{SmoothStep(mTime / std::max(mRiseSeconds, 0.01f))};
			Position = Lerp(StartPos, CloudPos, T);
			Look = Lerp(StartLook, Center, T * T);
		} else {
			const float T{SmoothStep((mTime - mRiseSeconds) / std::max(mRevealSeconds, 0.01f))};
			Position = Lerp(CloudPos, FinalPos, T);
			Look = Center;
		}

		FTransform Transform{};
		Transform.mLocation = Position;
		Transform.mRotation = LookAt(Position, Look).Quaternion();
		Camera->SetActorTransform(Transform);
	}

	void AHeavenDirector::UpdateSounds(float DeltaTime) {
		// 배경음: 반복 길이마다 다시 튼다
		mAmbientTimer += DeltaTime;

		if (mAmbientLoopSeconds > AmbientOverlapSeconds && mAmbientTimer >= mAmbientLoopSeconds - AmbientOverlapSeconds) {
			mAmbientTimer = 0.0f;
			PlaySound(mWindSoundPath, mWindVolume);
			PlaySound(mChoirSoundPath, mChoirVolume);
		}

		// 자리에 박힌 사람이 늘었으면 "띵". 많이 몰려도 초당 정해진 횟수까지만 낸다
		const Engine::UCrowdSubsystem* Crowd{GetWorld()->GetSubsystem<Engine::UCrowdSubsystem>()};

		if (Crowd == nullptr) {
			return;
		}

		const float MaxPerSecond{std::max(mDingMaxPerSecond, 0.0f)};
		mDingBudget = std::min(mDingBudget + MaxPerSecond * DeltaTime, std::max(MaxPerSecond * 0.25f, 1.0f));

		const Uint32 Seated{Crowd->GetOrbitSeatedCount()};

		if (Seated > mSeatedSeen && mDingBudget >= 1.0f) {
			mDingBudget -= 1.0f;
			PlaySound(mDingSoundPath, mDingVolume);
		}

		mSeatedSeen = Seated;
	}

	void AHeavenDirector::PlaySound(const Core::FString& Path, float Volume) const {
		const Engine::UGameInstance* GameInstance{GetWorld()->GetGameInstance()};
		Engine::UAudioSubsystem* Audio{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UAudioSubsystem>() : nullptr};

		if (Audio != nullptr && !Path.empty() && Volume > 0.0f) {
			Audio->PlaySound2D(Path, Volume);
		}
	}

}
