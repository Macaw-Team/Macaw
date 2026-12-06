#pragma once

#include "Core/Math/FVector4.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/UI/UUserWidget.h"

#include "UStageClearBannerWidget.generated.h"

namespace Asset {
	class UTexture2D;
}

namespace Engine {
	class UCanvasPanel;
	class UImage;
	class UTextBlock;
	enum class EVipStatus : Uint8;

	// 스테이지 클리어 때 화면 중앙에 크게 "STAGE COMPLETED"를 띄우는 위젯
	// 제목 아래에 이번 판의 구출·추락 인원과 VIP마다 생존 여부를 조금 늦게 띄운다(용암이 차오르기를 기다리는 동안은 계속 갱신하고, 그 뒤의 값으로 고정)
	// HUD에 추가되면 살짝 큰 크기에서 제 크기로 줄어들며 나타나고, Dismiss를 부르면 흐려지며 사라진다
	// 사라진 뒤에는 접혀(Collapsed) 그려지지 않으며 HUD가 계속 소유한다(다음 스테이지로 가며 월드와 함께 정리된다)
	UCLASS()
	class UStageClearBannerWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UStageClearBannerWidget();
		~UStageClearBannerWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;

		// 사라지는 연출을 시작한다. 이미 사라지는 중이면 아무것도 하지 않는다
		void Dismiss();

	private:
		enum class EState : Uint8 {
			Showing,
			Hiding,
			Hidden
		};

		void BuildWidgetTree();
		// 연출 진행값에 맞게 글자 크기와 불투명도를 정한다
		void ApplyLayout();
		// 군중과 VIP 기록을 읽어 결과 패널을 만들거나 갱신한다. HUD·월드를 아직 못 얻으면 아무것도 하지 않는다
		// 용암을 기다리지 않을 때 읽은 값이 최종 결과다
		void RefreshResults();
		// 사람 모양 동그라미 아이콘을 Panel에 넣는다. 구출은 초록, 추락(사망)은 X 표시, 대기는 회색이다
		// Portrait가 있으면 사람 모양 대신 그 사진을 PortraitUVRect만큼 잘라 동그라미 안에 넣는다
		void AddPersonIcon(Engine::UCanvasPanel& Panel, float CenterX, float CenterY, float Size, Engine::EVipStatus Status,
			Asset::UTexture2D* Portrait = nullptr, const FVector4& PortraitUVRect = FVector4{0.0f, 0.0f, 1.0f, 1.0f}) const;

	private:
		// 아래 포인터는 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		Engine::UTextBlock* mTitle{};
		// 구출·추락·VIP 결과를 담는 패널. 결과를 만든 뒤에만 있다
		Engine::UCanvasPanel* mResults{};
		// mResults의 자식
		Engine::UTextBlock* mSavedCount{};
		Engine::UTextBlock* mFellCount{};
		// 지금 패널에 그린 VIP 상태. 달라지면 패널을 다시 만든다
		Core::TArray<Engine::EVipStatus> mShownVipStatuses{};
		bool mResultsFinal{};

		EState mState{EState::Showing};
		// 등장 연출 경과 시간(초)
		float mShowElapsed{};
		// 사라지는 연출 경과 시간(초)
		float mHideElapsed{};
	};
}
