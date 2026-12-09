#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/Reflection/TNativeEnum.h"
#include "EEscapeCommand.generated.h"

namespace Engine {

	// 플레이어가 격자 칸에 놓는 명령 종류. 루트 아이템(AEscapeCommandPickup)이 줄 명령을 에디터에서 고르도록 리플렉션에 올림
	UENUM()
	enum class EEscapeCommand : Uint8 {
		None,
		// 칸에 들어온 사람들이 지정한 방향으로 진행 방향을 바꿈
		Turn,
		// 칸에서 진행 방향으로 점프
		Jump,
		// 칸에서 진행 방향으로 높이 점프
		HighJump,
	};

	namespace EscapeCommand {

		// 플레이어가 고를 수 있는 첫/마지막 명령
		inline constexpr Engine::EEscapeCommand First{Engine::EEscapeCommand::Turn};
		inline constexpr Engine::EEscapeCommand Last{Engine::EEscapeCommand::HighJump};

		// 고를 수 있는 명령 사이를 순환. Step 이 양수면 다음, 음수면 이전
		inline Engine::EEscapeCommand Cycle(Engine::EEscapeCommand Command, Int32 Step) {
			const Int32 FirstIndex{static_cast<Int32>(First)};
			const Int32 Count{static_cast<Int32>(Last) - FirstIndex + 1};
			const Int32 Current{Command == Engine::EEscapeCommand::None ? 0 : static_cast<Int32>(Command) - FirstIndex};
			const Int32 Next{((Current + Step) % Count + Count) % Count};

			return static_cast<Engine::EEscapeCommand>(FirstIndex + Next);
		}

		// 보유 명령 비트 집합에서 이 명령의 비트
		inline constexpr Uint32 ToBit(Engine::EEscapeCommand Command) {
			return 1u << static_cast<Uint32>(Command);
		}

		// 처음부터 가진 명령인지. 나머지는 루트 아이템으로 얻음
		inline bool IsDefaultUnlocked(Engine::EEscapeCommand Command) {
			return Command == Engine::EEscapeCommand::Turn;
		}

		// 방향을 쓰는 명령인지. 점프 계열은 방향 없이 사람들의 현재 진행 방향을 따름
		inline bool UsesDirection(Engine::EEscapeCommand Command) {
			return Command == Engine::EEscapeCommand::Turn;
		}

	}

}
