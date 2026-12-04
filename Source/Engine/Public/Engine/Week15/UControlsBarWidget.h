#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/UI/UUserWidget.h"

#include "UControlsBarWidget.generated.h"

namespace Engine {
	class UCanvasPanel;
	class UImage;
	class UTextBlock;

	// 조작법 항목 하나의 아이콘 줄들과 설명 글자이며 포인터는 위젯 트리가 소유한다
	struct FControlPromptWidgets {
		Core::TArray<Core::TArray<Engine::UImage*>> mIconRows{};
		Engine::UTextBlock* mLabel{};
	};

	// 화면 아래 검은 띠에 조작 아이콘과 설명을 가로로 늘어놓는 인게임 위젯
	UCLASS()
	class UControlsBarWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UControlsBarWidget();
		~UControlsBarWidget() override;

	public:
		void NativeConstruct() override;

	private:
		void BuildWidgetTree();
		// 띠, 아이콘, 글자 위치·크기를 레이아웃 값으로 배치
		void ApplyLayout();

	private:
		// 아래 포인터는 모두 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		Engine::UImage* mBarBackground{};
		Core::TArray<Engine::FControlPromptWidgets> mPrompts{};
	};
}
