#pragma once

#include "Core/Math/FVector2.h"
#include "Core/Types.h"

namespace Asset {
	class FAssetManager;
}

namespace Engine {
	class UCanvasPanel;
	class UImage;
	class UTextBlock;

	// 아이콘 묶음 하나: 아이콘 이름을 줄 단위로 나열하고 위 줄부터 그린다
	using FControlIconClusterDesc = Core::TArray<Core::TArray<const char*>>;

	// 조작법 항목: 아이콘 묶음이 여럿이면 함께 쓰는 입력으로 보고 사이에 "+"를 넣는다
	struct FControlPromptDesc {
		const char* mLabel;
		Core::TArray<Engine::FControlIconClusterDesc> mClusters;
	};

	// 아이콘 묶음 하나의 줄들이며 포인터는 위젯 트리가 소유한다
	struct FControlIconClusterWidgets {
		Core::TArray<Core::TArray<Engine::UImage*>> mRows{};
		// 아이콘 그림 좌우의 투명 여백이 아이콘 한 칸에서 차지하는 비율(한쪽)
		float mSidePadding{};
	};

	// 조작법 항목 하나의 아이콘 묶음들, 묶음 사이의 "+" 글자, 설명 글자이며 포인터는 위젯 트리가 소유한다
	struct FControlPromptWidgets {
		Core::TArray<Engine::FControlIconClusterWidgets> mClusters{};
		// 묶음이 N개면 N-1개
		Core::TArray<Engine::UTextBlock*> mJoiners{};
		Engine::UTextBlock* mLabel{};
	};

	// 배치에 쓰는 크기(px)
	struct FControlPromptMetrics {
		// 아이콘 묶음 한 칸의 크기. 여러 줄 묶음은 줄 수로 나눠 같은 높이에 맞춘다
		float mIconSize{};
		// 설명 글자와 "+" 글자 크기
		float mFontSize{};
	};

	// 아이콘 그림이 들어 있는 폴더(콘텐츠 루트 기준)
	inline constexpr const char* ControlIconDirectory{"UI/ControlPrompts/"};

	// 플레이 조작법 목록. 조작법이 정해지면 이 목록만 고친다. 순서는 ControlsKey 비트 순서와 같다
	const Core::TArray<Engine::FControlPromptDesc>& GetPlayControlPrompts();

	// 한 줄 글자가 실제로 그려지는 폭(px)
	float MeasureControlTextWidth(const Core::FString& Text, float FontSize);

	// 항목 하나의 아이콘·"+"·설명 위젯을 만들어 Canvas에 붙인다. Assets가 없으면 아이콘 텍스처를 읽지 않는다
	Engine::FControlPromptWidgets BuildControlPromptWidgets(Engine::UCanvasPanel& Canvas, Asset::FAssetManager* Assets, const Engine::FControlPromptDesc& Desc, Int32 ZOrder);

	// 아이콘 묶음들과 "+"가 눈에 보이는 폭(px). 설명 글자는 빠진다
	float MeasureControlIconsWidth(const Engine::FControlPromptWidgets& Prompt, const Engine::FControlPromptMetrics& Metrics);

	// 아이콘 묶음들과 "+"를 보이는 왼쪽 끝 Left, 세로 가운데 CenterY에 놓는다
	// 좌표는 Anchor를 원점으로 한 px 값이며, Scale은 좌표와 크기에 모두 곱한다
	void PlaceControlIcons(const Engine::FControlPromptWidgets& Prompt, const FVector2& Anchor, float Left, float CenterY, const Engine::FControlPromptMetrics& Metrics, float Scale = 1.0f);

	// 글자를 왼쪽 끝 Left, 세로 가운데 CenterY에 놓는다. 좌표 규칙은 PlaceControlIcons와 같다
	void PlaceControlText(Engine::UTextBlock* Block, const FVector2& Anchor, float Left, float CenterY, float Width, float FontSize, float Scale = 1.0f);
}
