#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/UI/UUserWidget.h"

#include "ULevelSelectOverlayWidget.generated.h"

namespace Engine {
	class UBackgroundBlur;
	class UCanvasPanel;
	class UImage;
	class UTextBlock;

	// 화면을 흐리고 스테이지 노드를 가로로 늘어놓아 플레이할 스테이지를 고르는 오버레이
	// 노드 상태: 다음 스테이지보다 앞은 클리어, 다음 스테이지는 현재, 그 뒤는 잠김
	// 입력: ←→/A·D로 고르고 Enter·Space·좌클릭으로 그 스테이지로 넘어간다. 닫을 수 있으면 Esc로 닫기를 요청한다
	UCLASS()
	class ULevelSelectOverlayWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		ULevelSelectOverlayWidget();
		~ULevelSelectOverlayWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;
		// 좌클릭: 선택 노드 안이면 확정, 그 밖이면 누른 쪽(왼쪽/오른쪽)으로 선택을 한 칸 옮긴다
		bool HandlePointerDown(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) override;

		// 다음 스테이지 목록 위치를 정하고 그 노드를 선택한다. 목록에 없으면(-1) 마지막 스테이지를 선택한다
		void SetNextLevelIndex(Int32 NextIndex);

		// 선택을 Delta만큼 옮긴다. 잠긴 스테이지로는 가지 않는다. 옮겼으면 true
		bool MoveSelection(Int32 Delta);

		// 선택한 스테이지의 장면 경로. 선택이 없으면 빈 문자열
		Core::FString GetSelectedScenePath() const;

		// Esc로 닫을 수 있는지 정한다(기본: 닫을 수 없음)
		// 닫으면 HUD에서 빠지지 않고 숨기만 하므로 Reopen으로 다시 띄운다
		void SetCanClose(bool CanClose);

		// 숨긴 오버레이를 등장 연출부터 다시 보인다
		void Reopen();

		// 보이는 중인지 여부(Esc로 닫으면 false)
		bool IsOpen() const;

	private:
		// 노드 하나의 위젯이며 포인터는 mRootCanvas 트리가 소유한다
		struct FNodeWidgets {
			Engine::UImage* mImage{};
		};

		void BuildWidgetTree();
		// 선택·진행 상태에 맞게 노드, 선, 글자의 위치와 모양을 정한다
		void ApplyLayout();
		// 선택할 수 있는 마지막 목록 위치
		Int32 GetLastSelectableIndex() const;
		// 등장 연출 경과 시간으로 흐림·어둡기·노드의 불투명도와 노드 크기 배율을 정한다
		void UpdateIntro(float DeltaTime);
		// 등장 연출과 입력 상태를 처음으로 되돌린다
		void ResetState();
		// 선택 이동·확정·닫기 키 입력을 처리한다
		void HandleInput();
		// 화면에 보이는 선택 위치(mVisualIndex)를 mSelectedIndex 쪽으로 옮긴다
		void UpdateSelectionTween(float DeltaTime);
		// 입력을 받을 수 있는 상태인지 여부
		bool CanAcceptInput() const;
		// 선택한 스테이지로 화면 전환을 요청한다. 받아들여졌으면 true
		bool TravelToSelected();

	private:
		// 아래 포인터는 모두 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		Engine::UBackgroundBlur* mBlur{};
		Engine::UImage* mDim{};
		Core::TArray<FNodeWidgets> mNodes{};
		// mLines[i]는 노드 i와 i+1 사이 선
		Core::TArray<Engine::UImage*> mLines{};
		Engine::UTextBlock* mStageLabel{};
		Engine::UTextBlock* mNameLabel{};

		Int32 mNextIndex{-1};
		Int32 mSelectedIndex{};

		// 화면에 그리는 선택 위치. 선택을 옮기면 mSelectedIndex까지 부드럽게 따라간다
		float mVisualIndex{};
		// 선택 이동 연출의 시작 위치와 경과 시간(초)
		float mSelectionTweenFrom{};
		float mSelectionTweenElapsed{};
		bool mSelectionTweening{};

		// 등장 연출 경과 시간(초)과 끝났는지 여부
		float mIntroElapsed{};
		bool mIntroFinished{};
		// 노드·선·글자 묶음의 불투명도와 화면 가운데 기준 크기 배율
		float mContentOpacity{1.0f};
		float mContentScale{1.0f};

		bool mCanClose{};
		// 전환을 요청한 뒤에는 입력을 더 받지 않는다
		bool mTravelling{};
		// 띄운 프레임의 입력(띄우게 한 클릭·키)을 확정으로 오인하지 않도록 첫 Tick은 입력을 건너뛴다
		bool mInputReady{};
	};
}
