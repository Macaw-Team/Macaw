#include "Engine/GameLogic/EscapeCharacterSettingsAssets.h"
#include "Asset/FAssetManager.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/GameLogic/UEscapeCharacterSettings.h"

namespace Engine {

	bool RegisterEscapeCharacterSettingsAssetTypes(Asset::FAssetManager& Assets) {
		Asset::FAssetTypeHandler Handler{};

		Handler.mClass = Engine::UEscapeCharacterSettings::StaticClass();
		Handler.mDefaultName = "EscapeSettings";

		return Assets.RegisterAssetType(Asset::EAssetType::EscapeSettings, std::move(Handler));
	}

	Engine::UEscapeCharacterSettings* LoadEscapeCharacterSettings(Asset::FAssetManager& Assets, const std::filesystem::path& Path, Core::FString& Error) {
		return CoreUObject::Cast<Engine::UEscapeCharacterSettings>(Assets.LoadRegisteredAsset(Path, Asset::EAssetType::EscapeSettings, Error));
	}

	Engine::UEscapeCharacterSettings* CreateEscapeCharacterSettings(Asset::FAssetManager& Assets, const std::filesystem::path& Directory, const Core::FString& Name, std::filesystem::path& Path, Core::FString& Error) {
		return CoreUObject::Cast<Engine::UEscapeCharacterSettings>(Assets.CreateRegisteredAsset(Directory, Name, Asset::EAssetType::EscapeSettings, Path, Error));
	}

}
