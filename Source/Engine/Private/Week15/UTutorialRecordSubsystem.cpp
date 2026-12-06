#include "Engine/Week15/UTutorialRecordSubsystem.h"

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

}
