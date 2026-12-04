#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/UI/UUserWidget.h"

#include "UControlsBarWidget.generated.h"

namespace Engine {
	class UCanvasPanel;
	class UImage;
	class UTextBlock;

	// 띠에 보이는 도움말 묶음
	enum class EControlsPromptSet : Uint8 {
		// 플레이 조작법
		Controls,
		// 스테이지 클리어 후 다음으로 넘어가는 안내
		StageClear,
		// 레벨 선택 창 조작
		LevelSelect,
		Count
	};

	// 조작법(EControlsPromptSet::Controls) 항목을 고르는 비트. 비트 순서는 조작법 목록의 순서와 같다
	namespace ControlsKey {
		inline constexpr Uint32 Move{1u << 0};
		inline constexpr Uint32 Jump{1u << 1};
		inline constexpr Uint32 Sprint{1u << 2};
		inline constexpr Uint32 PlaceCommand{1u << 3};
		inline constexpr Uint32 ChangeCommand{1u << 4};
		inline constexpr Uint32 MoveCamera{1u << 5};
		inline constexpr Uint32 All{(1u << 6) - 1u};
	}

	// 아이콘 묶음 하나의 줄들이며 포인터는 위젯 트리가 소유한다
	struct FControlIconClusterWidgets {
		Core::TArray<Core::TArray<Engine::UImage*>> mRows{};
		// 아이콘 그림 좌우의 투명 여백이 아이콘 한 칸에서 차지하는 비율(한쪽)
		float mSidePadding{};
	};

	// 조작법 항목 하나의 아이콘 묶음들, 묶음 사이의 "+" 글자, 설명 글자이며 포인터는 위젯 트리가 소유한다
	struct FControlPromptWidgets {
		Core::TArray<Engine::FControlIconClusterWidgets> mClusters{};
		// 묶음이 N개면 N-1개
		Core::TArray<Engine::UTextBlock*> mJoiners{};
		Engine::UTextBlock* mLabel{};
	};

	// 화면 아래 검은 띠에 조작 아이콘과 설명을 가로로 늘어놓는 인게임 위젯
	// 레벨이 시작되면(화면 전환이 있으면 끝난 뒤) 화면 아래에서 올라오며, SlideIn/SlideOut 으로 올리고 내린다
	UCLASS()
	class UControlsBarWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UControlsBarWidget();
		~UControlsBarWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;

		// 띠를 지금 위치에서 올리거나 내린다. 시작 연출을 기다리는 중이면 기다림은 취소한다
		void SlideIn();
		void SlideOut();
		// 다 내려가 화면에 보이지 않고 올라올 예정도 아닌지(시작 연출 대기 중 포함)
		bool IsSlidDown() const;
		// 올라와 있거나 올라오는 중, 또는 시작 연출을 기다리는 중인지
		bool IsShowing() const;
		// 다 내려간 상태에서 시작 연출을 다시 한다
		void RestartIntro();
		// 시작 연출 전에 기다리는 시간(초)
		void SetIntroDelay(float Seconds);

		// 띠에 보일 도움말 묶음을 바로 바꾼다. 바뀌는 모습이 보이지 않게 하려면 다 내려간 뒤에 부른다
		void SetPromptSet(Engine::EControlsPromptSet Set);
		Engine::EControlsPromptSet GetPromptSet() const;
		// 조작법 묶음에서 보일 항목(ControlsKey 비트)을 바로 바꾼다. SetPromptSet 처럼 다 내려간 뒤에 부른다
		void SetControlsKeys(Uint32 KeyMask);
		Uint32 GetControlsKeys() const;
		// 화면 왼쪽 아래의 작은 "H HELP" 안내를 보일 수 있는지. 보일 때도 띠가 올라온 만큼 옅어진다
		void SetHelpHintAllowed(bool Allowed);

	private:
		// 지금 묶음에서 Index번째 항목을 보이는지
		bool IsPromptEnabled(Index_t SetIndex, Index_t Index) const;
		void BuildWidgetTree();
		// 고른 묶음의 아이콘과 글자만 보이게 한다
		void ApplyPromptSetVisibility();
		// 띠, 아이콘, 글자 위치·크기를 레이아웃 값과 슬라이드 정도에 맞게 배치
		void ApplyLayout();
		// H 안내의 위치·크기·투명도를 적용
		void ApplyHelpHintLayout();
		// 시작 대기와 슬라이드 진행
		void UpdateSlide(float DeltaTime);
		void BeginSlide(bool Show);
		bool IsScreenTransitioning() const;

	private:
		static constexpr Index_t PromptSetCount{static_cast<Index_t>(Engine::EControlsPromptSet::Count)};

		// 아래 포인터는 모두 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		Engine::UImage* mBarBackground{};
		Core::TArray<Engine::FControlPromptWidgets> mPromptSets[PromptSetCount]{};
		Engine::EControlsPromptSet mPromptSet{Engine::EControlsPromptSet::Controls};
		// 조작법 묶음에서 보일 항목
		Uint32 mControlsKeys{Engine::ControlsKey::All};
		// H 안내의 아이콘과 글자
		Engine::UImage* mHintIcon{};
		Engine::UTextBlock* mHintLabel{};
		bool mHintAllowed{};
		// 아이콘 텍스처를 읽었는지. 못 읽었으면 흰 사각형이 보이지 않게 아이콘을 숨긴다
		bool mHintIconLoaded{};

		// 올라온 정도(0 = 화면 아래로 숨음, 1 = 다 올라옴)와 슬라이드 시작 값
		float mShownAmount{};
		float mStartAmount{};
		// 슬라이드 경과 시간(초)
		float mSlideElapsed{};
		// 지금 향하는 쪽
		bool mShowTarget{};
		// 레벨 시작 연출을 기다리는 중
		bool mIntroPending{true};
		// 화면 전환이 끝난 뒤 지난 시간(초)와 올라오기까지 기다릴 시간(초)
		float mIntroWaited{};
		float mIntroDelay{0.3f};
	};
}
