#include "Engine/Week15/UFastForwardSubsystem.h"

#include "Core/Input.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/APlayerController.h"
#include "Engine/Subsystem/UScreenTransitionSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/UWorld.h"
#include "Engine/UWorldSettings.h"
#include "Engine/Week15/AGameplayHUD.h"
#include "Engine/Week15/AMainMenuGameMode.h"
#include "Engine/Week15/UStageClearSubsystem.h"

namespace Engine {

	namespace {
		// 배속 배율
		constexpr float FastForwardScale{2.0f};
	}

	UFastForwardSubsystem::UFastForwardSubsystem() = default;

	UFastForwardSubsystem::~UFastForwardSubsystem() = default;

	void UFastForwardSubsystem::Deinitialize() {
		SetFastForwarding(false);

		Engine::UWorldSubsystem::Deinitialize();
	}

	void UFastForwardSubsystem::Tick(float DeltaTime) {
		Engine::UWorldSubsystem::Tick(DeltaTime);

		SetFastForwarding(IsShiftDown() && !IsBlocked());
	}

	bool UFastForwardSubsystem::IsFastForwarding() const {
		return mFastForwarding;
	}

	bool UFastForwardSubsystem::IsShiftDown() const {
		const Engine::UWorld* World{GetWorld()};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

		return Input != nullptr && (Input->IsDown(Core::EKey::Shift, Core::EInputRoute::Game) || Input->IsDown(Core::EKey::LeftShift, Core::EInputRoute::Game) || Input->IsDown(Core::EKey::RightShift, Core::EInputRoute::Game));
	}

	bool UFastForwardSubsystem::IsBlocked() const {
		const Engine::UWorld* World{GetWorld()};

		if (World == nullptr || World->GetPlayState() != Engine::EWorldPlayState::Playing) {
			return true;
		}

		// 메인 메뉴는 스테이지가 아니다
		if (CoreUObject::Cast<Engine::AMainMenuGameMode>(World->GetAuthGameMode()) != nullptr) {
			return true;
		}

		// 컷씬 중에는 배속하지 않는다
		const Engine::APlayerController* Controller{World->GetFirstPlayerController()};
		const auto* Hud{Controller != nullptr ? CoreUObject::Cast<Engine::AGameplayHUD>(Controller->GetHUD()) : nullptr};

		if (Hud != nullptr && Hud->IsCutsceneMode()) {
			return true;
		}

		const Engine::UStageClearSubsystem* StageClear{World->GetSubsystem<Engine::UStageClearSubsystem>()};

		if (StageClear != nullptr && StageClear->IsStageClearActive()) {
			return true;
		}

		const Engine::UGameInstance* GameInstance{World->GetGameInstance()};
		const Engine::UScreenTransitionSubsystem* ScreenTransition{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UScreenTransitionSubsystem>() : nullptr};

		return ScreenTransition != nullptr && ScreenTransition->IsTransitioning();
	}

	void UFastForwardSubsystem::SetFastForwarding(bool FastForwarding) {
		if (FastForwarding == mFastForwarding) {
			return;
		}

		Engine::UWorld* World{GetWorld()};
		Engine::UWorldSettings* WorldSettings{World != nullptr ? World->GetWorldSettings() : nullptr};

		if (WorldSettings == nullptr) {
			mFastForwarding = false;
			return;
		}

		if (FastForwarding) {
			mBaseTimeDilation = WorldSettings->GetTimeDilation();
			WorldSettings->SetTimeDilation(mBaseTimeDilation * FastForwardScale);
		} else {
			WorldSettings->SetTimeDilation(mBaseTimeDilation);
		}

		mFastForwarding = FastForwarding;
	}

}
