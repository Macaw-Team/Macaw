#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/GameLogic/EEscapeCommand.h"
#include "Engine/UI/UUserWidget.h"

#include "UCommandSelectorWidget.generated.h"

namespace Engine {
	class AEscapeCharacter;
	class UCanvasPanel;
	class UImage;
	class UTextBlock;

	// 화면 위 가운데에 플레이어가 가진 명령의 아이콘과 이름을 늘어놓는 인게임 위젯(표시 전용)
	// 명령을 새로 얻으면 있던 항목은 옆으로 비켜서고 새 항목은 커지며 나타난다
	// 플레이어 캐릭터가 고른 명령은 크고 진하게, 나머지는 작고 투명하게 보이며 선택이 바뀌면 부드럽게 전환한다
	// 플레이어 폰이 AEscapeCharacter 가 아니면 보이지 않는다
	// 레벨이 시작되면(화면 전환이 있으면 끝난 뒤) 화면 위에서 내려오며, SetShouldShow 로 올리고 내린다
	UCLASS()
	class UCommandSelectorWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UCommandSelectorWidget();
		~UCommandSelectorWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;

		// 목록을 내려 보일지 올려 숨길지 정한다. 시작 연출 대기 중이면 대기가 끝난 뒤 따른다
		void SetShouldShow(bool ShouldShow);
		// 선택과 보유 명령이 바뀌는 연출을 멈춰 둔다. 화면을 가린 창이 닫힌 뒤에 보이게 할 때 쓴다
		void SetTransitionHeld(bool Held);
		// 시작 연출 전에 기다리는 시간(초)
		void SetIntroDelay(float Seconds);

	private:
		static constexpr Int32 EntryCount{3};

		void BuildWidgetTree();
		// 플레이어가 빙의한 AEscapeCharacter. 없으면 nullptr
		const Engine::AEscapeCharacter* FindCharacter() const;
		// 플레이어 캐릭터가 고른 명령. 캐릭터가 없으면 None
		Engine::EEscapeCommand FindSelectedCommand() const;
		// 보유 명령이 바뀌었으면 지금 모습에서 새 배치로 전환을 시작한다
		void UpdateRoster(float DeltaTime);
		// 선택이 바뀌었으면 지금 모습에서 새 목표로 전환을 시작한다
		void UpdateSelection(Engine::EEscapeCommand Selected, float DeltaTime);
		// 항목별 보유·선택 정도와 슬라이드 정도에 맞게 아이콘 크기·불투명도와 위치를 정한다
		void ApplyLayout();
		// 시작 대기와 슬라이드 진행
		void UpdateSlide(float DeltaTime);
		bool IsScreenTransitioning() const;

	private:
		// 아래 포인터는 모두 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		Engine::UImage* mIcons[EntryCount]{};
		Engine::UTextBlock* mLabels[EntryCount]{};

		Engine::EEscapeCommand mSelected{Engine::EEscapeCommand::None};

		// 항목별 선택 정도(0 = 비선택, 1 = 선택)와 전환 시작 값
		float mAmounts[EntryCount]{};
		float mStartAmounts[EntryCount]{};
		// 전환 경과 시간(초)
		float mElapsed{};

		// 항목별 보유 여부
		bool mOwned[EntryCount]{};
		// 항목이 나타난 정도(0 = 없음, 1 = 다 나타남)와 화면 가운데 기준 가로 위치(px), 각각의 전환 시작·목표 값
		float mPresence[EntryCount]{};
		float mStartPresence[EntryCount]{};
		float mCenterX[EntryCount]{};
		float mStartCenterX[EntryCount]{};
		float mTargetCenterX[EntryCount]{};
		// 보유 명령 전환 경과 시간(초)
		float mRosterElapsed{};
		// 처음 읽은 보유 명령은 전환 없이 보인다
		bool mRosterInitialized{};
		bool mTransitionHeld{};

		// 내려온 정도(0 = 화면 위로 숨음, 1 = 제자리, 튕길 때는 1을 넘는다)와 슬라이드 시작 값
		float mShownAmount{};
		float mStartAmount{};
		// 슬라이드 경과 시간(초)
		float mSlideElapsed{};
		// 바라는 상태와 지금 향하는 쪽
		bool mShouldShow{true};
		bool mShowTarget{};
		// 레벨 시작 연출을 기다리는 중
		bool mIntroPending{true};
		// 화면 전환이 끝난 뒤 지난 시간(초)와 내려오기까지 기다릴 시간(초)
		float mIntroWaited{};
		float mIntroDelay{0.3f};
	};
}
