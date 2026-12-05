#include "Engine/Week15/Week15Levels.h"

namespace Engine::Week15 {

	namespace {
		// 임시 썸네일(1280x720)의 가운데 정사각형
		constexpr const char* PlaceholderThumbnail{"UI/LevelThumbnails/Placeholder.png"};
		const FVector4 PlaceholderUVRect{0.21875f, 0.0f, 0.78125f, 1.0f};
	}

	const Core::TArray<FLevelInfo>& GetLevels() {
		// 스테이지가 정해지면 이 목록만 고친다
		static const Core::TArray<FLevelInfo> Levels{
			{"Maps/FlowTest0.masset", "FLOW TEST 0", PlaceholderThumbnail, PlaceholderUVRect},
			{"Maps/FlowTest1.masset", "FLOW TEST 1", PlaceholderThumbnail, PlaceholderUVRect},
			{"Maps/FlowTest2.masset", "FLOW TEST 2", PlaceholderThumbnail, PlaceholderUVRect},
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

}
