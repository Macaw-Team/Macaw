#pragma once

#include "Core/Types.h"

namespace Engine {

	// 플레이어가 격자 칸에 놓는 명령 종류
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

		// 방향을 쓰는 명령인지. 점프 계열은 방향 없이 사람들의 현재 진행 방향을 따름
		inline bool UsesDirection(Engine::EEscapeCommand Command) {
			return Command == Engine::EEscapeCommand::Turn;
		}

	}

}
