#include "Engine/Week15/AMainMenuHUD.h"

#include "Engine/Week15/UMainMenuWidget.h"

namespace Engine {
	AMainMenuHUD::AMainMenuHUD() = default;

	AMainMenuHUD::~AMainMenuHUD() = default;

	void AMainMenuHUD::BeginPlay() {
		Engine::AGameHUD::BeginPlay();

		CreateAndAddWidget<Engine::UMainMenuWidget>();
	}
}
