#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/Subsystem/UGameInstanceSubsystem.h"

#include <filesystem>
#include <variant>

#include "UUserSettingsSubsystem.generated.h"

namespace Engine {

	// 사용자 설정을 이름-값 쌍으로 보관하고 프로젝트의 Saved/UserSettings.json에 읽고 쓰는 서브시스템
	// 파일은 처음 값을 읽거나 쓸 때 한 번 불러오며, Save를 불러야 파일에 기록한다
	// 어떤 값을 어디에 적용할지는 사용하는 쪽이 정한다
	UCLASS()
	class UUserSettingsSubsystem final : public Engine::UGameInstanceSubsystem {
		GENERATED_BODY()

	public:
		UUserSettingsSubsystem();
		~UUserSettingsSubsystem() override;

	public:
		// 저장된 값이 있고 형식이 맞으면 OutValue에 담고 true. 아니면 OutValue를 그대로 두고 false
		bool TryGetBool(const Core::FString& Key, bool& OutValue);
		bool TryGetFloat(const Core::FString& Key, float& OutValue);

		void SetBool(const Core::FString& Key, bool Value);
		// 유한하지 않은 값은 무시한다
		void SetFloat(const Core::FString& Key, float Value);

		// 보관 중인 모든 값을 파일에 기록한다. 파일 위치를 알 수 없거나 쓰지 못하면 false
		bool Save();

	private:
		using FValue = std::variant<bool, float>;

		// 설정 파일 경로. 에셋 관리자에 연결되기 전에는 빈 경로
		std::filesystem::path GetFilePath() const;
		// 아직 불러오지 않았으면 파일을 읽는다. 파일 위치를 알 수 없으면 false이며 다음 호출에서 다시 시도한다
		bool EnsureLoaded();

	private:
		Core::TMap<Core::FString, FValue> mValues{};
		bool mLoaded{};
	};

}
