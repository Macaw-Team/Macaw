#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/UI/UUserWidget.h"

#include "UMainMenuWidget.generated.h"

namespace Engine {
	class UButton;
	class UCanvasPanel;
	class UHowToOverlayWidget;
	class ULevelSelectOverlayWidget;
	class UOptionsOverlayWidget;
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
		void HandleLevelsClicked();
		void HandleHowToClicked();
		void HandleOptionsClicked();
		void HandleQuitClicked();

	private:
		// 띄운 오버레이(스테이지 선택·조작법·옵션)가 모두 닫혔으면 메뉴를 다시 보인다
		void RestoreMenuIfOverlaysClosed();
		// 메뉴(타이틀·버튼)를 보이거나 숨긴다. 숨기면 오버레이가 떠 있는 것으로 본다
		void SetMenuVisible(bool Visible);

	private:
		static constexpr Int32 ButtonCount{5};

		// 아래 포인터는 모두 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		Engine::UTextBlock* mTitleText{};
		Engine::UButton* mButtons[ButtonCount]{};
		Engine::UTextBlock* mButtonLabels[ButtonCount]{};
		Int32 mButtonsAdded{};

		// 버튼별 호버 목표 상태와 0~1 전환 진행값
		bool mHoverTargets[ButtonCount]{};
		float mHoverProgress[ButtonCount]{};

		// Levels 버튼으로 띄운 스테이지 선택 오버레이(HUD가 소유)
		CoreUObject::TObjectRef<Engine::ULevelSelectOverlayWidget> mLevelSelect{};
		// How to 버튼으로 띄운 조작법 오버레이(HUD가 소유)
		CoreUObject::TObjectRef<Engine::UHowToOverlayWidget> mHowTo{};
		// Options 버튼으로 띄운 옵션 오버레이(HUD가 소유)
		CoreUObject::TObjectRef<Engine::UOptionsOverlayWidget> mOptions{};
		// 스테이지 선택·조작법·옵션 오버레이가 떠 있어 메뉴를 숨긴 동안 true
		bool mOverlayOpen{};
	};
}
