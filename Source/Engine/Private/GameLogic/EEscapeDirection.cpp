#include "Engine/GameLogic/EEscapeDirection.h"

#include <cmath>

namespace Engine::EscapeDirection {

	float ToYaw(Engine::EEscapeDirection Direction) {
		switch (Direction) {
		case Engine::EEscapeDirection::North:
			return 90.0f;
		case Engine::EEscapeDirection::West:
			return 180.0f;
		case Engine::EEscapeDirection::South:
			return -90.0f;
		default:
			return 0.0f;
		}
	}

	FVector ToVector(Engine::EEscapeDirection Direction) {
		Int32 X{};
		Int32 Y{};
		ToCellOffset(Direction, X, Y);

		return FVector{static_cast<float>(X), static_cast<float>(Y), 0.0f};
	}

	Engine::EEscapeDirection FromVector(const FVector& Vector) {
		const float AbsX{std::fabs(Vector.x)};
		const float AbsY{std::fabs(Vector.y)};

		if (!std::isfinite(AbsX) || !std::isfinite(AbsY) || (AbsX < 1.0e-4f && AbsY < 1.0e-4f)) {
			return Engine::EEscapeDirection::None;
		}

		if (AbsX >= AbsY) {
			return Vector.x >= 0.0f ? Engine::EEscapeDirection::East : Engine::EEscapeDirection::West;
		}

		return Vector.y >= 0.0f ? Engine::EEscapeDirection::North : Engine::EEscapeDirection::South;
	}

	void ToCellOffset(Engine::EEscapeDirection Direction, Int32& OutX, Int32& OutY) {
		OutX = 0;
		OutY = 0;

		switch (Direction) {
		case Engine::EEscapeDirection::North:
			OutY = 1;
			break;
		case Engine::EEscapeDirection::East:
			OutX = 1;
			break;
		case Engine::EEscapeDirection::South:
			OutY = -1;
			break;
		case Engine::EEscapeDirection::West:
			OutX = -1;
			break;
		default:
			break;
		}
	}

}
