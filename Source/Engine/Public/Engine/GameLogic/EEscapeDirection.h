#pragma once

#include "Core/Math/FVector.h"
#include "Core/Types.h"

namespace Engine {

	// 격자 위 명령(화살표)의 진행 방향. North = +Y, East = +X
	enum class EEscapeDirection : Uint8 {
		None,
		North,
		East,
		South,
		West,
	};

	namespace EscapeDirection {

		// 방향의 Yaw(도). East = 0, North = 90, West = 180, South = -90
		float ToYaw(Engine::EEscapeDirection Direction);

		// 방향의 수평 단위 벡터. None 이면 영벡터
		FVector ToVector(Engine::EEscapeDirection Direction);

		// 수평 벡터를 가장 가까운 동서남북 방향으로 맞춤. 길이가 0이면 None
		Engine::EEscapeDirection FromVector(const FVector& Vector);

		// 칸 좌표 이동량
		void ToCellOffset(Engine::EEscapeDirection Direction, Int32& OutX, Int32& OutY);

	}

}
