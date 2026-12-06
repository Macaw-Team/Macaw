#include "Engine/Week15/UHeavenTransitionSubsystem.h"

#include "Core/Log/Log.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "Core/Math/FTransform.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/ACameraActor.h"
#include "Engine/AHUD.h"
#include "Engine/APlayerCameraManager.h"
#include "Engine/Component/UCameraComponent.h"
#include "Engine/Crowd/FCrowdSettings.h"
#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Engine/FWorldContext.h"
#include "Engine/UGameInstance.h"
#include "Engine/UWorld.h"
#include "Engine/UWorldSettings.h"
#include "Engine/Week15/AHeavenDirector.h"
#include "Engine/Week15/AStageTimer.h"
#include "Engine/Week15/UFastForwardSubsystem.h"
#include "Engine/Week15/UHeavenFadeWidget.h"
#include "Engine/Week15/UStageClearSubsystem.h"
#include "Engine/Week15/UVipRecordSubsystem.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace Engine {

	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogHeavenTransition, Log, All);

		// 흰 덮개는 클리어 배너(900)와 스테이지 선택(1000)보다 위에 둔다
		constexpr Int32 FadeZOrder{1500};

		constexpr float RadiansPerDegree{3.14159265358979f / 180.0f};

		// 맵 위 천국은 하늘을 오래 비추지 않도록 고개를 다 든 뒤 이만큼(실제 초)만 남은 게임을 기다린다. 남은 사람은 구출로 친다
		constexpr float StageHeavenMaxWaitSeconds{2.0f};

		float SmoothStep(float T) {
			const float X{std::clamp(T, 0.0f, 1.0f)};
			return X * X * (3.0f - 2.0f * X);
		}
	}

	UHeavenTransitionSubsystem::UHeavenTransitionSubsystem() = default;

	UHeavenTransitionSubsystem::~UHeavenTransitionSubsystem() = default;

	void UHeavenTransitionSubsystem::Deinitialize() {
		mPhase = EPhase::Idle;
		mFade = {};
		mLookCamera = {};
		mStageHeaven = {};
		mFastFinish = false;

		Engine::UWorldSubsystem::Deinitialize();
	}

	bool UHeavenTransitionSubsystem::IsHeavenStage(const Engine::UWorld* World) {
		// 맵 위에 천국을 띄운 맵은 다음 맵이 없어도 된다
		if (Engine::AHeavenDirector::FindStageDirector(World) != nullptr) {
			return true;
		}

		const Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};
		const Engine::UWorldSettings* WorldSettings{World != nullptr ? World->GetWorldSettings() : nullptr};

		return Crowd != nullptr && Crowd->GetSettings().mHeavenTransitionEnabled && WorldSettings != nullptr && !WorldSettings->GetDefaultTargetMap().empty();
	}

	bool UHeavenTransitionSubsystem::IsActive() const {
		return mPhase != EPhase::Idle;
	}

	bool UHeavenTransitionSubsystem::GetTimeScaleOverride(float& OutScale) const {
		switch (mPhase) {
			case EPhase::Ascending:
				// 맵 위 천국은 하늘로 고개를 들어 맵이 화면에서 벗어난 뒤부터 남은 게임을 배속으로 끝낸다
				OutScale = mFastFinish ? mFinishScale : 1.0f;
				return true;

			case EPhase::Showing:
			case EPhase::Looking:
			case EPhase::Fading:
			case EPhase::Heaven:
			case EPhase::Leaving:
				// 클리어 뒤 맵을 보여 주는 동안은 용암을 기다리는 4배속 대신 원래 빠르기로 보여 준다
				OutScale = 1.0f;
				return true;

			case EPhase::Finishing:
				OutScale = mFinishScale;
				return true;

			default:
				return false;
		}
	}

	void UHeavenTransitionSubsystem::Tick(float DeltaTime) {
		Engine::UWorldSubsystem::Tick(DeltaTime);

		Engine::UWorld* World{GetWorld()};

		if (World == nullptr || mPhase == EPhase::Leaving || mPhase == EPhase::Heaven) {
			return;
		}

		// 월드 시간 배율을 빼서 실제 시간으로 잰다
		const Engine::UFastForwardSubsystem* FastForward{World->GetSubsystem<Engine::UFastForwardSubsystem>()};
		const float Scale{FastForward != nullptr ? std::max(FastForward->GetScale(), 0.0001f) : 1.0f};
		const float RealSeconds{std::isfinite(DeltaTime) ? std::max(DeltaTime, 0.0f) / Scale : 0.0f};

		if (mPhase == EPhase::Idle) {
			const Engine::UStageClearSubsystem* StageClear{World->GetSubsystem<Engine::UStageClearSubsystem>()};

			// 다른 맵처럼 클리어 뒤 남은 사람을 다 기다린 다음(용암 대기·배속이 끝나 계속 입력을 받을 때) 시작한다. 구출 0명 실패면 시작하지 않는다
			if (StageClear == nullptr || !StageClear->IsAwaitingContinue() || !IsHeavenStage(World)) {
				return;
			}

			// 값은 시작할 때 한 번 읽는다. 군중 설정은 스포너(맵)마다 다르다
			const Engine::FCrowdSettings& Settings{World->GetSubsystem<Engine::UCrowdSubsystem>()->GetSettings()};
			mDelaySeconds = std::max(Settings.mHeavenDelaySeconds, 0.0f);
			mFadeSeconds = std::max(Settings.mHeavenFadeSeconds, 0.0f);
			mFinishScale = std::clamp(Settings.mHeavenFinishTimeScale, 1.0f, 200.0f);
			mFinishMaxSeconds = std::max(Settings.mHeavenFinishMaxSeconds, 0.0f);
			mFinishMaxSubsteps = std::max(Settings.mHeavenFinishMaxSubsteps, 1u);
			mLookEnabled = Settings.mHeavenLookEnabled;
			mLookDownSeconds = std::max(Settings.mHeavenLookDownSeconds, 0.0f);
			mLookDownPitch = std::clamp(Settings.mHeavenLookDownPitch, -89.0f, 89.0f);
			mLookUpSeconds = std::max(Settings.mHeavenLookUpSeconds, 0.01f);
			mLookUpPitch = std::clamp(Settings.mHeavenLookUpPitch, -89.0f, 89.0f);
			mLookPullBack = Settings.mHeavenLookPullBack;
			mLookRise = Settings.mHeavenLookRise;
			mStageHeaven = CoreUObject::MakeObjectRef(Engine::AHeavenDirector::FindStageDirector(World));
			mFastFinish = false;

			if (const Engine::AHeavenDirector* Heaven{mStageHeaven.Get()}) {
				// 맵 위 천국: 배너만 잠깐 보여 주고 마지막 연출로 넘어간다
				mDelaySeconds = Heaven->GetClearHoldSeconds();
			}

			mPhase = EPhase::Showing;
			mPhaseSeconds = 0.0f;
			MACAW_LOG(LogHeavenTransition, Log, "[Heaven] Stage cleared; showing the map for {} s before heaven", mDelaySeconds);
			return;
		}

		mPhaseSeconds += RealSeconds;

		switch (mPhase) {
			case EPhase::Showing:
				if (mPhaseSeconds >= mDelaySeconds) {
					mPhaseSeconds = 0.0f;
					mLookTime = 0.0f;

					// 맵 위 천국: 목적지를 내려다보다 고개를 들어 하늘을 보는 연출. 카메라를 못 세우면 바로 천국을 드러내고 남은 게임을 끝낸다
					if (Engine::AHeavenDirector* Heaven{mStageHeaven.Get()}) {
						if (Heaven->ContinueStageFinale()) {
							mPhase = EPhase::Ascending;
						} else {
							Heaven->RevealScene();
							StartFastFinish();
							mPhase = EPhase::Finishing;
						}
					// 지옥을 내려다보다 하늘로 고개를 든다. 카메라를 못 세우면 바로 흰 화면
					} else if (mLookEnabled && StartLookCamera()) {
						mPhase = EPhase::Looking;
					} else {
						ShowFade();
						mPhase = EPhase::Fading;
					}
				}
				break;

			case EPhase::Looking:
				mLookTime += RealSeconds;
				UpdateLookCamera(mLookTime);

				if (mPhaseSeconds >= mLookDownSeconds + mLookUpSeconds) {
					ShowFade();
					mPhase = EPhase::Fading;
					mPhaseSeconds = 0.0f;
				}
				break;

			case EPhase::Ascending: {
				// 카메라는 천국 연출 액터가 옮긴다. 여기서는 배속과 넘길 때만 정한다
				const Engine::AHeavenDirector* Heaven{mStageHeaven.Get()};

				if (Heaven == nullptr || Heaven->IsFinaleLookingUp()) {
					StartFastFinish();
				}

				if (Heaven == nullptr || Heaven->IsFinaleDone()) {
					mPhase = EPhase::Finishing;
					mPhaseSeconds = 0.0f;
				}
				break;
			}

			case EPhase::Fading:
				// 흰 화면이 덮이는 동안에도 카메라는 계속 하늘로 솟는다
				if (mLookCamera.Get() != nullptr) {
					mLookTime += RealSeconds;
					UpdateLookCamera(mLookTime);
				}

				SetFadeAmount(mFadeSeconds > 0.0f ? mPhaseSeconds / mFadeSeconds : 1.0f);

				if (mPhaseSeconds >= mFadeSeconds) {
					SetFadeAmount(1.0f);
					StartFastFinish();
					mPhase = EPhase::Finishing;
					mPhaseSeconds = 0.0f;
					MACAW_LOG(LogHeavenTransition, Log, "[Heaven] Finishing the rest of the stage behind the white screen at {}x", mFinishScale);
				}
				break;

			case EPhase::Finishing:
				if (mStageHeaven.Get() != nullptr) {
					// 맵 위 천국: 하늘을 올려다본 채 남은 게임이 끝나기를 잠깐 기다린다
					if (IsFinished()) {
						EnterStageHeaven(false);
					} else if (mPhaseSeconds >= std::min(mFinishMaxSeconds, StageHeavenMaxWaitSeconds)) {
						EnterStageHeaven(true);
					}
				} else if (IsFinished()) {
					Leave(false);
				} else if (mPhaseSeconds >= mFinishMaxSeconds) {
					Leave(true);
				}
				break;

			default:
				break;
		}
	}

	bool UHeavenTransitionSubsystem::StartLookCamera() {
		Engine::UWorld* World{GetWorld()};
		Engine::APlayerCameraManager* CameraManager{World != nullptr ? World->GetPlayerCameraManager() : nullptr};

		if (CameraManager == nullptr || !CameraManager->HasCameraCache()) {
			return false;
		}

		Engine::ACameraActor* Camera{CoreUObject::Cast<Engine::ACameraActor>(World->SpawnActor(Engine::ACameraActor::StaticClass()))};
		Engine::UCameraComponent* CameraComponent{Camera != nullptr ? Camera->GetCameraComponent() : nullptr};

		if (CameraComponent == nullptr) {
			MACAW_LOG(LogHeavenTransition, Warning, "[Heaven] Could not spawn the look-up camera");
			return false;
		}

		// 지금 클리어 카메라와 같은 자리·방향·시야각에서 시작해 화면이 튀지 않는다
		CameraComponent->SetFieldOfView(CameraManager->GetFieldOfView());
		const FRotator Rotation{CameraManager->GetCameraRotation().Rotator()};
		mLookStart = CameraManager->GetCameraLocation();
		mLookStartPitch = Rotation.pitch;
		mLookYaw = Rotation.yaw;

		FTransform Transform{};
		Transform.mLocation = mLookStart;
		Transform.mRotation = FRotator{mLookStartPitch, mLookYaw, 0.0f}.Quaternion();
		Camera->SetActorTransform(Transform);

		if (!CameraManager->SetViewTarget(Camera)) {
			Camera->Destroy();
			return false;
		}

		World->SetActiveCamera(CameraComponent);
		mLookCamera = CoreUObject::MakeObjectRef(Camera);
		MACAW_LOG(LogHeavenTransition, Log, "[Heaven] Looking down at the stage, then up to the sky");
		return true;
	}

	void UHeavenTransitionSubsystem::UpdateLookCamera(float Time) {
		Engine::ACameraActor* Camera{mLookCamera.Get()};

		if (Camera == nullptr || Camera->IsPendingDestroy()) {
			return;
		}

		const FVector Forward{std::cos(mLookYaw * RadiansPerDegree), std::sin(mLookYaw * RadiansPerDegree), 0.0f};
		float Pitch{};
		FVector Position{};

		if (Time < mLookDownSeconds) {
			// 뒤로 물러나 조금 올라가며 맵을 내려다본다
			const float T{SmoothStep(Time / std::max(mLookDownSeconds, 0.01f))};
			Pitch = mLookStartPitch + (mLookDownPitch - mLookStartPitch) * T;
			Position = FVector{mLookStart.x - Forward.x * mLookPullBack * T, mLookStart.y - Forward.y * mLookPullBack * T, mLookStart.z + mLookPullBack * 0.5f * T};
		} else {
			// 고개를 들며 솟는다. 고개를 다 든 뒤(흰 화면 동안)에도 더 빠르게 계속 솟는다
			const float Up{(Time - mLookDownSeconds) / std::max(mLookUpSeconds, 0.01f)};
			const float T{SmoothStep(Up)};
			Pitch = mLookDownPitch + (mLookUpPitch - mLookDownPitch) * T;
			const FVector Base{mLookStart.x - Forward.x * mLookPullBack, mLookStart.y - Forward.y * mLookPullBack, mLookStart.z + mLookPullBack * 0.5f};
			const float Rise{Up <= 1.0f ? Up * Up : 1.0f + (Up - 1.0f) * 2.0f};
			Position = FVector{Base.x, Base.y, Base.z + mLookRise * Rise};
		}

		FTransform Transform{};
		Transform.mLocation = Position;
		Transform.mRotation = FRotator{Pitch, mLookYaw, 0.0f}.Quaternion();
		Camera->SetActorTransform(Transform);
	}

	bool UHeavenTransitionSubsystem::IsFinished() const {
		const Engine::UWorld* World{GetWorld()};
		const Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};

		if (Crowd == nullptr || !Crowd->IsRunning()) {
			return true;
		}

		// 걷는 사람도, 아직 생길 사람도 없으면 결과가 정해졌다
		if (Crowd->GetAgentCount() == 0 && Crowd->GetPendingSpawnCount() == 0) {
			return true;
		}

		// 제한 시간이 끝나면 용암이 맵을 다 덮었다
		const Engine::AStageTimer* Timer{Engine::AStageTimer::FindInWorld(World)};
		return Timer != nullptr && Timer->IsExpired();
	}

	void UHeavenTransitionSubsystem::StartFastFinish() {
		if (mFastFinish) {
			return;
		}

		mFastFinish = true;

		if (Engine::UCrowdSubsystem* Crowd{GetWorld()->GetSubsystem<Engine::UCrowdSubsystem>()}) {
			Crowd->SetSubstepLimit(mFinishMaxSubsteps);
		}

		MACAW_LOG(LogHeavenTransition, Log, "[Heaven] Finishing the rest of the stage at {}x", mFinishScale);
	}

	Uint32 UHeavenTransitionSubsystem::FinishCrowd(bool TimedOut) {
		Engine::UCrowdSubsystem* Crowd{GetWorld()->GetSubsystem<Engine::UCrowdSubsystem>()};
		Uint32 Rescued{};

		if (Crowd != nullptr) {
			Rescued = Crowd->GetArrivedCount();

			// 실제 시간 상한에 걸렸으면 아직 걷고 있는 사람과 생길 사람도 구출로 친다
			if (TimedOut) {
				Rescued += Crowd->GetAgentCount() + Crowd->GetPendingSpawnCount();
			}

			Crowd->SetSubstepLimit(1);
		}

		mFastFinish = false;
		MACAW_LOG(LogHeavenTransition, Log, "[Heaven] Rescued {} ({})", Rescued, TimedOut ? "real-time limit reached, counting the living" : "stage finished");
		return Rescued;
	}

	void UHeavenTransitionSubsystem::EnterStageHeaven(bool TimedOut) {
		Engine::UWorld* World{GetWorld()};
		const Uint32 StageRescued{FinishCrowd(TimedOut)};

		// 이 스테이지에서 한 명도 못 구했으면 천국 대신 실패다(구출 0명 실패). 하늘을 보는 카메라 위에 실패 화면이 뜬다
		// 디버그용 구출 인원(AHeavenDirector)을 정했으면 실패하지 않고 그 인원으로 로고를 만든다
		if (StageRescued == 0 && Engine::AHeavenDirector::GetDebugRescuedOverride(World) == 0) {
			if (Engine::UStageClearSubsystem* StageClear{World->GetSubsystem<Engine::UStageClearSubsystem>()}; StageClear != nullptr && StageClear->FailNoRescue()) {
				mPhase = EPhase::Heaven;
				return;
			}
		}

		// 앞 스테이지에서 구출한 사람은 이 스테이지 스포너에 더해져 함께 걸었으므로 이 스테이지 구출 수가 곧 전체다
		const Uint32 Rescued{StageRescued};

		if (Engine::UGameInstance* GameInstance{World->GetGameInstance()}) {
			if (Engine::UVipRecordSubsystem* Records{GameInstance->GetSubsystem<Engine::UVipRecordSubsystem>()}) {
				Records->CommitRun(World);
			}
		}

		// 걷던 군중과 솟던 사람을 치운다. 군중이 멈추면 천국 연출이 로고만 돌린다
		if (Engine::UCrowdSubsystem* Crowd{World->GetSubsystem<Engine::UCrowdSubsystem>()}) {
			Crowd->Stop();
		}

		if (Engine::AHeavenDirector* Heaven{mStageHeaven.Get()}) {
			Heaven->StartFromStage(Rescued);
		}

		mPhase = EPhase::Heaven;
	}

	void UHeavenTransitionSubsystem::Leave(bool TimedOut) {
		Engine::UWorld* World{GetWorld()};
		const Uint32 StageRescued{FinishCrowd(TimedOut)};

		// 이 스테이지에서 한 명도 못 구했으면 천국으로 넘어가지 않고 실패다(구출 0명 실패). 흰 덮개를 걷고 실패 화면을 띄운다
		// 디버그용 구출 인원(AHeavenDirector)을 정했으면 실패하지 않고 그 인원으로 로고를 만든다
		if (StageRescued == 0 && Engine::AHeavenDirector::GetDebugRescuedOverride(World) == 0) {
			if (Engine::UStageClearSubsystem* StageClear{World->GetSubsystem<Engine::UStageClearSubsystem>()}; StageClear != nullptr && StageClear->FailNoRescue()) {
				SetFadeAmount(0.0f);
				mPhase = EPhase::Heaven;
				return;
			}
		}

		// 앞 스테이지에서 구출한 사람은 이 스테이지 스포너에 더해져 함께 걸었으므로 이 스테이지 구출 수가 곧 전체다
		const Uint32 Rescued{StageRescued};

		Engine::UGameInstance* GameInstance{World->GetGameInstance()};

		if (GameInstance != nullptr) {
			GameInstance->SetSessionValue(RescuedSessionKey, std::to_string(Rescued));

			if (Engine::UVipRecordSubsystem* Records{GameInstance->GetSubsystem<Engine::UVipRecordSubsystem>()}) {
				Records->CommitRun(World);
			}
		}

		const Engine::UWorldSettings* WorldSettings{World->GetWorldSettings()};
		Engine::FLevelTransitionRequest Request{};
		Request.mMode = WorldSettings->GetDefaultTransitionMode();
		Request.mTargetScenePath = WorldSettings->GetDefaultTargetMap();

		// 화면은 이미 흰빛으로 덮여 있으므로 닦아내기 전환 없이 바로 넘어간다. 천국 맵이 흰빛을 걷어 낸다
		if (!World->RequestLevelTransitionWithConfig(Request)) {
			MACAW_LOG(LogHeavenTransition, Warning, "[Heaven] Transition to '{}' was rejected", Request.mTargetScenePath);
		}

		mPhase = EPhase::Leaving;
	}

	void UHeavenTransitionSubsystem::ShowFade() {
		Engine::UWorld* World{GetWorld()};
		Engine::AHUD* Hud{World != nullptr ? World->GetHUD() : nullptr};

		if (Hud == nullptr) {
			MACAW_LOG(LogHeavenTransition, Warning, "[Heaven] No HUD; going to heaven without the white fade");
			return;
		}

		std::unique_ptr<Engine::UHeavenFadeWidget> Widget{CoreUObject::NewObject<Engine::UHeavenFadeWidget>()};

		if (Widget == nullptr) {
			return;
		}

		Engine::UHeavenFadeWidget* RawWidget{Widget.get()};

		if (!Hud->AddWidget(std::move(Widget), FadeZOrder)) {
			return;
		}

		mFade = CoreUObject::MakeObjectRef(RawWidget);
	}

	void UHeavenTransitionSubsystem::SetFadeAmount(float Amount) {
		if (Engine::UHeavenFadeWidget* Fade{mFade.Get()}) {
			Fade->SetAmount(Amount);
		}
	}

}
