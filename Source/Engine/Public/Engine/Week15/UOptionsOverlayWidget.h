#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/UI/UUserWidget.h"

#include "UOptionsOverlayWidget.generated.h"

namespace Asset {
	class UTexture2D;
}

namespace Engine {
	class UAudioSubsystem;
	class UBackgroundBlur;
	class UButton;
	class UCanvasPanel;
	class UImage;
	class USlider;
	class UTextBlock;
	class UUISettingsSubsystem;

	// 화면을 흐리고 가운데 패널에 설정을 보이는 옵션 오버레이
	// 마스터 볼륨 슬라이더·음소거 토글(오디오 서브시스템에 바로 반영)과 UI 크기 슬라이더가 있다
	// UI 크기는 75·100·125% 세 단계로 맞춰지며, 끄는 중에 화면이 바뀌지 않도록 손을 뗄 때 반영한다
	// 등장: 배경이 깔린 뒤 패널이 커지며 나타난다. 닫기(Esc·Back)는 등장 연출을 거꾸로 되돌린 뒤 숨긴다
	// 닫혀도 HUD에서 빠지지 않고 숨기만 하므로 Open으로 다시 띄운다
	UCLASS()
	class UOptionsOverlayWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UOptionsOverlayWidget();
		~UOptionsOverlayWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;
		// 떠 있는 동안에는 아래 위젯으로 클릭이 새지 않게 막는다
		bool HandlePointerDown(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) override;

		// 등장 연출부터 보인다. 이미 떠 있으면 아무것도 하지 않는다
		void Open();

		// 등장 연출부터 닫기 연출이 끝날 때까지 true
		bool IsOpen() const;

	private:
		enum class EState : Uint8 {
			Closed,
			Opening,
			Open,
			Closing
		};

		void BuildWidgetTree();
		void LoadIcons();

		void UpdateAnimation(float DeltaTime);
		// 연출 경과 시간에 맞게 배경 불투명도와 패널 내용의 위치·크기·불투명도를 정한다
		void ApplyLayout();
		void UpdateHover(float DeltaTime);
		// 다 열렸을 때만 버튼·슬라이더를 누를 수 있게 한다
		void UpdateHitTest();
		void HandleInput();

		void BeginClose();
		void FinishClose();
		// 지금 설정을 파일에 기록한다. 닫기를 시작할 때 부른다
		void SaveSettings() const;

		// 오디오 서브시스템의 값으로 슬라이더·숫자·아이콘을 맞춘다
		void SyncFromAudio();
		void RefreshVolumeDisplay();
		// UI 설정 서브시스템의 값으로 UI 크기 슬라이더·숫자를 맞춘다
		void SyncFromUISettings();
		// 슬라이더 위치를 가장 가까운 단계에 맞추고 숫자를 갱신한다
		void SnapScaleSlider();

		Engine::UAudioSubsystem* GetAudio() const;
		Engine::UUISettingsSubsystem* GetUISettings() const;

		void HandleVolumeChanged(float Value);
		void HandleMuteClicked();
		void HandleScaleChanged(float Value);
		void HandleScaleDragEnded();
		void HandleBackClicked();

	private:
		// 아래 포인터는 모두 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		Engine::UBackgroundBlur* mBlur{};
		Engine::UImage* mDim{};
		// 패널과 그 안의 항목을 담는 캔버스. 불투명도를 한 번에 정한다
		Engine::UCanvasPanel* mContent{};
		Engine::UImage* mPanel{};
		Engine::UTextBlock* mTitle{};
		Engine::UTextBlock* mVolumeLabel{};
		Engine::USlider* mVolumeSlider{};
		Engine::UTextBlock* mVolumeNumber{};
		Engine::UButton* mMuteButton{};
		Engine::UImage* mMuteIcon{};
		Engine::UTextBlock* mScaleLabel{};
		Engine::USlider* mScaleSlider{};
		Engine::UTextBlock* mScaleNumber{};
		Engine::UButton* mBackButton{};
		Engine::UTextBlock* mBackLabel{};

		CoreUObject::TObjectRef<Asset::UTexture2D> mSpeakerTexture{};
		CoreUObject::TObjectRef<Asset::UTexture2D> mSpeakerMutedTexture{};

		// 호버 목표와 0~1 전환 진행값(Back 버튼, 음소거 버튼)
		bool mBackHoverTarget{};
		float mBackHoverProgress{};
		bool mMuteHoverTarget{};
		float mMuteHoverProgress{};

		EState mState{EState::Closed};
		// 연출 경과 시간(초). 여는 중에는 늘고 닫는 중에는 줄어든다
		float mElapsed{};
		// 띄운 프레임의 입력(띄우게 한 클릭·키)을 다시 처리하지 않도록 첫 Tick은 입력을 건너뛴다
		bool mInputReady{};
	};
}
