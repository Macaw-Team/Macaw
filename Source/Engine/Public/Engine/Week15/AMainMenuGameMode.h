#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/AGameMode.h"

#include "AMainMenuGameMode.generated.h"

namespace Engine {
	// Week15 시작 화면용 게임 모드로 폰 없이 메뉴 HUD와 UI 입력만 구성
	UCLASS()
	class AMainMenuGameMode : public Engine::AGameMode {
		GENERATED_BODY()

	public:
		AMainMenuGameMode();
		~AMainMenuGameMode() override;

	public:
		void InitGame(const Core::FString& IncomingPlayerStartTag) override;
	};
}
