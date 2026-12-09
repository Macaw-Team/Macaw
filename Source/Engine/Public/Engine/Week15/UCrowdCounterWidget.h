#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/UI/UUserWidget.h"

#include "UCrowdCounterWidget.generated.h"

namespace Engine {
	class UCanvasPanel;
	class UTextBlock;

	// 화면 왼쪽 위에 구출(출구 도착) 인원과 추락 인원을 띄우는 인게임 위젯(표시 전용)
	// 숫자는 군중 서브시스템(UCrowdSubsystem)의 누적 도착·추락 인원을 매 Tick 읽어 바뀌었을 때만 고친다
	// 군중이 없는 레벨에서는 0으로 보인다. SetShouldShow 로 흐려지며 숨기고 다시 나타낸다
	UCLASS()
	class UCrowdCounterWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UCrowdCounterWidget();
		~UCrowdCounterWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;

		// 보일지 숨길지 정한다. 바뀌면 짧게 흐려지거나 진해진다
		void SetShouldShow(bool ShouldShow);

	private:
		void BuildWidgetTree();
		// 아이콘 원, 사람 모양, 이름, 숫자로 된 한 줄을 Top 위치에 만들고 숫자 글자 상자를 돌려준다
		Engine::UTextBlock* BuildRow(float Top, bool Saved);
		// 군중 서브시스템에서 누적 인원을 읽어 바뀐 숫자만 고친다
		void UpdateCounts();
		void UpdateFade(float DeltaTime);

	private:
		// 아래 포인터는 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		Engine::UTextBlock* mSavedText{};
		Engine::UTextBlock* mFellText{};

		// 마지막으로 글자에 반영한 인원. 처음에는 반드시 고치도록 닿을 수 없는 값으로 둔다
		Uint32 mShownSaved{~0u};
		Uint32 mShownFell{~0u};

		bool mShouldShow{true};
		// 0이면 완전히 숨음, 1이면 완전히 보임
		float mShownAmount{1.0f};
	};
}
