#pragma once

#include "Core/Types.h"

#include <filesystem>

namespace Asset {
	class FAssetManager;
}

namespace Engine {

	class UEscapeCharacterSettings;

	// Escape 캐릭터 설정 에셋 종류를 에셋 관리자에 등록
	bool RegisterEscapeCharacterSettingsAssetTypes(Asset::FAssetManager& Assets);

	// 설정 에셋을 로드해 캐시된 비소유 포인터 반환
	Engine::UEscapeCharacterSettings* LoadEscapeCharacterSettings(Asset::FAssetManager& Assets, const std::filesystem::path& Path, Core::FString& Error);

	// 기본값으로 채운 새 설정 에셋 생성
	Engine::UEscapeCharacterSettings* CreateEscapeCharacterSettings(Asset::FAssetManager& Assets, const std::filesystem::path& Directory, const Core::FString& Name, std::filesystem::path& Path, Core::FString& Error);

}
