#include "Engine/Week15/MenuButtonSounds.h"

#include "Engine/AHUD.h"
#include "Engine/Audio/UAudioSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/UI/UButton.h"
#include "Engine/UI/USlider.h"
#include "Engine/UI/UUserWidget.h"
#include "Engine/UWorld.h"

namespace Engine {
	namespace {
		// 버튼 효과음 경로(Content 기준)
		constexpr const char* ClickSoundPath{"Audio/Kenney/InterfaceSounds/select_005.ogg"};
		constexpr const char* HoverSoundPath{"Audio/Kenney/InterfaceSounds/bong_001.ogg"};

		void PlayOwnerSound(const Engine::UUserWidget& Owner, const char* Path) {
			const Engine::AHUD* Hud{Owner.GetOwningHUD()};
			PlayWeek15Sound(Hud != nullptr ? Hud->GetWorld() : nullptr, Path);
		}
	}

	void PlayWeek15Sound(const Engine::UWorld* World, const char* Path, float Volume) {
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		Engine::UAudioSubsystem* Audio{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UAudioSubsystem>() : nullptr};

		if (Audio != nullptr && Path != nullptr) {
			Audio->PlaySound2D(Path, Volume);
		}
	}

	void BindMenuButtonSounds(Engine::UButton& Button, const Engine::UUserWidget& Owner) {
		// 버튼은 Owner의 위젯 트리가 소유하므로 구독이 Owner보다 오래 남지 않는다
		const Engine::UUserWidget* OwnerPointer{&Owner};
		Button.GetOnHovered().Add([OwnerPointer]() {
			PlayOwnerSound(*OwnerPointer, HoverSoundPath);
		});
		Button.GetOnClicked().Add([OwnerPointer]() {
			PlayOwnerSound(*OwnerPointer, ClickSoundPath);
		});
	}

	void BindMenuSliderSounds(Engine::USlider& Slider, const Engine::UUserWidget& Owner) {
		// 슬라이더는 Owner의 위젯 트리가 소유하므로 구독이 Owner보다 오래 남지 않는다
		const Engine::UUserWidget* OwnerPointer{&Owner};
		Slider.GetOnHovered().Add([OwnerPointer]() {
			PlayOwnerSound(*OwnerPointer, HoverSoundPath);
		});
		Slider.GetOnDragEnded().Add([OwnerPointer]() {
			PlayOwnerSound(*OwnerPointer, ClickSoundPath);
		});
	}
}
