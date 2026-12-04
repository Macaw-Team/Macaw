#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/UI/UUserWidget.h"

#include "UStageClearBannerWidget.generated.h"

namespace Engine {
	class UCanvasPanel;
	class UTextBlock;

	// 스테이지 클리어 때 화면 중앙에 크게 "STAGE COMPLETED"를 띄우는 위젯
	// HUD에 추가되면 살짝 큰 크기에서 제 크기로 줄어들며 나타나고, Dismiss를 부르면 흐려지며 사라진다
	// 사라진 뒤에는 접혀(Collapsed) 그려지지 않으며 HUD가 계속 소유한다(다음 스테이지로 가며 월드와 함께 정리된다)
	UCLASS()
	class UStageClearBannerWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UStageClearBannerWidget();
		~UStageClearBannerWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;

		// 사라지는 연출을 시작한다. 이미 사라지는 중이면 아무것도 하지 않는다
		void Dismiss();

	private:
		enum class EState : Uint8 {
			Showing,
			Hiding,
			Hidden
		};

		void BuildWidgetTree();
		// 연출 진행값에 맞게 글자 크기와 불투명도를 정한다
		void ApplyLayout();

	private:
		// 아래 포인터는 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		Engine::UTextBlock* mTitle{};

		EState mState{EState::Showing};
		// 등장 연출 경과 시간(초)
		float mShowElapsed{};
		// 사라지는 연출 경과 시간(초)
		float mHideElapsed{};
	};
}
