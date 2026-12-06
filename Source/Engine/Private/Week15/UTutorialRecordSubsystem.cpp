#include "Engine/Week15/UTutorialRecordSubsystem.h"

namespace Engine {

	UTutorialRecordSubsystem::UTutorialRecordSubsystem() = default;

	UTutorialRecordSubsystem::~UTutorialRecordSubsystem() = default;

	bool UTutorialRecordSubsystem::IsCommandPlacementHelpShown() const {
		return mCommandPlacementHelpShown;
	}

	void UTutorialRecordSubsystem::MarkCommandPlacementHelpShown() {
		mCommandPlacementHelpShown = true;
	}

	bool UTutorialRecordSubsystem::IsRescueSwitchHelpShown() const {
		return mRescueSwitchHelpShown;
	}

	void UTutorialRecordSubsystem::MarkRescueSwitchHelpShown() {
		mRescueSwitchHelpShown = true;
	}

}
