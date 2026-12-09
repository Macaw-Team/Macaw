#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/EPlayerInputMode.h"
#include "Engine/UI/UUserWidget.h"

#include "UPauseMenuWidget.generated.h"

namespace Engine {
	class UBackgroundBlur;
	class UButton;
	class UCanvasPanel;
	class UHowToOverlayWidget;
	class UImage;
	class ULevelSelectOverlayWidget;
	class UOptionsOverlayWidget;
	class UTextBlock;
	class UWorld;

	// 게임 중 Esc로 띄우는 일시정지 메뉴
	// 화면을 흐리고 왼쪽 위에 버튼을 위에서부터 차례로 왼쪽에서 밀어 넣는다
	// Open이 월드를 일시정지하고, 닫는 연출(등장 연출 역재생)이 끝나면 일시정지를 푼다
	// 스테이지 클리어 중(연출과 레벨 선택)에 뜨면 Levels 버튼을 숨긴다
	// 열린 동안 Esc는 이 위젯이 처리한다(닫기). 오버레이(레벨 선택·조작법·옵션)가 떠 있으면 그쪽이 Esc를 처리한다
	UCLASS()
	class UPauseMenuWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UPauseMenuWidget();
		~UPauseMenuWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;
		bool HandlePointerDown(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) override;

		// 월드를 일시정지하고 메뉴를 등장 연출부터 보인다. 이미 떠 있으면 아무것도 하지 않는다
		void Open();

		// 등장 연출부터 닫기 연출이 끝날 때까지 true
		bool IsOpen() const;
		// Levels 버튼으로 띄운 레벨 선택 창이 보이는 중인지
		bool IsLevelSelectOpen() const;

	private:
		enum class EState : Uint8 {
			Closed,
			Opening,
			Open,
			Closing,
			// 레벨 전환을 시작해 월드를 떠나는 중. 입력을 더 받지 않는다
			Leaving
		};

		void BuildWidgetTree();
		Engine::UButton* AddMenuButton(const Core::FString& Label);

		// 연출 경과 시간을 진행시키고(닫는 중이면 되돌리고) 끝나면 상태를 바꾼다
		void UpdateAnimation(float DeltaTime);
		// 연출 경과 시간에 맞게 흐림·어둡기와 버튼 위치·불투명도를 정한다
		void ApplyLayout();
		// 버튼별 호버 진행값을 갱신하고 글자 불투명도와 크기에 반영
		void UpdateHover(float DeltaTime);
		// 버튼을 누를 수 있는지(열림 상태)에 맞게 버튼 히트 테스트를 켜고 끈다
		void UpdateButtonHitTest();
		void ClearHover();
		void HandleInput();

		// 닫기 연출을 시작한다
		void BeginClose();
		// 닫기 연출이 끝났을 때: 숨기고 커서·입력 모드를 되돌리고 일시정지를 푼다
		void FinishClose();
		// 레벨 전환이 시작되면 일시정지를 풀고 떠나는 상태로 바꾼다(일시정지 월드에서 전환하면 다음 장면도 일시정지로 시작하므로)
		void LeaveIfTransitionStarted();

		// 띄운 오버레이(레벨 선택·조작법·옵션)가 모두 닫혔으면 메뉴를 다시 보인다
		void RestoreMenuIfOverlaysClosed();
		// 버튼 묶음을 보이거나 숨긴다. 숨기면 오버레이(레벨 선택·조작법·옵션)가 떠 있는 것으로 본다
		void SetButtonsVisible(bool Visible);
		// 이번에 열린 메뉴에서 빼는 버튼인지
		bool IsButtonHidden(const Engine::UButton* Button) const;

		// 컨트롤러 커서를 보이고 UI 입력으로 바꾼다. 원래 값은 저장해 두었다가 RestoreController로 되돌린다
		void TakeController();
		void RestoreController();

		Engine::UWorld* GetOwningWorld() const;
		// 연출 전체 길이(초). 마지막 버튼이 다 들어오는 시점과 배경이 다 깔리는 시점 중 늦은 쪽
		float GetAnimationSeconds() const;

		void HandleResumeClicked();
		void HandleRestartClicked();
		void HandleLevelsClicked();
		void HandleHowToClicked();
		void HandleOptionsClicked();
		void HandleMainMenuClicked();

	private:
		static constexpr Int32 ButtonCount{6};

		// 아래 포인터는 모두 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		Engine::UBackgroundBlur* mBlur{};
		Engine::UImage* mDim{};
		Engine::UButton* mButtons[ButtonCount]{};
		Engine::UTextBlock* mButtonLabels[ButtonCount]{};
		Int32 mButtonsAdded{};
		Engine::UButton* mLevelsButton{};
		// Open 때 정한다
		bool mHideLevelsButton{};

		// 버튼별 호버 목표 상태와 0~1 전환 진행값
		bool mHoverTargets[ButtonCount]{};
		float mHoverProgress[ButtonCount]{};

		EState mState{EState::Closed};
		// 연출 경과 시간(초). 여는 중에는 늘고 닫는 중에는 줄어든다
		float mElapsed{};
		// 띄운 프레임의 입력(띄우게 한 Esc)을 다시 처리하지 않도록 첫 Tick은 입력을 건너뛴다
		bool mInputReady{};

		// Open 전 컨트롤러 상태(닫을 때 되돌린다)
		bool mSavedShowCursor{};
		Engine::EPlayerInputMode mSavedInputMode{Engine::EPlayerInputMode::GameOnly};
		bool mControllerTaken{};

		// Levels 버튼으로 띄운 레벨 선택 오버레이(HUD가 소유)
		CoreUObject::TObjectRef<Engine::ULevelSelectOverlayWidget> mLevelSelect{};
		// How to 버튼으로 띄운 조작법 오버레이(HUD가 소유)
		CoreUObject::TObjectRef<Engine::UHowToOverlayWidget> mHowTo{};
		// Options 버튼으로 띄운 옵션 오버레이(HUD가 소유)
		CoreUObject::TObjectRef<Engine::UOptionsOverlayWidget> mOptions{};
		// 레벨 선택·조작법·옵션 오버레이가 떠 있어 버튼을 숨긴 동안 true
		bool mOverlayOpen{};
	};
}
