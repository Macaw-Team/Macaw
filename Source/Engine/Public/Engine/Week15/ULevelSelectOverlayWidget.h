#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/UI/UUserWidget.h"

#include "ULevelSelectOverlayWidget.generated.h"

namespace Engine {
	class UBackgroundBlur;
	class UCanvasPanel;
	class UControlsBarWidget;
	class UImage;
	class UTextBlock;
	class UWorld;
	enum class EVipStatus : Uint8;

	// 화면을 흐리고 스테이지 노드를 가로로 늘어놓아 플레이할 스테이지를 고르는 오버레이
	// 노드 상태: 다음 스테이지보다 앞은 클리어, 다음 스테이지는 현재, 그 뒤는 잠김
	// 노드 아래에는 그 스테이지의 VIP를 한 줄로 늘어놓는다(UVipRecordSubsystem의 기록: 구출, 추락, 구조 대기. 잠긴 스테이지는 "?")
	// 열린 스테이지를 선택하면 VIP 칸 사이가 벌어지며 아래에 이름(Week15Levels의 VIP 이름)이 나타나, 들어가기 전에 누가 있는지 보인다
	// 선택한 스테이지에 아직 구하지 못한 VIP가 있으면 옆에 "살려주세요..!", 모두 구했으면 "감사합니다!" 말풍선을 띄운다
	// 고를 수 있는 범위는 넘겨받은 다음 스테이지와 진행 기록(UVipRecordSubsystem)으로 연 스테이지 중 더 뒤까지다
	// 디버그: F7을 누르면 모든 스테이지를 연다
	// 화면 아래에는 조작 안내 띠가 올라온다
	// 입력: ←→/A·D로 고르고 Enter·Space로 그 스테이지로 넘어간다. 열린 노드를 좌클릭하면 그 노드를 고르고, 고른 노드를 좌클릭하면 넘어간다. 닫을 수 있으면 Esc로 닫기를 요청한다
	// 닫을 때는 등장 연출을 거꾸로 재생한 뒤 숨는다
	UCLASS()
	class ULevelSelectOverlayWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		ULevelSelectOverlayWidget();
		~ULevelSelectOverlayWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;
		// 좌클릭: 고른 노드면 확정, 다른 열린 노드면 그 노드를 고른다. 잠긴 노드와 배경은 아무 일도 하지 않는다
		bool HandlePointerDown(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) override;

		// 다음 스테이지 목록 위치를 정하고 그 노드를 선택한다. 목록에 없으면(-1) 마지막 스테이지를 선택한다
		void SetNextLevelIndex(Int32 NextIndex);

		// 연출 없이 Index 노드를 바로 선택한다. 고를 수 있는 범위로 맞춘다. SetNextLevelIndex 뒤에 부른다
		void SetSelectedLevelIndex(Int32 Index);

		// 선택을 Delta만큼 옮긴다. 잠긴 스테이지로는 가지 않는다. 옮겼으면 true
		bool MoveSelection(Int32 Delta);

		// 선택한 스테이지의 장면 경로. 선택이 없으면 빈 문자열
		Core::FString GetSelectedScenePath() const;

		// Esc로 닫을 수 있는지 정한다(기본: 닫을 수 없음)
		// 닫으면 HUD에서 빠지지 않고 숨기만 하므로 Reopen으로 다시 띄운다
		void SetCanClose(bool CanClose);

		// 월드가 일시정지된 동안 키 입력을 무시할지 정한다(기본: 받음)
		// 일시정지 메뉴가 위에 뜰 수 있는 오버레이에 켠다
		void SetIgnoreInputWhilePaused(bool Ignore);

		// 숨긴 오버레이를 등장 연출부터 다시 보인다
		void Reopen();

		// 보이는 중인지 여부(닫는 연출 중에는 true, 다 닫히면 false)
		bool IsOpen() const;

	private:
		// 노드 하나의 위젯이며 포인터는 mRootCanvas 트리가 소유한다
		struct FNodeWidgets {
			Engine::UImage* mImage{};
		};

		// VIP 칸 하나의 위젯이며 포인터는 mRootCanvas 트리가 소유한다
		struct FVipWidgets {
			// 구출일 때 뒤에 까는 빛 번짐
			Engine::UImage* mGlow{};
			Engine::UImage* mCircle{};
			// VIP 사진. 사진이 있으면 사람 모양 대신 동그라미 안에 넣는다(없으면 nullptr)
			Engine::UImage* mPortrait{};
			// 사람 모양(머리, 몸)
			Engine::UImage* mHead{};
			Engine::UImage* mBody{};
			// 추락일 때 겹치는 X의 두 획
			Engine::UImage* mCrossA{};
			Engine::UImage* mCrossB{};
			// 잠긴 스테이지의 "?"
			Engine::UTextBlock* mMark{};
			// 칸 아래 VIP 이름. 열린 스테이지를 선택했을 때만 보인다
			Engine::UTextBlock* mName{};
			Engine::EVipStatus mStatus{};
		};

		void BuildWidgetTree();
		// 스테이지마다 VIP 칸 위젯과 말풍선을 만든다. 결과는 VIP 기록에서 이때 한 번 읽는다
		void BuildVipWidgets(const Engine::UWorld* World);
		// 노드 아래 VIP 줄과 말풍선의 위치와 모양을 정한다
		void ApplyVipLayout();
		// 기록 배지 위젯을 만든다
		void BuildRecordBadges();
		// LabelIndex 스테이지의 기록 배지를 선택 노드 위 가장자리에 놓는다. 기록이 없으면 숨긴다
		void ApplyRecordLayout(bool HasLabel, Int32 LabelIndex, float CenterX, float Opacity, float Scale);
		// 선택·진행 상태에 맞게 노드, 선, 글자의 위치와 모양을 정한다
		void ApplyLayout();
		// 선택할 수 있는 마지막 목록 위치
		Int32 GetLastSelectableIndex() const;
		// 지금 화면에 그리는 노드의 지름과 화면 가운데 기준 가로 위치
		float GetNodeDiameter(Int32 Index) const;
		float GetNodeCenterX(Int32 Index) const;
		// 화면 가운데 기준 좌표에 있는 노드의 목록 위치. 없으면 -1
		Int32 FindNodeAt(float OffsetX, float OffsetY) const;
		// 등장 연출 경과 시간으로 흐림·어둡기·노드의 불투명도와 노드 크기 배율을 정한다
		void UpdateIntro(float DeltaTime);
		// 닫는 연출을 시작한다. 조작 안내 띠도 함께 내려간다
		void BeginClose();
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
		// 모든 스테이지의 VIP 칸을 스테이지 순서, 그 안에서 순번 순서로 담는다. mVipCounts[i]는 i번째 스테이지의 칸 수
		Core::TArray<FVipWidgets> mVips{};
		Core::TArray<Int32> mVipCounts{};
		Engine::UImage* mBubble{};
		Engine::UImage* mBubbleTail{};
		Engine::UTextBlock* mBubbleText{};
		// 말풍선이 지금 감사 인사를 보이는지. 글자가 바뀔 때만 다시 넣는다
		bool mBubbleThanks{};
		Engine::UTextBlock* mStageLabel{};
		Engine::UTextBlock* mNameLabel{};
		// 선택 노드 동그라미 위 가장자리에 걸친 기록 배지(최근 클리어 기록). [0] 구출, [1] 추락
		struct FRecordBadge {
			Engine::UImage* mPanel{};
			Engine::UImage* mIcon{};
			Engine::UImage* mHead{};
			Engine::UImage* mBody{};
			Engine::UImage* mCrossA{};
			Engine::UImage* mCrossB{};
			Engine::UTextBlock* mLabel{};
			Engine::UTextBlock* mCount{};
		};
		FRecordBadge mRecordBadges[2]{};
		Engine::UControlsBarWidget* mControlsBar{};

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
		// 닫는 연출 중
		bool mClosing{};
		// 노드·선·글자 묶음의 불투명도와 화면 가운데 기준 크기 배율
		float mContentOpacity{1.0f};
		float mContentScale{1.0f};

		bool mCanClose{};
		bool mIgnoreInputWhilePaused{};
		// 전환을 요청한 뒤에는 입력을 더 받지 않는다
		bool mTravelling{};
		// 띄운 프레임의 입력(띄우게 한 클릭·키)을 확정으로 오인하지 않도록 첫 Tick은 입력을 건너뛴다
		bool mInputReady{};
	};
}
