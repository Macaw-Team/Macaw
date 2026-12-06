#include "Engine/Week15/UHeavenTransitionSubsystem.h"

#include "Core/Log/Log.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/AHUD.h"
#include "Engine/Crowd/FCrowdSettings.h"
#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Engine/FWorldContext.h"
#include "Engine/UGameInstance.h"
#include "Engine/UWorld.h"
#include "Engine/UWorldSettings.h"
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
	}

	UHeavenTransitionSubsystem::UHeavenTransitionSubsystem() = default;

	UHeavenTransitionSubsystem::~UHeavenTransitionSubsystem() = default;

	void UHeavenTransitionSubsystem::Deinitialize() {
		mPhase = EPhase::Idle;
		mFade = {};

		Engine::UWorldSubsystem::Deinitialize();
	}

	bool UHeavenTransitionSubsystem::IsHeavenStage(const Engine::UWorld* World) {
		const Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};
		const Engine::UWorldSettings* WorldSettings{World != nullptr ? World->GetWorldSettings() : nullptr};

		return Crowd != nullptr && Crowd->GetSettings().mHeavenTransitionEnabled && WorldSettings != nullptr && !WorldSettings->GetDefaultTargetMap().empty();
	}

	bool UHeavenTransitionSubsystem::IsActive() const {
		return mPhase != EPhase::Idle;
	}

	bool UHeavenTransitionSubsystem::GetTimeScaleOverride(float& OutScale) const {
		switch (mPhase) {
			case EPhase::Showing:
			case EPhase::Fading:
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

		if (World == nullptr || mPhase == EPhase::Leaving) {
			return;
		}

		// 월드 시간 배율을 빼서 실제 시간으로 잰다
		const Engine::UFastForwardSubsystem* FastForward{World->GetSubsystem<Engine::UFastForwardSubsystem>()};
		const float Scale{FastForward != nullptr ? std::max(FastForward->GetScale(), 0.0001f) : 1.0f};
		const float RealSeconds{std::isfinite(DeltaTime) ? std::max(DeltaTime, 0.0f) / Scale : 0.0f};

		if (mPhase == EPhase::Idle) {
			const Engine::UStageClearSubsystem* StageClear{World->GetSubsystem<Engine::UStageClearSubsystem>()};

			if (StageClear == nullptr || !StageClear->IsStageClearActive() || !IsHeavenStage(World)) {
				return;
			}

			// 값은 시작할 때 한 번 읽는다. 군중 설정은 스포너(맵)마다 다르다
			const Engine::FCrowdSettings& Settings{World->GetSubsystem<Engine::UCrowdSubsystem>()->GetSettings()};
			mDelaySeconds = std::max(Settings.mHeavenDelaySeconds, 0.0f);
			mFadeSeconds = std::max(Settings.mHeavenFadeSeconds, 0.0f);
			mFinishScale = std::clamp(Settings.mHeavenFinishTimeScale, 1.0f, 200.0f);
			mFinishMaxSeconds = std::max(Settings.mHeavenFinishMaxSeconds, 0.0f);
			mFinishMaxSubsteps = std::max(Settings.mHeavenFinishMaxSubsteps, 1u);

			mPhase = EPhase::Showing;
			mPhaseSeconds = 0.0f;
			MACAW_LOG(LogHeavenTransition, Log, "[Heaven] Stage cleared; showing the map for {} s before heaven", mDelaySeconds);
			return;
		}

		mPhaseSeconds += RealSeconds;

		switch (mPhase) {
			case EPhase::Showing:
				if (mPhaseSeconds >= mDelaySeconds) {
					ShowFade();
					mPhase = EPhase::Fading;
					mPhaseSeconds = 0.0f;
				}
				break;

			case EPhase::Fading:
				SetFadeAmount(mFadeSeconds > 0.0f ? mPhaseSeconds / mFadeSeconds : 1.0f);

				if (mPhaseSeconds >= mFadeSeconds) {
					SetFadeAmount(1.0f);

					if (Engine::UCrowdSubsystem* Crowd{World->GetSubsystem<Engine::UCrowdSubsystem>()}) {
						Crowd->SetSubstepLimit(mFinishMaxSubsteps);
					}

					mPhase = EPhase::Finishing;
					mPhaseSeconds = 0.0f;
					MACAW_LOG(LogHeavenTransition, Log, "[Heaven] Finishing the rest of the stage behind the white screen at {}x", mFinishScale);
				}
				break;

			case EPhase::Finishing:
				if (IsFinished()) {
					Leave(false);
				} else if (mPhaseSeconds >= mFinishMaxSeconds) {
					Leave(true);
				}
				break;

			default:
				break;
		}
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

	void UHeavenTransitionSubsystem::Leave(bool TimedOut) {
		Engine::UWorld* World{GetWorld()};
		Engine::UCrowdSubsystem* Crowd{World->GetSubsystem<Engine::UCrowdSubsystem>()};
		Uint32 Rescued{};

		if (Crowd != nullptr) {
			Rescued = Crowd->GetArrivedCount();

			// 실제 시간 상한에 걸렸으면 아직 걷고 있는 사람과 생길 사람도 구출로 친다
			if (TimedOut) {
				Rescued += Crowd->GetAgentCount() + Crowd->GetPendingSpawnCount();
			}

			Crowd->SetSubstepLimit(1);
		}

		MACAW_LOG(LogHeavenTransition, Log, "[Heaven] Rescued {} ({}); leaving for heaven", Rescued, TimedOut ? "real-time limit reached, counting the living" : "stage finished");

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
