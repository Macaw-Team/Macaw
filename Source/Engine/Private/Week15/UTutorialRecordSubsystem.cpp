#include "Engine/Week15/UTutorialRecordSubsystem.h"

#include "Engine/GameLogic/UEscapeCommandSubsystem.h"
#include "Engine/UGameInstance.h"

#include <algorithm>

namespace Engine {

	UTutorialRecordSubsystem::UTutorialRecordSubsystem() = default;

	UTutorialRecordSubsystem::~UTutorialRecordSubsystem() = default;

	bool UTutorialRecordSubsystem::IsCommandPlacementHelpShown() const {
		return mCommandPlacementHelpShown;
	}

	void UTutorialRecordSubsystem::MarkCommandPlacementHelpShown() {
		mCommandPlacementHelpShown = true;
	}

	bool UTutorialRecordSubsystem::IsHelpPopupShown(const Core::FString& Key) const {
		return std::find(mShownHelpPopups.begin(), mShownHelpPopups.end(), Key) != mShownHelpPopups.end();
	}

	void UTutorialRecordSubsystem::MarkHelpPopupShown(const Core::FString& Key) {
		if (!IsHelpPopupShown(Key)) {
			mShownHelpPopups.push_back(Key);
		}
	}

	bool UTutorialRecordSubsystem::IsRescueSwitchHelpShown() const {
		return mRescueSwitchHelpShown;
	}

	void UTutorialRecordSubsystem::MarkRescueSwitchHelpShown() {
		mRescueSwitchHelpShown = true;
	}

	bool UTutorialRecordSubsystem::IsPickupHelpShown(Engine::EEscapeCommand Command) const {
		return (mShownPickupHelpMask & Engine::EscapeCommand::ToBit(Command)) != 0u;
	}

	void UTutorialRecordSubsystem::MarkPickupHelpShown(Engine::EEscapeCommand Command) {
		mShownPickupHelpMask |= Engine::EscapeCommand::ToBit(Command);
	}

	void UTutorialRecordSubsystem::SnapshotStageEntryCommands(const Engine::UGameInstance& GameInstance) {
		const Engine::UEscapeCommandSubsystem* Commands{GameInstance.GetSubsystem<Engine::UEscapeCommandSubsystem>()};

		if (Commands == nullptr) {
			return;
		}

		mStageEntryCommands = Commands->GetUnlockedCommands();
		mHasStageEntryCommands = true;
	}

	void UTutorialRecordSubsystem::RestoreStageEntryCommands(const Engine::UGameInstance& GameInstance) const {
		Engine::UEscapeCommandSubsystem* Commands{GameInstance.GetSubsystem<Engine::UEscapeCommandSubsystem>()};

		if (Commands == nullptr || !mHasStageEntryCommands) {
			return;
		}

		Commands->ResetCommands();

		for (Int32 Index{static_cast<Int32>(Engine::EscapeCommand::First)}; Index <= static_cast<Int32>(Engine::EscapeCommand::Last); ++Index) {
			const Engine::EEscapeCommand Command{static_cast<Engine::EEscapeCommand>(Index)};

			if ((mStageEntryCommands & Engine::EscapeCommand::ToBit(Command)) != 0u) {
				Commands->UnlockCommand(Command);
			}
		}
	}

}
