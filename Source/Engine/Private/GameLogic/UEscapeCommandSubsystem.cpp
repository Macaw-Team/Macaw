#include "Engine/GameLogic/UEscapeCommandSubsystem.h"

namespace Engine {

	UEscapeCommandSubsystem::UEscapeCommandSubsystem() = default;

	UEscapeCommandSubsystem::~UEscapeCommandSubsystem() = default;

	Uint32 UEscapeCommandSubsystem::GetUnlockedCommands() const {
		return mUnlockedCommands | GetDefaultUnlockedCommands();
	}

	bool UEscapeCommandSubsystem::HasCommand(Engine::EEscapeCommand Command) const {
		return Command != Engine::EEscapeCommand::None && (GetUnlockedCommands() & Engine::EscapeCommand::ToBit(Command)) != 0u;
	}

	bool UEscapeCommandSubsystem::UnlockCommand(Engine::EEscapeCommand Command) {
		if (Command == Engine::EEscapeCommand::None || HasCommand(Command)) {
			return false;
		}

		mUnlockedCommands |= Engine::EscapeCommand::ToBit(Command);

		return true;
	}

	void UEscapeCommandSubsystem::ResetCommands() {
		mUnlockedCommands = GetDefaultUnlockedCommands();
	}

	Uint32 UEscapeCommandSubsystem::GetDefaultUnlockedCommands() {
		Uint32 Bits{};

		for (Int32 Index{static_cast<Int32>(Engine::EscapeCommand::First)}; Index <= static_cast<Int32>(Engine::EscapeCommand::Last); ++Index) {
			const Engine::EEscapeCommand Command{static_cast<Engine::EEscapeCommand>(Index)};

			if (Engine::EscapeCommand::IsDefaultUnlocked(Command)) {
				Bits |= Engine::EscapeCommand::ToBit(Command);
			}
		}

		return Bits;
	}

}
