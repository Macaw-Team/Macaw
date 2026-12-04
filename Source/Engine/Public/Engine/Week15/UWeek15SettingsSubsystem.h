#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/Subsystem/UGameInstanceSubsystem.h"

#include "UWeek15SettingsSubsystem.generated.h"

namespace Engine {

	// 옵션 창의 설정(마스터 볼륨·음소거·UI 크기)을 저장하고 되살리는 게임 인스턴스 서브시스템
	// 게임 인스턴스가 만들어질 때 저장된 값을 적용하므로 어느 맵에서 시작해도 반영된다
	// 파일 읽기·쓰기는 UUserSettingsSubsystem이 맡는다
	UCLASS()
	class UWeek15SettingsSubsystem final : public Engine::UGameInstanceSubsystem {
		GENERATED_BODY()

	public:
		UWeek15SettingsSubsystem();
		~UWeek15SettingsSubsystem() override;

	public:
		void Initialize() override;

		// 현재 적용 중인 설정을 파일에 기록한다. 쓰지 못하면 false
		bool SaveSettings();

	private:
		// 저장된 값이 있는 항목만 적용하고 나머지는 기본값으로 둔다
		void ApplySavedSettings();
	};

}
