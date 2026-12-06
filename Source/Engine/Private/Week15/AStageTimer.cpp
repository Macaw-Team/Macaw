#include "Engine/Week15/AStageTimer.h"

#include "CoreUObject/Reflection/Cast.h"
#include "Engine/ULevel.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>

namespace Engine {

	AStageTimer::AStageTimer() = default;

	AStageTimer::~AStageTimer() = default;

	void AStageTimer::BeginPlay() {
		Engine::AActor::BeginPlay();

		mElapsedSeconds = 0.0f;
	}

	void AStageTimer::Tick(float DeltaTime) {
		Engine::AActor::Tick(DeltaTime);

		if (!std::isfinite(DeltaTime) || DeltaTime <= 0.0f || mPaused || IsExpired()) {
			return;
		}

		mElapsedSeconds = std::min(mElapsedSeconds + DeltaTime, mTimeLimitSeconds);
	}

	void AStageTimer::SetPaused(bool Paused) {
		mPaused = Paused;
	}

	bool AStageTimer::IsPaused() const {
		return mPaused;
	}

	void AStageTimer::AdvanceSeconds(float Seconds) {
		if (!std::isfinite(Seconds) || Seconds <= 0.0f) {
			return;
		}

		mElapsedSeconds = std::min(mElapsedSeconds + Seconds, mTimeLimitSeconds);
	}

	AStageTimer* AStageTimer::FindInWorld(const Engine::UWorld* World) {
		if (World == nullptr) {
			return nullptr;
		}

		for (const Engine::ULevel* Level : World->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				if (Actor == nullptr || Actor->IsPendingDestroy()) {
					continue;
				}

				if (AStageTimer* Timer{CoreUObject::Cast<AStageTimer>(Actor.get())}) {
					return Timer;
				}
			}
		}

		return nullptr;
	}

	float AStageTimer::GetTimeLimitSeconds() const {
		return mTimeLimitSeconds;
	}

	bool AStageTimer::SetTimeLimitSeconds(float Seconds) {
		if (!std::isfinite(Seconds) || Seconds <= 0.0f) {
			return false;
		}

		mTimeLimitSeconds = Seconds;
		mElapsedSeconds = std::min(mElapsedSeconds, mTimeLimitSeconds);

		return true;
	}

	float AStageTimer::GetElapsedSeconds() const {
		return mElapsedSeconds;
	}

	float AStageTimer::GetRemainingSeconds() const {
		return std::max(mTimeLimitSeconds - mElapsedSeconds, 0.0f);
	}

	float AStageTimer::GetProgress() const {
		return std::clamp(mElapsedSeconds / mTimeLimitSeconds, 0.0f, 1.0f);
	}

	bool AStageTimer::IsExpired() const {
		return mElapsedSeconds >= mTimeLimitSeconds;
	}

}
