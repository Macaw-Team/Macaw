#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/UI/UUserWidget.h"

#include "UVipStatusWidget.generated.h"

namespace Engine {
	class UCanvasPanel;
	class UImage;
	class UTextBlock;
	enum class EVipStatus : Uint8;

	// 화면 아래 가운데(조작법 띠 위)에 이번 스테이지의 VIP 목록을 띄우는 인게임 위젯(표시 전용)
	// 왼쪽에 왕관과 "VIP" 글자, 그 오른쪽에 VIP마다 동그라미(구조 대기: 회색, 구출: 초록 빛, 추락: 어둡게 + 빨간 X)와 이름을 늘어놓는다
	// 목록과 상태는 VIP 기록(UVipRecordSubsystem)의 이번 판 목록을 매 Tick 읽는다. VIP(VipSlot이 매겨진 AEscapeRecruit)가 없는 맵에서는 보이지 않는다
	// 상태가 구출·추락으로 바뀌면 그 동그라미가 잠깐 커졌다 돌아온다. SetShouldShow 로 흐려지며 숨기고 다시 나타낸다
	UCLASS()
	class UVipStatusWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UVipStatusWidget();
		~UVipStatusWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;

		// 보일지 숨길지 정한다. 바뀌면 짧게 흐려지거나 진해진다
		void SetShouldShow(bool ShouldShow);

	private:
		// VIP 한 명의 위젯과 상태. 위젯 포인터는 mPanel 트리가 소유한다
		struct FItem {
			Int32 mSlot{};
			Core::FString mName{};
			Engine::EVipStatus mStatus{};
			// 상태가 바뀐 뒤 지난 시간(초). 커졌다 돌아오는 연출에 쓴다
			float mPopElapsed{};
			// 동그라미 중심(패널 왼쪽 위 기준)
			float mCenterX{};
			float mCenterY{};
			Engine::UImage* mGlow{};
			Engine::UImage* mCircle{};
			// VIP 사진. 있으면 사람 모양 대신 동그라미 안에 넣는다(없으면 nullptr)
			Engine::UImage* mPortrait{};
			Engine::UImage* mHead{};
			Engine::UImage* mBody{};
			Engine::UImage* mCrossA{};
			Engine::UImage* mCrossB{};
		};

		void BuildWidgetTree();
		// 이번 판 목록을 읽어 사람이 바뀌었으면 다시 만들고, 상태만 바뀌었으면 그 칸만 고친다
		void SyncItems();
		// 지금 목록으로 패널 안 위젯을 모두 다시 만든다
		void RebuildPanel();
		// 상태와 연출 진행에 맞게 한 칸의 모양과 위치를 정한다
		void ApplyItem(const FItem& Item) const;
		void UpdatePop(float DeltaTime);
		void UpdateFade(float DeltaTime);

	private:
		// 아래 포인터는 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		// 화면 아래 가운데에 붙는 목록 상자. 목록이 바뀌면 자식을 지우고 다시 만든다
		Engine::UCanvasPanel* mPanel{};
		Core::TArray<FItem> mItems{};

		bool mShouldShow{true};
		// 0이면 완전히 숨음, 1이면 완전히 보임
		float mShownAmount{1.0f};
	};
}
