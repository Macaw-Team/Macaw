#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/UI/UUserWidget.h"

#include "UCutsceneSubtitleWidget.generated.h"

namespace Engine {
	class UCanvasPanel;
	class UImage;
	class UTextBlock;

	// 컷씬에서 군중이 하는 말을 화면 아래에 띄우는 말풍선 느낌의 자막 위젯
	// 둥근 반투명 상자 위에 글자가 타자기처럼 나타나고, 상자 위에는 말풍선 꼬리 역할을 하는 작은 동그라미 둘이 붙는다
	// Show를 부르면 아래에서 살짝 올라오며 나타나고, Hide를 부르면 흐려지며 사라진다. 사라진 뒤에는 접혀(Collapsed) 그려지지 않는다
	UCLASS()
	class UCutsceneSubtitleWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UCutsceneSubtitleWidget();
		~UCutsceneSubtitleWidget() override;

	public:
		void NativeConstruct() override;
		void NativeTick(float DeltaTime) override;

		// 자막을 띄운다. 이미 보이는 중이면 새 글로 바꿔 처음부터 다시 띄운다
		// Speech가 참이면 말풍선 꼬리를 달고 글자를 타자기처럼 띄우며, 거짓이면 꼬리 없이 글을 바로 띄운다(안내 문구용)
		void Show(const Core::FString& Text, bool Speech = true);
		// 사라지는 연출을 시작한다. 보이지 않으면 아무것도 하지 않는다
		void Hide();

	private:
		enum class EState : Uint8 {
			Hidden,
			Showing,
			Hiding
		};

		void BuildWidgetTree();
		// 연출 진행값에 맞게 글자 수, 위치, 불투명도를 정한다
		void ApplyLayout();

	private:
		// 아래 포인터는 mRootCanvas 트리가 소유하는 자식이며 위젯과 수명을 함께한다
		Engine::UCanvasPanel* mRootCanvas{};
		// 상자와 꼬리와 글자를 묶은 패널. 위치와 불투명도를 이 패널에 준다
		Engine::UCanvasPanel* mGroup{};
		Engine::UTextBlock* mText{};
		// 말풍선 꼬리 동그라미
		Core::TArray<Engine::UImage*> mTails{};
		bool mSpeech{true};

		Core::FString mFullText{};
		EState mState{EState::Hidden};
		// 등장 후 경과 시간(초)
		float mShowElapsed{};
		// 사라지는 연출 경과 시간(초)
		float mHideElapsed{};
	};
}
