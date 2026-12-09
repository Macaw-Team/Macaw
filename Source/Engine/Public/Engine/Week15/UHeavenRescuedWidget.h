#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/UI/UUserWidget.h"

#include "UHeavenRescuedWidget.generated.h"

namespace Engine {
	class UCanvasPanel;
	class UTextBlock;

	// 천국 연출(AHeavenDirector) 동안 화면 왼쪽 위에 살린 사람 수를 띄우는 위젯(표시 전용)
	// 게임 중 구출/추락 카운터와 같은 모양의 한 줄 패널이다. 숫자는 연출 액터가 로고 자리에 박힌 인원에 맞춰 올려 준다
	UCLASS()
	class UHeavenRescuedWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UHeavenRescuedWidget();
		~UHeavenRescuedWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;

		// 보여 줄 인원. 바뀌었을 때만 글자를 고친다
		void SetCount(Uint32 Count);
		// 로고가 다 차면 화면 아래 가운데에 "클릭하여 처음으로"를 천천히 띄운다
		void ShowReturnHint();

	private:
		void BuildWidgetTree();

	private:
		// 아래 포인터는 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		Engine::UTextBlock* mCountText{};
		Engine::UTextBlock* mHintText{};

		// 마지막으로 글자에 반영한 인원. 처음에는 반드시 고치도록 닿을 수 없는 값으로 둔다
		Uint32 mShownCount{~0u};
		Uint32 mCount{};
		// 나타날 때 0에서 1로 진해진다
		float mShownAmount{};
		// 안내 글자: 띄울지, 지금 진하기(0..1). 깜빡이며 숨 쉬는 시간(초)
		bool mHintVisible{};
		float mHintAmount{};
		float mHintTime{};
	};
}
