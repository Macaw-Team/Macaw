#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/UI/UUserWidget.h"
#include "Engine/Week15/ControlPrompts.h"

#include "UHowToOverlayWidget.generated.h"

namespace Engine {
	class UBackgroundBlur;
	class UButton;
	class UCanvasPanel;
	class UImage;
	class UTextBlock;

	// 화면을 흐리고 가운데 패널에 조작법을 세로 한 열로 보이는 오버레이
	// 등장·닫기(Esc·Back) 연출은 옵션 오버레이와 같다
	// 닫혀도 HUD에서 빠지지 않고 숨기만 하므로 Open으로 다시 띄운다
	UCLASS()
	class UHowToOverlayWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UHowToOverlayWidget();
		~UHowToOverlayWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;
		// 떠 있는 동안에는 아래 위젯으로 클릭이 새지 않게 막는다
		bool HandlePointerDown(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) override;

		// 등장 연출부터 보인다. 이미 떠 있으면 아무것도 하지 않는다
		void Open();

		// 등장 연출부터 닫기 연출이 끝날 때까지 true
		bool IsOpen() const;

	private:
		enum class EState : Uint8 {
			Closed,
			Opening,
			Open,
			Closing
		};

		void BuildWidgetTree();

		void UpdateAnimation(float DeltaTime);
		// 연출 경과 시간에 맞게 배경 불투명도와 패널 내용의 위치·크기·불투명도를 정한다
		void ApplyLayout();
		// 조작법 줄들을 아이콘은 오른쪽 맞춤, 설명은 왼쪽 맞춤으로 놓는다
		void LayoutRows(float Top, float Scale);
		void UpdateHover(float DeltaTime);
		// 다 열렸을 때만 Back 버튼을 누를 수 있게 한다
		void UpdateHitTest();
		void HandleInput();

		void BeginClose();
		void FinishClose();

		float GetContentScale() const;

		void HandleBackClicked();

	private:
		// 아래 포인터는 모두 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		Engine::UBackgroundBlur* mBlur{};
		Engine::UImage* mDim{};
		// 패널과 그 안의 항목을 담는 캔버스. 불투명도를 한 번에 정한다
		Engine::UCanvasPanel* mContent{};
		Engine::UImage* mPanel{};
		Engine::UTextBlock* mTitle{};
		Core::TArray<Engine::FControlPromptWidgets> mRows{};
		Engine::UButton* mBackButton{};
		Engine::UTextBlock* mBackLabel{};

		// Back 버튼의 호버 목표와 0~1 전환 진행값
		bool mBackHoverTarget{};
		float mBackHoverProgress{};

		EState mState{EState::Closed};
		// 연출 경과 시간(초). 여는 중에는 늘고 닫는 중에는 줄어든다
		float mElapsed{};
		// 띄운 프레임의 입력(띄우게 한 클릭·키)을 다시 처리하지 않도록 첫 Tick은 입력을 건너뛴다
		bool mInputReady{};
	};
}
