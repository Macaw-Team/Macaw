#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/UI/UUserWidget.h"

#include "UStageFailedWidget.generated.h"

namespace Engine {
	class UBackgroundBlur;
	class UButton;
	class UCanvasPanel;
	class UImage;
	class UTextBlock;

	// 스테이지 실패 때 화면을 붉게 흐리고 가운데에 크게 "FAILED"와 "실패" 안내, 그 아래 RETRY 버튼을 띄우는 위젯
	// UStageFailSubsystem이 플레이어가 다 탄 뒤 HUD에 붙인다. 버튼(또는 R·Enter·Space)은 서브시스템의 RetryStage로 같은 스테이지를 다시 연다
	// 제목은 살짝 큰 크기에서 제 크기로 줄어들며 나타나고, 글과 버튼은 조금 늦게 나타난다. 다 나타나기 전에는 버튼을 누를 수 없다
	UCLASS()
	class UStageFailedWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UStageFailedWidget();
		~UStageFailedWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;
		bool HandlePointerDown(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) override;

		// 등장 연출이 끝나 RETRY를 받을 수 있는지 여부
		bool IsInteractive() const;

		// "실패" 아래 안내 문구를 바꾼다(기본: 용암). 화면을 띄운 뒤에 불러도 된다
		void SetSubtitle(const Core::FString& Text);

	private:
		void BuildWidgetTree();
		// 연출 진행값에 맞게 흐림·글자 크기·불투명도·버튼 호버를 정한다
		void ApplyLayout(float DeltaTime);
		void HandleRetryClicked();

	private:
		// 아래 포인터는 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		Engine::UBackgroundBlur* mBlur{};
		Engine::UImage* mDim{};
		Engine::UTextBlock* mTitle{};
		Engine::UTextBlock* mSubtitle{};
		Engine::UButton* mRetryButton{};
		Engine::UTextBlock* mRetryLabel{};
		Engine::UTextBlock* mHint{};
		// 안내 문구. 비어 있으면 기본 문구
		Core::FString mSubtitleText{};

		// 등장 연출 경과 시간(초)
		float mElapsed{};
		// 버튼 호버 목표와 0~1 전환 진행값
		bool mHoverTarget{};
		float mHoverProgress{};
		// 한 번 누르면 전환이 시작되므로 다시 받지 않는다
		bool mRetryRequested{};
	};
}
