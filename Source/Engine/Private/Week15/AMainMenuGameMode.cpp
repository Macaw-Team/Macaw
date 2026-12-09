#include "Engine/Week15/AMainMenuGameMode.h"

#include "Engine/APlayerController.h"
#include "Engine/EPlayerInputMode.h"

namespace Engine {
	AMainMenuGameMode::AMainMenuGameMode() {
		// 메뉴 화면에는 조작할 폰이 없고 씬의 활성 카메라로 배경을 보여준다
		SetDefaultPawnClassName("");
		SetPlayerControllerClassName("APlayerController");
		SetHUDClassName("AMainMenuHUD");
		SetRespectGameInstancePawnSelection(false);
	}

	AMainMenuGameMode::~AMainMenuGameMode() = default;

	void AMainMenuGameMode::InitGame(const Core::FString& IncomingPlayerStartTag) {
		Engine::AGameMode::InitGame(IncomingPlayerStartTag);

		if (Engine::APlayerController* Controller{EnsurePlayerController()}) {
			Controller->SetInputMode(Engine::EPlayerInputMode::UIOnly);
			Controller->SetShowMouseCursor(true);
		}
	}
}
