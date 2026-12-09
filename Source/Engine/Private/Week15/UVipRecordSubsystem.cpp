#include "Engine/Week15/UVipRecordSubsystem.h"
#include "Engine/Week15/Week15Levels.h"

#include <algorithm>

namespace Engine {

	UVipRecordSubsystem::UVipRecordSubsystem() = default;

	UVipRecordSubsystem::~UVipRecordSubsystem() = default;

	Engine::FVipRunEntry* UVipRecordSubsystem::FindRunEntry(const Engine::UWorld* World, Int32 Slot) {
		if (World == nullptr || World != mRunWorld || Slot < 0) {
			return nullptr;
		}

		const std::size_t Index{static_cast<std::size_t>(Slot)};

		if (mRun.size() <= Index) {
			mRun.resize(Index + 1);
		}

		return &mRun[Index];
	}

	void UVipRecordSubsystem::BeginRunVip(const Engine::UWorld* World, Int32 Slot) {
		if (World == nullptr || Slot < 0) {
			return;
		}

		// 새 월드(스테이지 시작이나 재시작)의 첫 VIP가 알리면 지난 판 목록을 버린다
		if (World != mRunWorld) {
			mRunWorld = World;
			mRun.clear();
		}

		if (Engine::FVipRunEntry* Entry{FindRunEntry(World, Slot)}) {
			Entry->mStatus = Engine::EVipStatus::Waiting;
			Entry->mName = Engine::Week15::GetVipDisplayName(Engine::Week15::FindCurrentLevelIndex(World), Slot);
		}
	}

	void UVipRecordSubsystem::ReportRunStatus(const Engine::UWorld* World, Int32 Slot, Engine::EVipStatus Status) {
		if (Engine::FVipRunEntry* Entry{FindRunEntry(World, Slot)}) {
			Entry->mStatus = Status;
		}
	}

	const Core::TArray<Engine::FVipRunEntry>& UVipRecordSubsystem::GetRun(const Engine::UWorld* World) const {
		static const Core::TArray<Engine::FVipRunEntry> Empty{};

		return World != nullptr && World == mRunWorld ? mRun : Empty;
	}

	void UVipRecordSubsystem::MarkUnrescuedDead(const Engine::UWorld* World) {
		if (World == nullptr || World != mRunWorld) {
			return;
		}

		for (Engine::FVipRunEntry& Entry : mRun) {
			if (Entry.mStatus == Engine::EVipStatus::Waiting) {
				Entry.mStatus = Engine::EVipStatus::Dead;
			}
		}
	}

	void UVipRecordSubsystem::ResetLevelsAfter(Int32 LevelIndex) {
		const std::size_t First{static_cast<std::size_t>(std::max(LevelIndex + 1, 0))};

		if (mBest.size() > First) {
			mBest.resize(First);
		}
	}

	void UVipRecordSubsystem::CommitRun(const Engine::UWorld* World) {
		// 스테이지가 끝났는데 출구에 닿지 못한 VIP는 살아남지 못한 것이다
		MarkUnrescuedDead(World);

		const Int32 LevelIndex{Engine::Week15::FindCurrentLevelIndex(World)};

		if (LevelIndex < 0 || World != mRunWorld) {
			return;
		}

		const std::size_t LevelSlot{static_cast<std::size_t>(LevelIndex)};

		if (mBest.size() <= LevelSlot) {
			mBest.resize(LevelSlot + 1);
		}

		Core::TArray<Engine::EVipStatus>& Best{mBest[LevelSlot]};

		for (std::size_t Slot{}; Slot < mRun.size(); ++Slot) {
			// 맵에 없는 순번은 건드리지 않는다
			if (mRun[Slot].mStatus == Engine::EVipStatus::Unknown) {
				continue;
			}

			if (Best.size() <= Slot) {
				Best.resize(Slot + 1, Engine::EVipStatus::Unknown);
			}

			// 전에 더 좋은 결과가 있으면 그쪽을 남긴다
			Best[Slot] = std::max(Best[Slot], mRun[Slot].mStatus);
		}
	}

	Engine::EVipStatus UVipRecordSubsystem::GetVipStatus(Int32 LevelIndex, Int32 Slot) const {
		if (LevelIndex < 0 || Slot < 0 || static_cast<std::size_t>(LevelIndex) >= mBest.size()) {
			return Engine::EVipStatus::Unknown;
		}

		const Core::TArray<Engine::EVipStatus>& Statuses{mBest[static_cast<std::size_t>(LevelIndex)]};

		return static_cast<std::size_t>(Slot) < Statuses.size() ? Statuses[static_cast<std::size_t>(Slot)] : Engine::EVipStatus::Unknown;
	}

	Int32 UVipRecordSubsystem::GetVipCount(Int32 LevelIndex) const {
		const Core::TArray<Engine::Week15::FLevelInfo>& Levels{Engine::Week15::GetLevels()};

		if (LevelIndex < 0 || static_cast<std::size_t>(LevelIndex) >= Levels.size()) {
			return 0;
		}

		const Int32 Listed{static_cast<Int32>(Levels[static_cast<std::size_t>(LevelIndex)].mVips.size())};
		const Int32 Recorded{static_cast<std::size_t>(LevelIndex) < mBest.size() ? static_cast<Int32>(mBest[static_cast<std::size_t>(LevelIndex)].size()) : 0};

		return std::max(Listed, Recorded);
	}

	void UVipRecordSubsystem::UnlockLevel(Int32 LevelIndex) {
		const Int32 LastIndex{std::max(static_cast<Int32>(Engine::Week15::GetLevels().size()) - 1, 0)};
		const Int32 Target{LevelIndex >= 0 && LevelIndex <= LastIndex ? LevelIndex : LastIndex};

		mLastUnlockedLevelIndex = std::max(mLastUnlockedLevelIndex, Target);
	}

	void UVipRecordSubsystem::UnlockAllLevels() {
		UnlockLevel(-1);
	}

	Int32 UVipRecordSubsystem::GetLastUnlockedLevelIndex() const {
		return std::max(mLastUnlockedLevelIndex, 0);
	}

}
