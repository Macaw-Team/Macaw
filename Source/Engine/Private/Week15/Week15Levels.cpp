#include "Engine/Week15/Week15Levels.h"
#include "Engine/UWorld.h"
#include "Engine/UWorldSettings.h"

#include <string>

namespace Engine::Week15 {

	namespace {
		// 임시 썸네일(1280x720)의 가운데 정사각형
		constexpr const char* PlaceholderThumbnail{"UI/LevelThumbnails/Placeholder.png"};
		const FVector4 PlaceholderUVRect{0.21875f, 0.0f, 0.78125f, 1.0f};
	}

	const Core::TArray<FLevelInfo>& GetLevels() {
		// 스테이지가 정해지면 이 목록만 고친다
		static const Core::TArray<FLevelInfo> Levels{
			// 마지막 목록은 그 맵에 놓은 VIP 이름(VipSlot 순서). 예: {"김철수", "이영희"}
			// 지금 스테이지는 맵의 다음 맵(Default Target Map) 바로 앞 항목으로 찾으므로, 맵의 다음 맵이 이 목록 순서와 맞아야 한다
			{"Maps/FlowTest0Cutscene.masset", "TUTORIAL", PlaceholderThumbnail, PlaceholderUVRect, {}},
			{"Maps/Level01.masset", "LEVEL 1", PlaceholderThumbnail, PlaceholderUVRect, {"[VIP 이름 1]"}},
			{"Maps/Level02.masset", "LEVEL 2", PlaceholderThumbnail, PlaceholderUVRect, {"[VIP 이름 1]"}},
			{"Maps/Level03.masset", "LEVEL 3", PlaceholderThumbnail, PlaceholderUVRect, {"[VIP 이름 1]"}},
			{"Maps/FlowTest0.masset", "FLOW TEST 0", PlaceholderThumbnail, PlaceholderUVRect, {"[VIP 이름 1]"}},
			{"Maps/FlowTest1.masset", "FLOW TEST 1", PlaceholderThumbnail, PlaceholderUVRect, {"[VIP 이름 1]"}},
			{"Maps/FlowTest2.masset", "FLOW TEST 2", PlaceholderThumbnail, PlaceholderUVRect, {"[VIP 이름 1]"}},
		};

		return Levels;
	}

	Int32 FindLevelIndex(const Core::FString& ScenePath) {
		const Core::TArray<FLevelInfo>& Levels{GetLevels()};

		for (std::size_t Index{}; Index < Levels.size(); ++Index) {
			if (ScenePath == Levels[Index].mScenePath) {
				return static_cast<Int32>(Index);
			}
		}

		return -1;
	}

	Int32 FindCurrentLevelIndex(const Engine::UWorld* World) {
		const Engine::UWorldSettings* WorldSettings{World != nullptr ? World->GetWorldSettings() : nullptr};
		const Int32 LevelCount{static_cast<Int32>(GetLevels().size())};

		if (WorldSettings == nullptr || LevelCount == 0) {
			return -1;
		}

		const Int32 NextIndex{FindLevelIndex(WorldSettings->GetDefaultTargetMap())};

		// 다음 맵이 첫 스테이지면 메인 메뉴 같은 스테이지 앞 장면이다
		if (NextIndex == 0) {
			return -1;
		}

		return NextIndex > 0 ? NextIndex - 1 : LevelCount - 1;
	}

	Core::FString GetVipDisplayName(Int32 LevelIndex, Int32 Slot) {
		const Core::TArray<FLevelInfo>& Levels{GetLevels()};

		if (LevelIndex >= 0 && Slot >= 0 && static_cast<std::size_t>(LevelIndex) < Levels.size()) {
			const Core::TArray<Core::FString>& Names{Levels[static_cast<std::size_t>(LevelIndex)].mVipNames};

			if (static_cast<std::size_t>(Slot) < Names.size() && !Names[static_cast<std::size_t>(Slot)].empty()) {
				return Names[static_cast<std::size_t>(Slot)];
			}
		}

		return "VIP " + std::to_string(Slot + 1);
	}

}
