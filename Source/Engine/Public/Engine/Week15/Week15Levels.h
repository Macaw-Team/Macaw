#pragma once

#include "Core/Math/FVector4.h"
#include "Core/Types.h"

namespace Engine {
	class UWorld;
}

namespace Engine::Week15 {

	// Week15 스테이지 하나의 정보
	struct FLevelInfo {
		// 장면 경로(콘텐츠 루트 기준, 예: "Maps/FlowTest0.masset")
		const char* mScenePath;
		// 오버레이에 보이는 이름
		const char* mDisplayName;
		// 썸네일 텍스처 경로(콘텐츠 루트 기준). nullptr이면 썸네일 없이 채운 원으로 그린다
		const char* mThumbnailPath;
		// 썸네일에서 잘라 쓸 영역(u0, v0, u1, v1). 원형 노드에 맞게 정사각형으로 자른다
		FVector4 mThumbnailUVRect;
		// 이 스테이지에 놓은 VIP(AEscapeRecruit)의 이름. 순서가 맵의 VipSlot(0부터)이다
		// 스테이지 선택 메뉴는 플레이하기 전에도 이 목록으로 누가 있는지 보이고, 인게임 HUD도 이 이름을 쓴다
		Core::TArray<Core::FString> mVipNames;
	};

	// 진행 순서대로 나열한 스테이지 목록
	const Core::TArray<FLevelInfo>& GetLevels();

	// 장면 경로로 목록 위치를 찾는다. 없으면 -1
	Int32 FindLevelIndex(const Core::FString& ScenePath);

	// 월드가 목록의 몇 번째 스테이지인지 찾는다. 모르면 -1
	// 월드에는 자기 장면 경로가 없으므로 WorldSettings의 다음 맵(DefaultTargetMap)으로 거꾸로 찾는다
	// 다음 맵이 목록의 i번째면 i-1번째 스테이지, 목록에 없으면(마지막 스테이지) 마지막 스테이지로 본다
	Int32 FindCurrentLevelIndex(const Engine::UWorld* World);

	// LevelIndex번째 스테이지의 Slot번째 VIP 이름. 목록에 없거나 비어 있으면 "VIP 1"처럼 순번으로 짓는다
	Core::FString GetVipDisplayName(Int32 LevelIndex, Int32 Slot);

}
