#include "Engine/Week15/UCutsceneSubtitleWidget.h"

#include "Core/Knob.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UI/UTextBlock.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Engine {
	namespace {
		// 상자 크기와 글자 크기(세로 1440 기준 논리 px. HUD가 실제 화면 높이에 맞춰 키운다)
		constexpr float BubbleWidth{1300.0f};
		constexpr float BubbleHeight{150.0f};
		constexpr float BubbleCornerRadius{56.0f};
		constexpr float BubbleOutlineThickness{3.0f};
		constexpr float FontSize{58.0f};

		// 말풍선 꼬리 동그라미: 상자 위쪽 중앙에서 위로 올라가며 작아진다. (지름, 상자 위쪽에서 동그라미 아래쪽까지의 간격)
		constexpr float TailLargeSize{30.0f};
		constexpr float TailLargeGap{8.0f};
		constexpr float TailSmallSize{18.0f};
		constexpr float TailSmallGap{46.0f};

		// 등장 때 아래에서 올라오는 거리와 연출 길이(초)
		constexpr float SlideDistance{36.0f};
		constexpr float FadeInSeconds{0.3f};
		constexpr float FadeOutSeconds{0.35f};

		const FVector4 BubbleColor{0.06f, 0.07f, 0.1f, 0.82f};
		const FVector4 OutlineColor{1.0f, 1.0f, 1.0f, 0.4f};
		const FVector4 TextColor{1.0f, 1.0f, 1.0f, 1.0f};

		constexpr float MaxStepSeconds{1.0f / 30.0f};

		// UTF-8 문자열에서 앞의 CharCount글자까지의 바이트 길이
		Uint64 ByteLengthOfChars(const Core::FString& Text, Uint32 CharCount) {
			Uint64 Index{};

			for (Uint32 Counted{}; Counted < CharCount && Index < Text.size(); ++Counted) {
				++Index;

				while (Index < Text.size() && (static_cast<unsigned char>(Text[Index]) & 0xC0) == 0x80) {
					++Index;
				}
			}

			return Index;
		}

		float EaseOutCubic(float Alpha) {
			const float Inverse{1.0f - std::clamp(Alpha, 0.0f, 1.0f)};

			return 1.0f - Inverse * Inverse * Inverse;
		}

		float Progress(float Elapsed, float Duration) {
			return Duration > 0.0f ? std::clamp(Elapsed / Duration, 0.0f, 1.0f) : 1.0f;
		}

		void PlaceBottomCenter(Engine::UWidget& Widget, float OffsetY, float Width, float Height) {
			Widget.SetAnchors({0.5f, 1.0f}, {0.5f, 1.0f});
			Widget.SetAlignment({0.5f, 1.0f});
			Widget.SetOffsets(0.0f, OffsetY, Width, Height);
		}

		// KNOB: 자막 상자 아래쪽과 화면 아래 끝 사이 간격(논리 px). 확정되면 상수로 굳힌다
		float BottomMargin() {
			static Core::TKnob<float> Knob{"Subtitle.BottomMargin", 110.0f, 0.0f, 400.0f};

			return Knob.Get();
		}

		// KNOB: 글자가 나타나는 속도(초당 글자 수). 확정되면 상수로 굳힌다
		float CharsPerSecond() {
			static Core::TKnob<float> Knob{"Subtitle.CharsPerSecond", 14.0f, 1.0f, 60.0f};

			return Knob.Get();
		}

		Engine::UImage* AddImage(Engine::UCanvasPanel& Canvas, const char* Name) {
			std::unique_ptr<Engine::UImage> Image{CoreUObject::NewObject<Engine::UImage>()};
			Image->SetName(Name);
			Image->SetVisibility(Engine::ESlateVisibility::HitTestInvisible);
			Engine::UImage* Raw{Image.get()};
			Canvas.AddChild(std::move(Image));

			return Raw;
		}
	}

	UCutsceneSubtitleWidget::UCutsceneSubtitleWidget() = default;

	UCutsceneSubtitleWidget::~UCutsceneSubtitleWidget() = default;

	void UCutsceneSubtitleWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}

		// 부르기 전까지는 보이지 않는다
		if (mState == EState::Hidden) {
			SetVisibility(Engine::ESlateVisibility::Collapsed);
		}
	}

	void UCutsceneSubtitleWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxStepSeconds) : 0.0f};

		switch (mState) {
			case EState::Hidden:
				return;

			case EState::Showing:
				mShowElapsed += Step;
				break;

			case EState::Hiding:
				mHideElapsed += Step;

				if (mHideElapsed >= FadeOutSeconds) {
					mState = EState::Hidden;
					SetVisibility(Engine::ESlateVisibility::Collapsed);

					return;
				}
				break;
		}

		ApplyLayout();
	}

	void UCutsceneSubtitleWidget::Show(const Core::FString& Text, bool Speech) {
		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}

		mFullText = Text;
		mSpeech = Speech;
		mState = EState::Showing;
		mShowElapsed = 0.0f;
		mHideElapsed = 0.0f;
		SetVisibility(Engine::ESlateVisibility::HitTestInvisible);
		ApplyLayout();
	}

	void UCutsceneSubtitleWidget::Hide() {
		if (mState != EState::Showing) {
			return;
		}

		mState = EState::Hiding;
		mHideElapsed = 0.0f;
	}

	void UCutsceneSubtitleWidget::BuildWidgetTree() {
		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("CutsceneSubtitleCanvas");
		Canvas->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Canvas->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		// 상자와 꼬리와 글자는 화면 아래 중앙에 두는 한 패널에 담는다. 패널 아래 끝이 상자 아래 끝이다
		const float GroupHeight{BubbleHeight + TailSmallGap + TailSmallSize};
		std::unique_ptr<Engine::UCanvasPanel> Group{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Group->SetName("CutsceneSubtitleGroup");
		Group->SetVisibility(Engine::ESlateVisibility::HitTestInvisible);
		PlaceBottomCenter(*Group, -BottomMargin(), BubbleWidth, GroupHeight);
		mGroup = Group.get();
		mRootCanvas->AddChild(std::move(Group));

		Engine::UImage* Bubble{AddImage(*mGroup, "CutsceneSubtitleBubble")};
		Bubble->SetColorAndOpacity(BubbleColor);
		Bubble->SetCornerRadius(BubbleCornerRadius);
		Bubble->SetOutlineThickness(BubbleOutlineThickness);
		Bubble->SetOutlineColor(OutlineColor);
		PlaceBottomCenter(*Bubble, 0.0f, BubbleWidth, BubbleHeight);

		const struct {
			const char* mName;
			float mSize;
			float mGap;
		} Tails[]{{"CutsceneSubtitleTailLarge", TailLargeSize, TailLargeGap}, {"CutsceneSubtitleTailSmall", TailSmallSize, TailSmallGap}};

		for (const auto& Tail : Tails) {
			Engine::UImage* Dot{AddImage(*mGroup, Tail.mName)};
			Dot->SetColorAndOpacity(BubbleColor);
			Dot->SetCornerRadius(Tail.mSize);
			Dot->SetOutlineThickness(BubbleOutlineThickness);
			Dot->SetOutlineColor(OutlineColor);
			mTails.push_back(Dot);
			// 패널 위쪽에서부터 둔다: 작은 동그라미가 가장 위다
			Dot->SetAnchors({0.5f, 0.0f}, {0.5f, 0.0f});
			Dot->SetAlignment({0.5f, 0.0f});
			Dot->SetOffsets(0.0f, GroupHeight - BubbleHeight - Tail.mGap - Tail.mSize, Tail.mSize, Tail.mSize);
		}

		std::unique_ptr<Engine::UTextBlock> Text{CoreUObject::NewObject<Engine::UTextBlock>()};
		Text->SetName("CutsceneSubtitleText");
		Text->SetVisibility(Engine::ESlateVisibility::HitTestInvisible);
		Text->SetFontSize(FontSize);
		Text->SetColorAndOpacity(TextColor);
		Text->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Center);
		Text->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
		PlaceBottomCenter(*Text, 0.0f, BubbleWidth, BubbleHeight);
		mText = Text.get();
		mGroup->AddChild(std::move(Text));
	}

	void UCutsceneSubtitleWidget::ApplyLayout() {
		if (mGroup == nullptr || mText == nullptr) {
			return;
		}

		const float ShowAlpha{EaseOutCubic(Progress(mShowElapsed, FadeInSeconds))};
		const float HideAlpha{mState == EState::Hiding ? Progress(mHideElapsed, FadeOutSeconds) : 0.0f};

		// 글자는 등장 연출이 끝날 즈음부터 한 글자씩 나타난다
		const float TypingElapsed{std::max(mShowElapsed - FadeInSeconds * 0.5f, 0.0f)};
		const Uint32 Chars{static_cast<Uint32>(TypingElapsed * CharsPerSecond())};
		mText->SetText(mSpeech ? mFullText.substr(0, ByteLengthOfChars(mFullText, Chars)) : mFullText);

		for (Engine::UImage* Tail : mTails) {
			Tail->SetVisibility(mSpeech ? Engine::ESlateVisibility::HitTestInvisible : Engine::ESlateVisibility::Collapsed);
		}

		const float GroupHeight{BubbleHeight + TailSmallGap + TailSmallSize};
		mGroup->SetOffsets(0.0f, -BottomMargin() + SlideDistance * (1.0f - ShowAlpha), BubbleWidth, GroupHeight);
		mGroup->SetRenderOpacity(ShowAlpha * (1.0f - HideAlpha));
	}
}
