#pragma once

#include "Core/ReflectionMacros.h"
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

	private:
		bool mCommandPlacementHelpShown{};
	};

}
