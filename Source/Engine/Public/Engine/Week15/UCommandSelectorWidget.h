#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/GameLogic/EEscapeCommand.h"
#include "Engine/UI/UUserWidget.h"

#include "UCommandSelectorWidget.generated.h"

namespace Engine {
	class UCanvasPanel;
	class UImage;
	class UTextBlock;

	// 화면 위 가운데에 놓을 수 있는 명령 아이콘과 이름을 늘어놓는 인게임 위젯(표시 전용)
	// 플레이어 캐릭터가 고른 명령은 크고 진하게, 나머지는 작고 투명하게 보이며 선택이 바뀌면 부드럽게 전환한다
	// 플레이어 폰이 AEscapeCharacter 가 아니면 보이지 않는다
	UCLASS()
	class UCommandSelectorWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UCommandSelectorWidget();
		~UCommandSelectorWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;

	private:
		static constexpr Int32 EntryCount{3};

		void BuildWidgetTree();
		// 플레이어 캐릭터가 고른 명령. 캐릭터가 없으면 None
		Engine::EEscapeCommand FindSelectedCommand() const;
		// 선택이 바뀌었으면 지금 모습에서 새 목표로 전환을 시작한다
		void UpdateSelection(Engine::EEscapeCommand Selected, float DeltaTime);
		// 항목별 선택 정도에 맞게 아이콘 크기·불투명도와 글자 위치를 정한다
		void ApplyLayout();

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
	};
}
