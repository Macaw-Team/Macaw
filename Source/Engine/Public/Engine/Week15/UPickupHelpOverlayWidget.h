#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/EPlayerInputMode.h"
#include "Engine/GameLogic/EEscapeCommand.h"
#include "Engine/UI/UUserWidget.h"
#include "Engine/Week15/ControlPrompts.h"

#include <memory>

#include "UPickupHelpOverlayWidget.generated.h"

namespace Asset {
	class FAnimatedTexture;
	class FAnimatedTextureLoad;
}

namespace Engine {
	class UBackgroundBlur;
	class UButton;
	class UCanvasPanel;
	class UImage;
	class UTextBlock;
	class UWorld;

	// 명령 루트 아이템을 주웠을 때나 명령 배치를 안내할 때 게임을 멈추고 띄우는 도움말 창. 아이템 도움말의 제목과 설명은 아직 임시 글자다
	// 명령 배치 안내는 좌클릭 + WASD 아이콘과 설명 세 줄을 보인다
	// 데모가 있는 명령은 GIF를 반복 재생한다
	// 구출 발판 안내는 발판을 밟으면 우리가 열리는 GIF와 설명 한 줄을 보인다
	// Open이 월드를 일시정지하고, 확인 버튼·Esc로 닫기 연출이 끝나면 일시정지를 푼다
	// 모양과 등장·닫기 연출은 조작법 오버레이와 같다. 닫혀도 HUD에서 빠지지 않고 숨기만 한다
	UCLASS()
	class UPickupHelpOverlayWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UPickupHelpOverlayWidget();
		~UPickupHelpOverlayWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;
		// 떠 있는 동안에는 아래 위젯으로 클릭이 새지 않게 막는다
		bool HandlePointerDown(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) override;

		// 월드를 일시정지하고 주운 명령의 도움말을 등장 연출부터 보인다. 이미 떠 있으면 아무것도 하지 않는다
		void Open(Engine::EEscapeCommand Command);

		// 월드를 일시정지하고 명령 배치 안내를 등장 연출부터 보인다. 이미 떠 있거나 열지 못했으면 false
		bool OpenPlacementHelp();

		// 월드를 일시정지하고 구출 발판 안내를 등장 연출부터 보인다. 이미 떠 있거나 열지 못했으면 false
		bool OpenRescueSwitchHelp();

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
		void BuildPlacementItems();
		// 월드를 일시정지하고 지금 정한 내용으로 창을 연다. 일시정지하지 못하면 false
		bool BeginOpen();
		// 지금 보일 내용(아이템 도움말·명령 배치 안내)에 맞춰 글자와 항목의 표시 여부를 정한다
		void ApplyContent(Engine::EEscapeCommand Command);
		float GetPanelHeight() const;

		void UpdateAnimation(float DeltaTime);
		// 백그라운드 GIF 로드가 끝났는지 보고, 끝났으면 마무리해 데모를 보일 수 있게 한다
		void PollDemoLoad();
		// 이번에 연 창이 보일 데모(점프 또는 구출 발판). 아직 못 읽었으면 nullptr
		const Asset::FAnimatedTexture* GetDemoAnimation() const;
		// 데모 재생 시간을 진행시키고 보일 프레임을 정한다
		void UpdateDemo(float DeltaTime);
		// 연출 경과 시간에 맞게 배경 불투명도와 패널 내용의 위치·크기·불투명도를 정한다
		void ApplyLayout();
		void UpdateHover(float DeltaTime);
		// 다 열렸을 때만 확인 버튼을 누를 수 있게 한다
		void UpdateHitTest();
		void HandleInput();

		void BeginClose();
		// 닫기 연출이 끝났을 때: 숨기고 커서·입력 모드를 되돌리고 일시정지를 푼다
		void FinishClose();

		// 컨트롤러 커서를 보이고 UI 입력으로 바꾼다. 원래 값은 저장해 두었다가 RestoreController로 되돌린다
		void TakeController();
		void RestoreController();

		Engine::UWorld* GetOwningWorld() const;
		float GetContentScale() const;

		void HandleConfirmClicked();

	private:
		// 아래 포인터는 모두 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		Engine::UBackgroundBlur* mBlur{};
		Engine::UImage* mDim{};
		// 패널과 그 안의 항목을 담는 캔버스. 불투명도를 한 번에 정한다
		Engine::UCanvasPanel* mContent{};
		Engine::UImage* mPanel{};
		Engine::UTextBlock* mTitle{};
		Engine::UImage* mDemo{};
		Engine::UTextBlock* mBody{};
		Engine::UButton* mConfirmButton{};
		Engine::UTextBlock* mConfirmLabel{};

		// 명령 배치 안내의 아이콘과 설명 줄
		Engine::FControlPromptWidgets mPlacementIcons{};
		Core::TArray<Engine::UTextBlock*> mPlacementLines{};
		// 이번에 연 창이 명령 배치 안내인지
		bool mPlacementHelp{};
		// 이번에 연 창이 구출 발판 안내인지
		bool mRescueSwitchHelp{};

		// 확인 버튼의 호버 목표와 0~1 전환 진행값
		bool mConfirmHoverTarget{};
		float mConfirmHoverProgress{};

		// 데모 GIF 하나의 경로와 로드 상태. 같은 경로를 쓰는 명령들은 슬롯을 공유한다
		struct FDemoSlot {
			Core::FString mPath{};
			// 읽은 프레임들. 아직 읽는 중이거나 못 읽었으면 nullptr이며 데모를 보이지 않는다
			std::shared_ptr<const Asset::FAnimatedTexture> mAnimation{};
			// 백그라운드로 읽는 중인 GIF. 마무리되면 비운다
			std::shared_ptr<Asset::FAnimatedTextureLoad> mLoad{};
		};

		// 명령별 도움말 표와 구출 발판 안내의 데모 슬롯
		Core::TArray<FDemoSlot> mDemoSlots{};
		// 이번에 연 창이 쓰는 mDemoSlots 번호. 데모가 없으면 -1
		Int32 mCurrentDemoSlot{-1};
		// 이번에 연 창이 데모가 있는 명령의 도움말인지. GIF가 아직 안 읽혔어도 true일 수 있다
		bool mDemoWanted{};
		// 이번에 연 창에서 데모를 보이는지
		bool mDemoShown{};
		// 데모를 재생한 시간(초). 한 바퀴를 넘으면 처음으로 돌아간다
		float mDemoElapsed{};

		EState mState{EState::Closed};
		// 연출 경과 시간(초). 여는 중에는 늘고 닫는 중에는 줄어든다
		float mElapsed{};
		// 띄운 프레임의 입력을 다시 처리하지 않도록 첫 Tick은 입력을 건너뛴다
		bool mInputReady{};

		// Open 전 컨트롤러 상태(닫을 때 되돌린다)
		bool mSavedShowCursor{};
		Engine::EPlayerInputMode mSavedInputMode{Engine::EPlayerInputMode::GameOnly};
		bool mControllerTaken{};
	};
}
