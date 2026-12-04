#include "Engine/Week15/AGameplayHUD.h"

#include "Engine/Week15/UControlsBarWidget.h"

namespace Engine {
	AGameplayHUD::AGameplayHUD() = default;

	AGameplayHUD::~AGameplayHUD() = default;

	void AGameplayHUD::BeginPlay() {
		Engine::AGameHUD::BeginPlay();

		CreateAndAddWidget<Engine::UControlsBarWidget>();
	}
}
