#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/UI/UUserWidget.h"

#include "UMainMenuWidget.generated.h"

namespace Engine {
	class UButton;
	class UCanvasPanel;
	class UTextBlock;

	// Week15 시작 화면의 타이틀과 메뉴 버튼을 배치하는 위젯
	UCLASS()
	class UMainMenuWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UMainMenuWidget();
		~UMainMenuWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;

	private:
		void BuildWidgetTree();
		Engine::UButton* AddMenuButton(const Core::FString& Label);
		// 타이틀과 버튼 위치·크기를 레이아웃 값으로 배치
		void ApplyLayout();
		// 버튼별 호버 진행값을 갱신하고 글자 불투명도와 크기에 반영
		void UpdateHover(float DeltaTime);

		void HandleStartClicked();
		void HandleHowToClicked();
		void HandleOptionsClicked();
		void HandleQuitClicked();

	private:
		static constexpr Int32 ButtonCount{4};

		// 아래 포인터는 모두 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		Engine::UTextBlock* mTitleText{};
		Engine::UButton* mButtons[ButtonCount]{};
		Engine::UTextBlock* mButtonLabels[ButtonCount]{};
		Int32 mButtonsAdded{};

		// 버튼별 호버 목표 상태와 0~1 전환 진행값
		bool mHoverTargets[ButtonCount]{};
		float mHoverProgress[ButtonCount]{};
	};
}
