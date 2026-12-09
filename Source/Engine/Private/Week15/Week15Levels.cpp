#include "Engine/Week15/Week15Levels.h"
#include "Asset/FAssetManager.h"
#include "Asset/UTexture2D.h"
#include "Core/FilePath.h"
#include "Core/Log/Log.h"
#include "Engine/UWorld.h"
#include "Engine/UWorldSettings.h"

#include <string>

namespace Engine::Week15 {

	namespace {
		// 임시 썸네일(1280x720)의 가운데 정사각형
		constexpr const char* PlaceholderThumbnail{"UI/LevelThumbnails/Placeholder.png"};
		const FVector4 PlaceholderUVRect{0.21875f, 0.0f, 0.78125f, 1.0f};

		DEFINE_LOG_CATEGORY_STATIC(LogWeek15Levels, Log, All);

		// 스테이지 썸네일(게임 화면 캡처). 원형 노드에 맞게 장면의 주인공이 가운데 오는 정사각형을 잘라 쓴다
		const FVector4 Stage1UVRect{517.0f / 2000.0f, 0.0f, 1483.0f / 2000.0f, 1.0f};   // 2000x966, 가운데 문
		const FVector4 Stage2UVRect{170.0f / 1221.0f, 0.0f, 1049.0f / 1221.0f, 1.0f};   // 1221x879, 용암 위 발판의 캐릭터
		const FVector4 Stage3UVRect{227.0f / 1303.0f, 0.0f, 1173.0f / 1303.0f, 1.0f};   // 1303x946, 캐릭터와 VIP
		const FVector4 Stage4UVRect{202.0f / 1415.0f, 0.0f, 1213.0f / 1415.0f, 1.0f};   // 1415x1011, 컨베이어 길
		const FVector4 Stage5UVRect{238.0f / 1012.0f, 0.0f, 821.0f / 1012.0f, 1.0f};    // 1012x583, 대피소 표지판
		const FVector4 Stage6UVRect{447.0f / 1533.0f, 0.0f, 1154.0f / 1533.0f, 1.0f};   // 1533x707, 군중

		// VIP 사진(정면 상반신). 작은 원에서도 누군지 보이도록 머리와 목만 들어오는 정사각형으로 자른다(픽셀 좌표 / 사진 크기)
		const FVipInfo JoHyuk{"조혁", "UI/VipPortraits/Vip1.png", {208.0f / 757.0f, 60.0f / 946.0f, 568.0f / 757.0f, 420.0f / 946.0f}};
		const FVipInfo LeeJaeho{"이재호", "UI/VipPortraits/Vip2.png", {328.0f / 1007.0f, 140.0f / 1142.0f, 688.0f / 1007.0f, 500.0f / 1142.0f}};
		const FVipInfo LeeSeungeon{"이승언", "UI/VipPortraits/Vip3.png", {220.0f / 814.0f, 95.0f / 1056.0f, 580.0f / 814.0f, 455.0f / 1056.0f}};
		const FVipInfo LeeKyungho{"이경호", "UI/VipPortraits/Vip4.png", {275.0f / 893.0f, 80.0f / 1059.0f, 635.0f / 893.0f, 440.0f / 1059.0f}};
	}

	const Core::TArray<FLevelInfo>& GetLevels() {
		// 스테이지가 정해지면 이 목록만 고친다
		static const Core::TArray<FLevelInfo> Levels{
			// 마지막 목록은 그 맵에 놓은 VIP(VipSlot 순서). 위의 VIP 상수를 쓰거나 {"이름"}처럼 사진 없이 적는다
			// 지금 스테이지는 맵의 다음 맵(Default Target Map) 바로 앞 항목으로 찾으므로, 맵의 다음 맵이 이 목록 순서와 맞아야 한다
			{"Maps/FlowTest0Cutscene.masset", "TUTORIAL", "UI/LevelThumbnails/Stage1.png", Stage1UVRect, {}},
			{"Maps/Level01.masset", "JUMP", "UI/LevelThumbnails/Stage2.png", Stage2UVRect},
			{"Maps/Level02Collapse.masset", "HIGH JUMP", "UI/LevelThumbnails/Stage3.png", Stage3UVRect, {JoHyuk}},
			{"Maps/Level03.masset", "RUN", "UI/LevelThumbnails/Stage4.png", Stage4UVRect, {LeeJaeho}},
			{"Maps/FlowTest5.masset", "CAN YOU\n MAKE IT?", "UI/LevelThumbnails/Stage6.png", Stage6UVRect, {LeeKyungho}},
			{"Maps/FlowTestHard.masset", "YOU CAN'T\n SAVE EVERYONE", "UI/LevelThumbnails/Stage5.png", Stage5UVRect, {LeeSeungeon}},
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
		const FVipInfo* Vip{FindVipInfo(LevelIndex, Slot)};

		if (Vip != nullptr && !Vip->mName.empty()) {
			return Vip->mName;
		}

		return "VIP " + std::to_string(Slot + 1);
	}

	const FVipInfo* FindVipInfo(Int32 LevelIndex, Int32 Slot) {
		const Core::TArray<FLevelInfo>& Levels{GetLevels()};

		if (LevelIndex < 0 || Slot < 0 || static_cast<std::size_t>(LevelIndex) >= Levels.size()) {
			return nullptr;
		}

		const Core::TArray<FVipInfo>& Vips{Levels[static_cast<std::size_t>(LevelIndex)].mVips};

		return static_cast<std::size_t>(Slot) < Vips.size() ? &Vips[static_cast<std::size_t>(Slot)] : nullptr;
	}

	Asset::UTexture2D* LoadVipPortrait(const Engine::UWorld* World, Int32 LevelIndex, Int32 Slot, FVector4& OutUVRect) {
		const FVipInfo* Vip{FindVipInfo(LevelIndex, Slot)};
		Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};

		if (Vip == nullptr || Vip->mPortraitPath == nullptr || Assets == nullptr) {
			return nullptr;
		}

		// 에셋 관리자가 경로마다 한 번만 읽고 그 뒤로는 같은 텍스처를 돌려준다
		Core::FString Error{};
		Asset::UTexture2D* Texture{Assets->LoadTexture(Core::FilePath::FromUtf8(Vip->mPortraitPath), Error)};

		if (Texture == nullptr) {
			MACAW_LOG(LogWeek15Levels, Warning, "[Week15] Cannot load VIP portrait '{}': {}", Vip->mPortraitPath, Error);
			return nullptr;
		}

		OutUVRect = Vip->mPortraitUVRect;

		return Texture;
	}

}
