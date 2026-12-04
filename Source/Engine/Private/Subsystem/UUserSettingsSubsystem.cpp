#include "Engine/Subsystem/UUserSettingsSubsystem.h"

#include "Asset/FAssetManager.h"
#include "Core/Log/Log.h"
#include "Engine/UGameInstance.h"
#include "Engine/UWorld.h"
#include "Serialization/JsonArchive.h"

#include <rapidjson/document.h>

#include <cmath>
#include <fstream>
#include <iterator>
#include <system_error>

namespace Engine {

	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogUserSettings, Log, All);
	}

	UUserSettingsSubsystem::UUserSettingsSubsystem() = default;

	UUserSettingsSubsystem::~UUserSettingsSubsystem() = default;

	bool UUserSettingsSubsystem::TryGetBool(const Core::FString& Key, bool& OutValue) {
		EnsureLoaded();

		const auto Found{mValues.find(Key)};

		if (Found == mValues.end() || !std::holds_alternative<bool>(Found->second)) {
			return false;
		}

		OutValue = std::get<bool>(Found->second);

		return true;
	}

	bool UUserSettingsSubsystem::TryGetFloat(const Core::FString& Key, float& OutValue) {
		EnsureLoaded();

		const auto Found{mValues.find(Key)};

		if (Found == mValues.end() || !std::holds_alternative<float>(Found->second)) {
			return false;
		}

		OutValue = std::get<float>(Found->second);

		return true;
	}

	void UUserSettingsSubsystem::SetBool(const Core::FString& Key, bool Value) {
		// 먼저 불러와야 나중에 읽은 파일 값이 방금 정한 값을 덮지 않는다
		EnsureLoaded();
		mValues[Key] = Value;
	}

	void UUserSettingsSubsystem::SetFloat(const Core::FString& Key, float Value) {
		if (!std::isfinite(Value)) {
			return;
		}

		EnsureLoaded();
		mValues[Key] = Value;
	}

	bool UUserSettingsSubsystem::Save() {
		if (!EnsureLoaded()) {
			MACAW_LOG(LogUserSettings, Warning, "[UserSettings] No project folder: settings are not saved");
			return false;
		}

		Serialization::FJsonArchive Archive{Core::EArchiveMode::Saving};

		for (const auto& [Key, Value] : mValues) {
			std::visit([&Archive, &Key](auto Stored) {
				Archive.Serialize(Key, Stored);
			}, Value);
		}

		const std::filesystem::path Path{GetFilePath()};

		if (!Archive.Save(Path)) {
			MACAW_LOG(LogUserSettings, Warning, "[UserSettings] Cannot write the settings file");
			return false;
		}

		return true;
	}

	std::filesystem::path UUserSettingsSubsystem::GetFilePath() const {
		const Engine::UGameInstance* GameInstance{GetGameInstance()};
		const Engine::UWorld* World{GameInstance != nullptr ? GameInstance->GetWorld() : nullptr};
		const Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};

		if (Assets == nullptr) {
			return {};
		}

		return Assets->GetContentRoot().parent_path() / "Saved/UserSettings.json";
	}

	bool UUserSettingsSubsystem::EnsureLoaded() {
		if (mLoaded) {
			return true;
		}

		const std::filesystem::path Path{GetFilePath()};

		if (Path.empty()) {
			return false;
		}

		mLoaded = true;

		std::error_code Code{};

		// 파일이 없는 것은 처음 실행하는 정상 상태다
		if (!std::filesystem::is_regular_file(Path, Code)) {
			return true;
		}

		std::ifstream Input{Path, std::ios::binary};
		const Core::FString Text{std::istreambuf_iterator<char>{Input}, std::istreambuf_iterator<char>{}};

		rapidjson::Document Document{};
		Document.Parse(Text.data(), Text.size());

		if (Document.HasParseError() || !Document.IsObject()) {
			MACAW_LOG(LogUserSettings, Warning, "[UserSettings] The settings file is not valid JSON: defaults are used");
			return true;
		}

		for (auto Member{Document.MemberBegin()}; Member != Document.MemberEnd(); ++Member) {
			const Core::FString Key{Member->name.GetString(), Member->name.GetStringLength()};

			if (Member->value.IsBool()) {
				mValues[Key] = Member->value.GetBool();
			} else if (Member->value.IsNumber() && std::isfinite(Member->value.GetFloat())) {
				mValues[Key] = Member->value.GetFloat();
			}
		}

		return true;
	}

}
