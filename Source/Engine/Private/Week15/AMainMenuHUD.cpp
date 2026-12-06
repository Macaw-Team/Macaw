#include "Engine/Week15/AMainMenuHUD.h"

#include "Engine/Audio/UAudioSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/MenuButtonSounds.h"
#include "Engine/Week15/UMainMenuWidget.h"

namespace Engine {
	AMainMenuHUD::AMainMenuHUD() = default;

	AMainMenuHUD::~AMainMenuHUD() = default;

	void AMainMenuHUD::BeginPlay() {
		Engine::AGameHUD::BeginPlay();

		CreateAndAddWidget<Engine::UMainMenuWidget>();

		// 시작 화면 음악. 스테이지 음악이 나오고 있었으면 바꾼다
		constexpr float MenuMusicVolume{0.4f};
		const Engine::UWorld* World{GetWorld()};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};

		if (Engine::UAudioSubsystem* Audio{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UAudioSubsystem>() : nullptr}) {
			Audio->PlayMusic(Engine::Week15Sound::MenuMusic, MenuMusicVolume);
		}
	}
}
