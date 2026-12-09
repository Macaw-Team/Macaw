#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/Subsystem/UGameInstanceSubsystem.h"

#include "UUISettingsSubsystem.generated.h"

namespace Engine {

	// 사용자가 고르는 UI 설정을 게임 인스턴스 수명 동안 보관하는 서브시스템
	// 월드가 바뀌어도 값이 유지되며, 파일로 저장하지는 않는다
	UCLASS()
	class UUISettingsSubsystem final : public Engine::UGameInstanceSubsystem {
		GENERATED_BODY()

	public:
		UUISettingsSubsystem();
		~UUISettingsSubsystem() override;

	public:
		// HUD 해상도 배율에 추가로 곱하는 사용자 UI 크기(1 = 기본). 범위를 벗어나면 잘라 넣는다
		void SetUserUIScale(float Scale);
		float GetUserUIScale() const;

		static constexpr float MinUserUIScale{0.25f};
		static constexpr float MaxUserUIScale{4.0f};

	private:
		float mUserUIScale{1.0f};
	};

}
