#include "Engine/Week15/UFastForwardSubsystem.h"

#include "Core/Input.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/APlayerController.h"
#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Engine/Subsystem/UScreenTransitionSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/UWorld.h"
#include "Engine/UWorldSettings.h"
#include "Engine/Week15/AGameplayHUD.h"
#include "Engine/Week15/AMainMenuGameMode.h"
#include "Engine/Week15/AStageTimer.h"
#include "Engine/Week15/UHeavenTransitionSubsystem.h"
#include "Engine/Week15/UStageClearSubsystem.h"

#include <cmath>

namespace Engine {

	namespace {
		// Shift를 누르는 동안의 배속 배율
		constexpr float ShiftScale{2.0f};
	}

	UFastForwardSubsystem::UFastForwardSubsystem() = default;

	UFastForwardSubsystem::~UFastForwardSubsystem() = default;

	void UFastForwardSubsystem::Deinitialize() {
		SetScale(1.0f);

		Engine::UWorldSubsystem::Deinitialize();
	}

	void UFastForwardSubsystem::Tick(float DeltaTime) {
		Engine::UWorldSubsystem::Tick(DeltaTime);

		SetScale(ChooseScale());
		AdvanceLavaBeyondCap(DeltaTime);
	}

	void UFastForwardSubsystem::AdvanceLavaBeyondCap(float DeltaTime) {
		// 월드 배속은 UWorldSettings에서 20배로 묶인다. 용암 대기 마지막 배속(LavaRushLateScale)은 그보다 크므로
		// 모자란 만큼은 스테이지 타이머만 앞당겨 용암을 채운다(군중·물리는 20배 그대로라 한 프레임에 크게 튀지 않는다)
		if (mScale != LavaRushLateScale || !std::isfinite(DeltaTime) || DeltaTime <= 0.0f) {
			return;
		}

		Engine::UWorld* World{GetWorld()};
		const Engine::UWorldSettings* WorldSettings{World != nullptr ? World->GetWorldSettings() : nullptr};

		if (WorldSettings == nullptr || WorldSettings->GetTimeDilation() <= 0.0f) {
			return;
		}

		const float Applied{WorldSettings->GetTimeDilation()};
		const float Wanted{mBaseTimeDilation * mScale};

		if (Wanted <= Applied) {
			return;
		}

		if (Engine::AStageTimer* Timer{Engine::AStageTimer::FindInWorld(World)}) {
			// DeltaTime은 이미 Applied배 된 게임 시간이다. 실제 시간으로 되돌려 Wanted배와의 차이만 더한다
			Timer->AdvanceSeconds(DeltaTime / Applied * (Wanted - Applied));
		}
	}

	bool UFastForwardSubsystem::IsFastForwarding() const {
		return mScale > 1.0f;
	}

	float UFastForwardSubsystem::GetScale() const {
		return mScale;
	}

	bool UFastForwardSubsystem::IsShiftDown() const {
		const Engine::UWorld* World{GetWorld()};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

		return Input != nullptr && (Input->IsDown(Core::EKey::Shift, Core::EInputRoute::Game) || Input->IsDown(Core::EKey::LeftShift, Core::EInputRoute::Game) || Input->IsDown(Core::EKey::RightShift, Core::EInputRoute::Game));
	}

	float UFastForwardSubsystem::ChooseScale() const {
		const Engine::UWorld* World{GetWorld()};

		if (World == nullptr || World->GetPlayState() != Engine::EWorldPlayState::Playing) {
			return 1.0f;
		}

		// 메인 메뉴는 스테이지가 아니다
		if (CoreUObject::Cast<Engine::AMainMenuGameMode>(World->GetAuthGameMode()) != nullptr) {
			return 1.0f;
		}

		const Engine::UGameInstance* GameInstance{World->GetGameInstance()};
		const Engine::UScreenTransitionSubsystem* ScreenTransition{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UScreenTransitionSubsystem>() : nullptr};

		if (ScreenTransition != nullptr && ScreenTransition->IsTransitioning()) {
			return 1.0f;
		}

		// 마지막 스테이지의 천국 전환 중에는 그쪽이 배율을 정한다(보여 주는 동안 1배, 흰 화면 뒤에서 남은 게임을 끝낼 때 큰 배속)
		if (const Engine::UHeavenTransitionSubsystem* Heaven{World->GetSubsystem<Engine::UHeavenTransitionSubsystem>()}) {
			float HeavenScale{1.0f};

			if (Heaven->GetTimeScaleOverride(HeavenScale)) {
				return HeavenScale;
			}
		}

		const Engine::UStageClearSubsystem* StageClear{World->GetSubsystem<Engine::UStageClearSubsystem>()};

		if (StageClear != nullptr && StageClear->IsStageClearActive()) {
			if (!StageClear->IsAwaitingLava()) {
				return 1.0f;
			}

			// 오래 기다려도 안 끝나면(끼인 사람, 같은 길을 계속 도는 사람) 용암을 빨리 채운다
			if (StageClear->GetAwaitingLavaSeconds() >= LavaRushLateDelaySeconds) {
				return LavaRushLateScale;
			}

			const Engine::UCrowdSubsystem* Crowd{World->GetSubsystem<Engine::UCrowdSubsystem>()};

			return Crowd != nullptr && Crowd->GetAgentCount() == 0 ? LavaRushEmptyScale : LavaRushScale;
		}

		// 컷씬 중에는 배속하지 않는다
		const Engine::APlayerController* Controller{World->GetFirstPlayerController()};
		const auto* Hud{Controller != nullptr ? CoreUObject::Cast<Engine::AGameplayHUD>(Controller->GetHUD()) : nullptr};

		if (Hud != nullptr && Hud->IsCutsceneMode()) {
			return 1.0f;
		}

		return IsShiftDown() ? ShiftScale : 1.0f;
	}

	void UFastForwardSubsystem::SetScale(float Scale) {
		if (Scale == mScale) {
			return;
		}

		Engine::UWorld* World{GetWorld()};
		Engine::UWorldSettings* WorldSettings{World != nullptr ? World->GetWorldSettings() : nullptr};

		if (WorldSettings == nullptr) {
			mScale = 1.0f;
			return;
		}

		if (mScale == 1.0f) {
			mBaseTimeDilation = WorldSettings->GetTimeDilation();
		}

		WorldSettings->SetTimeDilation(mBaseTimeDilation * Scale);
		mScale = Scale;
	}

}
