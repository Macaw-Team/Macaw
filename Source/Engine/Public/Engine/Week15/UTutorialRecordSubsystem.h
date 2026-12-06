#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/Subsystem/UGameInstanceSubsystem.h"

#include "UTutorialRecordSubsystem.generated.h"

namespace Engine {

	// 이번 게임 실행에서 이미 보여 준 안내를 기억하는 게임 인스턴스 서브시스템. 맵이 바뀌어도 남는다(파일에는 저장하지 않음)
	UCLASS()
	class UTutorialRecordSubsystem final : public Engine::UGameInstanceSubsystem {
		GENERATED_BODY()

	public:
		UTutorialRecordSubsystem();
		~UTutorialRecordSubsystem() override;

	public:
		bool IsCommandPlacementHelpShown() const;
		void MarkCommandPlacementHelpShown();

		// 도움말 볼륨의 팝업 도움말. Key는 볼륨이 정한 이름(같은 Key는 한 번만 띄움)
		bool IsHelpPopupShown(const Core::FString& Key) const;
		void MarkHelpPopupShown(const Core::FString& Key);

		// 구출 발판 안내(GIF)를 이미 보여 줬는지
		bool IsRescueSwitchHelpShown() const;
		void MarkRescueSwitchHelpShown();

	private:
		bool mCommandPlacementHelpShown{};
		bool mRescueSwitchHelpShown{};
		Core::TArray<Core::FString> mShownHelpPopups{};
	};

}
