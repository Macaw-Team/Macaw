#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/GameLogic/EEscapeCommand.h"
#include "Engine/Subsystem/UGameInstanceSubsystem.h"

#include "UTutorialRecordSubsystem.generated.h"

namespace Engine {

	class UGameInstance;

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

		// 루트 아이템 도움말(팝업)을 이미 보여 줬는지. 재시작으로 다시 주워도 한 번 본 명령은 띄우지 않음
		bool IsPickupHelpShown(Engine::EEscapeCommand Command) const;
		void MarkPickupHelpShown(Engine::EEscapeCommand Command);

		// 스테이지에 들어온 시점에 가진 명령을 기록해 두고, 재시작할 때 그 상태로 되돌림
		void SnapshotStageEntryCommands(const Engine::UGameInstance& GameInstance);
		void RestoreStageEntryCommands(const Engine::UGameInstance& GameInstance) const;

	private:
		bool mCommandPlacementHelpShown{};
		bool mRescueSwitchHelpShown{};
		Uint32 mShownPickupHelpMask{};
		Uint32 mStageEntryCommands{};
		bool mHasStageEntryCommands{};
		Core::TArray<Core::FString> mShownHelpPopups{};
	};

}
