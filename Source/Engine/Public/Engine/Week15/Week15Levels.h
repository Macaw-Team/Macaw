#pragma once

#include "Core/Math/FVector4.h"
#include "Core/Types.h"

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
	};

	// 진행 순서대로 나열한 스테이지 목록
	const Core::TArray<FLevelInfo>& GetLevels();

	// 장면 경로로 목록 위치를 찾는다. 없으면 -1
	Int32 FindLevelIndex(const Core::FString& ScenePath);

}
