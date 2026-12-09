#pragma once

#include "Core/Math/FVector4.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/UI/UUserWidget.h"

#include <memory>

#include "ULavaGaugeWidget.generated.h"

namespace Asset {
	class UTexture2D;
}

namespace Engine {
	class UCanvasPanel;
	class UImage;

	// 화면 오른쪽 세로 중앙의 바에 용암 시작 높이(아래)부터 위 끝 높이까지 용암이 차오른 정도를 보여주는 위젯
	// 용암은 그라데이션 몸통 위에, 한 번 만든 사인파 텍스처 두 겹을 UV로 옆으로 밀어 출렁이는 표면을 얹는다
	// 바 오른쪽에는 도착지 높이의 깃발, 왼쪽에는 플레이어의 사망 높이를 따라가는 아이콘이 있고, 용암이 그 높이에 다가오면 아이콘이 빨갛게 깜빡인다
	// 높이는 HUD가 매 Tick SetHeights로 넘긴다
	UCLASS()
	class ULavaGaugeWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		ULavaGaugeWidget();
		~ULavaGaugeWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;

		// 모두 월드 Z(m). BottomZ가 바의 아래 끝, TopZ가 위 끝이다. TopZ가 BottomZ보다 높지 않으면 무시한다
		void SetHeights(float BottomZ, float TopZ, float GoalZ, float LavaZ);
		// 용암 표면이 이 월드 Z(m)를 넘으면 플레이어가 죽는다
		void SetPlayerDeathZ(float Z);
		// 플레이어가 없으면 아이콘을 숨긴다
		void ClearPlayer();

	private:
		void BuildWidgetTree();
		std::unique_ptr<Engine::UImage> MakeImage(const char* Name, const FVector4& Color, Int32 ZOrder) const;
		std::unique_ptr<Engine::UImage> MakeIcon(const char* Name, const char* Path, Int32 ZOrder) const;
		void ApplyLayout();
		// 현재 용암 높이와 시간에 맞게 용암 몸통과 물결 띠를 놓는다
		void ApplyLavaLayout(float CenterX, float Width, float Height);

	private:
		// 아래 포인터는 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		Engine::UImage* mBackground{};
		Engine::UImage* mBody{};
		Engine::UImage* mBackWave{};
		Engine::UImage* mFrontWave{};
		Engine::UImage* mGoalLine{};
		Engine::UImage* mGoalIcon{};
		Engine::UImage* mPlayerLine{};
		Engine::UImage* mPlayerIcon{};

		std::unique_ptr<Asset::UTexture2D> mBackWaveTexture{};
		std::unique_ptr<Asset::UTexture2D> mFrontWaveTexture{};

		float mBottomZ{};
		float mTopZ{1.0f};
		float mGoalZ{};
		float mLavaZ{};
		float mPlayerDeathZ{};
		bool mHasPlayer{};
		// 표면 파도의 시간(초)
		float mWaveSeconds{};
		float mBlinkSeconds{};
	};
}
