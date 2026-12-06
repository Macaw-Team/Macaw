#pragma once

#include "Core/Math/FVector4.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/UI/UUserWidget.h"

#include "UPlayerLivesWidget.generated.h"

namespace Asset {
	class UTexture2D;
}

namespace Engine {
	class UCanvasPanel;
	class UImage;

	// 화면 왼쪽 위 구출/추락 카운터 오른쪽에 남은 목숨을 개 얼굴 아이콘(Content/UI/Icons/T_PupLife.png, 잃으면 T_PupLifeLost.png)으로 띄우는 인게임 위젯(표시 전용)
	// 목숨 수는 UStageFailSubsystem 에서 매 Tick 읽어 바뀌었을 때만 고친다. 잃은 목숨의 아이콘은 흑백이 된다
	// SetShouldShow 로 흐려지며 숨기고 다시 나타낸다
	UCLASS()
	class UPlayerLivesWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UPlayerLivesWidget();
		~UPlayerLivesWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;

		// 보일지 숨길지 정한다. 바뀌면 짧게 흐려지거나 진해진다
		void SetShouldShow(bool ShouldShow);

	private:
		void BuildWidgetTree();
		// Index번째 개 얼굴 아이콘을 만든다
		void BuildIcon(Index_t Index);
		// 남은 목숨을 읽어 바뀐 아이콘만 흑백/컬러로 고친다
		void UpdateLives();
		void SetIconGray(Index_t Index, bool Gray);
		void UpdateFade(float DeltaTime);

	private:
		// 아래 포인터는 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		Core::TArray<Engine::UImage*> mIcons{};
		// 컬러 아이콘과 흑백 아이콘. 못 불러오면 nullptr 이며 그때는 색 원으로 대신한다
		CoreUObject::TObjectRef<Asset::UTexture2D> mLifeTexture{};
		CoreUObject::TObjectRef<Asset::UTexture2D> mLostTexture{};

		// 마지막으로 아이콘에 반영한 남은 목숨. 처음에는 반드시 고치도록 닿을 수 없는 값으로 둔다
		Int32 mShownLives{-1};

		bool mShouldShow{true};
		// 0이면 완전히 숨음, 1이면 완전히 보임
		float mShownAmount{1.0f};
	};
}
