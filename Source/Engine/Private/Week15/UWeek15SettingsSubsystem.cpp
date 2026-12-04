#include "Engine/Week15/UWeek15SettingsSubsystem.h"

#include "Engine/Audio/UAudioSubsystem.h"
#include "Engine/Subsystem/UUserSettingsSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/UI/UUISettingsSubsystem.h"

namespace Engine {

	namespace {
		// 설정 파일의 항목 이름
		constexpr const char* MasterVolumeKey{"MasterVolume"};
		constexpr const char* MutedKey{"Muted"};
		constexpr const char* UIScaleKey{"UIScale"};
	}

	UWeek15SettingsSubsystem::UWeek15SettingsSubsystem() = default;

	UWeek15SettingsSubsystem::~UWeek15SettingsSubsystem() = default;

	void UWeek15SettingsSubsystem::Initialize() {
		Engine::UGameInstanceSubsystem::Initialize();

		// 서브시스템 인스턴스는 모두 만들어진 상태다. 오디오가 아직 초기화 전이어도 값은 보관했다가 반영한다
		ApplySavedSettings();
	}

	bool UWeek15SettingsSubsystem::SaveSettings() {
		const Engine::UGameInstance* GameInstance{GetGameInstance()};
		Engine::UUserSettingsSubsystem* Settings{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UUserSettingsSubsystem>() : nullptr};

		if (Settings == nullptr) {
			return false;
		}

		if (const Engine::UAudioSubsystem* Audio{GameInstance->GetSubsystem<Engine::UAudioSubsystem>()}) {
			Settings->SetFloat(MasterVolumeKey, Audio->GetMasterVolume());
			Settings->SetBool(MutedKey, Audio->IsMuted());
		}

		if (const Engine::UUISettingsSubsystem* UISettings{GameInstance->GetSubsystem<Engine::UUISettingsSubsystem>()}) {
			Settings->SetFloat(UIScaleKey, UISettings->GetUserUIScale());
		}

		return Settings->Save();
	}

	void UWeek15SettingsSubsystem::ApplySavedSettings() {
		const Engine::UGameInstance* GameInstance{GetGameInstance()};
		Engine::UUserSettingsSubsystem* Settings{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UUserSettingsSubsystem>() : nullptr};

		if (Settings == nullptr) {
			return;
		}

		if (Engine::UAudioSubsystem* Audio{GameInstance->GetSubsystem<Engine::UAudioSubsystem>()}) {
			float Volume{};
			bool Muted{};

			if (Settings->TryGetFloat(MasterVolumeKey, Volume)) {
				Audio->SetMasterVolume(Volume);
			}

			if (Settings->TryGetBool(MutedKey, Muted)) {
				Audio->SetMuted(Muted);
			}
		}

		if (Engine::UUISettingsSubsystem* UISettings{GameInstance->GetSubsystem<Engine::UUISettingsSubsystem>()}) {
			float Scale{};

			if (Settings->TryGetFloat(UIScaleKey, Scale)) {
				UISettings->SetUserUIScale(Scale);
			}
		}
	}

}
