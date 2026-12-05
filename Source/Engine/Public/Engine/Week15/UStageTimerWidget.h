#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/UI/UUserWidget.h"

#include "UStageTimerWidget.generated.h"

namespace Engine {
	class UCanvasPanel;
	class UImage;
	class UTextBlock;

	// 화면 우측 상단의 반투명 패널에 스톱워치 아이콘과 스테이지 남은 시간("분:초")을 보여주는 위젯
	// 남은 시간이 경고 시간 이하가 되면 아이콘과 글자가 빨갛게 바뀌고, 초가 바뀔 때마다 함께 살짝 커졌다 돌아오는 펄스를 준다
	// 남은 시간은 HUD가 매 Tick SetRemainingSeconds로 넘긴다
	UCLASS()
	class UStageTimerWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UStageTimerWidget();
		~UStageTimerWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;

		void SetRemainingSeconds(float Seconds);

	private:
		void BuildWidgetTree();
		// 남은 시간에 맞게 글자, 색, 펄스 크기와 배치를 정한다
		void ApplyLayout();

	private:
		// 아래 포인터는 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		Engine::UImage* mPanel{};
		Engine::UImage* mIcon{};
		Engine::UTextBlock* mText{};

		float mRemainingSeconds{};
		// 마지막으로 표시한 초. 바뀌면 펄스를 시작한다
		Int32 mShownSeconds{-1};
		// 펄스가 시작된 뒤 지난 시간(초). 음수면 펄스 없음
		float mPulseElapsed{-1.0f};
	};
}
