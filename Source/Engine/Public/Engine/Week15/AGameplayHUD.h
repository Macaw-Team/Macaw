#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/AGameHUD.h"

#include "AGameplayHUD.generated.h"

namespace Engine {
	// Week15 게임 플레이 중 화면 아래 조작법 띠 등 인게임 위젯을 띄우는 HUD
	UCLASS()
	class AGameplayHUD : public Engine::AGameHUD {
		GENERATED_BODY()

	public:
		AGameplayHUD();
		~AGameplayHUD() override;

	public:
		void BeginPlay() override;
	};
}
