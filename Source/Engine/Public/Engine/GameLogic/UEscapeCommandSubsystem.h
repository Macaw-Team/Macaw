#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/GameLogic/EEscapeCommand.h"
#include "Engine/Subsystem/UGameInstanceSubsystem.h"

#include "UEscapeCommandSubsystem.generated.h"

namespace Engine {

	// 플레이어가 가진 명령(루트 아이템으로 얻은 것)을 게임 인스턴스 수명 동안 보관하는 서브시스템.
	// 월드가 바뀌어도(메인 메뉴로 나가거나 다음 레벨로 넘어가도) 유지되며, 캐릭터는 BeginPlay 에서 복사본을 받아 씀
	UCLASS()
	class UEscapeCommandSubsystem final : public Engine::UGameInstanceSubsystem {
		GENERATED_BODY()

	public:
		UEscapeCommandSubsystem();
		~UEscapeCommandSubsystem() override;

	public:
		// 가진 명령 비트(1 << 명령 번호). 기본 보유 명령(Turn)은 항상 포함
		Uint32 GetUnlockedCommands() const;
		bool HasCommand(Engine::EEscapeCommand Command) const;

		// 명령을 얻음. 새로 얻었으면 true
		bool UnlockCommand(Engine::EEscapeCommand Command);

		// 기본 보유 명령만 남기고 모두 잃음. 새 게임 시작 등에서 부름
		void ResetCommands();

		// 기본 보유 명령 비트
		static Uint32 GetDefaultUnlockedCommands();

	private:
		Uint32 mUnlockedCommands{GetDefaultUnlockedCommands()};
	};

}
