#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/AGameHUD.h"

#include "AMainMenuHUD.generated.h"

namespace Engine {
	// Week15 시작 화면 위젯을 띄우는 HUD
	UCLASS()
	class AMainMenuHUD : public Engine::AGameHUD {
		GENERATED_BODY()

	public:
		AMainMenuHUD();
		~AMainMenuHUD() override;

	public:
		void BeginPlay() override;
	};
}
