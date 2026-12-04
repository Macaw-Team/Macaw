#include "Engine/Week15/AGameplayHUD.h"

#include "Core/Input.h"
#include "Engine/FWorldContext.h"
#include "Engine/Subsystem/UScreenTransitionSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/UControlsBarWidget.h"
#include "Engine/Week15/UPauseMenuWidget.h"

namespace Engine {
	namespace {
		// 일시정지 메뉴를 조작법 띠보다 위, 레벨 선택·스테이지 클리어 오버레이(1000)보다 아래에 둔다
		constexpr Int32 PauseMenuZOrder{900};
	}

	AGameplayHUD::AGameplayHUD() {
		// 일시정지 중에도 HUD와 위젯이 돌아야 일시정지 메뉴를 다룰 수 있다
		GetPrimaryActorTick().SetTickEvenWhenPaused(true);
	}

	AGameplayHUD::~AGameplayHUD() = default;

	void AGameplayHUD::BeginPlay() {
		Engine::AGameHUD::BeginPlay();

		CreateAndAddWidget<Engine::UControlsBarWidget>();

		// 처음에는 숨겨 두고 Esc로 띄운다
		if (Engine::UPauseMenuWidget* PauseMenu{CreateAndAddWidget<Engine::UPauseMenuWidget>(PauseMenuZOrder)}) {
			mPauseMenu = CoreUObject::MakeObjectRef(PauseMenu);
		}
	}

	void AGameplayHUD::Tick(float DeltaTime) {
		Engine::AGameHUD::Tick(DeltaTime);

		HandlePauseInput();
	}

	void AGameplayHUD::HandlePauseInput() {
		Engine::UPauseMenuWidget* PauseMenu{mPauseMenu.Get()};
		Engine::UWorld* World{GetWorld()};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

		// Shift를 함께 눌러도 Escape 눌림으로 잡힌다. 에디터 PIE는 Shift+Esc로 정지하지 않으므로 그걸로 시험한다
		if (PauseMenu == nullptr || PauseMenu->IsOpen() || Input == nullptr || !Input->WasPressed(Core::EKey::Escape, Core::EInputRoute::Game)) {
			return;
		}

		// 화면 전환 중에는 띄우지 않는다
		const Engine::UGameInstance* GameInstance{World->GetGameInstance()};
		const Engine::UScreenTransitionSubsystem* ScreenTransition{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UScreenTransitionSubsystem>() : nullptr};

		if (ScreenTransition != nullptr && ScreenTransition->IsTransitioning()) {
			return;
		}

		PauseMenu->Open();
	}
}
