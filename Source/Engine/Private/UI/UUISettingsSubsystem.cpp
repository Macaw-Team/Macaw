#include "Engine/UI/UUISettingsSubsystem.h"

#include <algorithm>
#include <cmath>

namespace Engine {

	UUISettingsSubsystem::UUISettingsSubsystem() = default;

	UUISettingsSubsystem::~UUISettingsSubsystem() = default;

	void UUISettingsSubsystem::SetUserUIScale(float Scale) {
		if (std::isfinite(Scale)) {
			mUserUIScale = std::clamp(Scale, MinUserUIScale, MaxUserUIScale);
		}
	}

	float UUISettingsSubsystem::GetUserUIScale() const {
		return mUserUIScale;
	}

}
