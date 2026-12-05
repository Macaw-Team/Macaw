#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/UI/UUserWidget.h"

#include "UFastForwardIndicatorWidget.generated.h"

namespace Engine {
	class UCanvasPanel;
	class UImage;

	// 배속 중일 때 화면 아래 가운데, 조작법 띠 위에 빨리감기 아이콘을 띄우는 위젯(표시 전용)
	// 켜고 끌 때 짧게 나타나고 사라진다. 배속 여부는 HUD가 매 Tick SetActive로 넘긴다
	UCLASS()
	class UFastForwardIndicatorWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UFastForwardIndicatorWidget();
		~UFastForwardIndicatorWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;

		void SetActive(bool Active);

	private:
		void BuildWidgetTree();
		void ApplyLayout();

	private:
		// 아래 포인터는 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		Engine::UImage* mIcon{};

		bool mActive{};
		// 보이는 정도(0 = 숨김, 1 = 다 보임)
		float mShownAmount{};
	};
}
