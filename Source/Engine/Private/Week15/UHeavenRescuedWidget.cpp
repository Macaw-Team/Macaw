#include "Engine/Week15/UHeavenRescuedWidget.h"

#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UI/UTextBlock.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace Engine {
	namespace {
		// 크기와 색은 게임 중 구출/추락 카운터(UCrowdCounterWidget)의 구출 줄과 맞춘다(세로 1440 기준 논리 px)
		constexpr float ScreenMargin{32.0f};
		constexpr float PanelWidth{236.0f};
		constexpr float PanelPaddingX{16.0f};
		constexpr float PanelPaddingY{11.0f};
		constexpr float PanelCornerRadius{16.0f};
		constexpr float RowHeight{34.0f};
		constexpr float PanelHeight{PanelPaddingY * 2.0f + RowHeight};

		constexpr float IconSize{32.0f};
		constexpr float IconOutline{3.0f};
		constexpr float GlowSize{44.0f};
		constexpr float HeadSize{7.0f};
		constexpr float HeadTop{10.0f};
		constexpr float BodyWidth{13.5f};
		constexpr float BodyHeight{6.5f};
		constexpr float BodyTop{18.0f};

		constexpr float LabelGap{11.0f};
		constexpr float LabelWidth{70.0f};
		constexpr float LabelFontSize{16.0f};
		constexpr float CountFontSize{27.0f};

		// 나타나는 시간(초). 긴 첫 프레임이 연출을 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float FadeSeconds{0.5f};
		constexpr float MaxStepSeconds{1.0f / 30.0f};

		const FVector4 PanelColor{0.071f, 0.082f, 0.11f, 0.78f};
		const FVector4 LabelColor{0.788f, 0.816f, 0.863f, 1.0f};
		const FVector4 CircleColor{0.302f, 1.0f, 0.486f, 1.0f};
		const FVector4 OutlineColor{0.722f, 1.0f, 0.796f, 1.0f};
		const FVector4 GlowColor{0.302f, 1.0f, 0.486f, 0.3f};
		const FVector4 PersonColor{0.059f, 0.239f, 0.118f, 1.0f};
		const FVector4 CountColor{0.427f, 1.0f, 0.573f, 1.0f};

		// 로고가 다 찬 뒤 화면 아래 가운데 안내 글자
		constexpr float HintFontSize{26.0f};
		constexpr float HintWidth{600.0f};
		constexpr float HintHeight{40.0f};
		constexpr float HintBottom{-90.0f};
		constexpr float HintFadeSeconds{0.8f};
		const FVector4 HintColor{1.0f, 0.96f, 0.86f, 1.0f};

		void PlaceAt(Engine::UWidget& Widget, float Left, float Top, float Width, float Height) {
			Widget.SetAnchors({0.0f, 0.0f}, {0.0f, 0.0f});
			Widget.SetOffsets(Left, Top, Width, Height);
		}

		std::unique_ptr<Engine::UImage> MakeShape(const char* Name, const FVector4& Color, float CornerRadius) {
			std::unique_ptr<Engine::UImage> Shape{CoreUObject::NewObject<Engine::UImage>()};
			Shape->SetName(Name);
			Shape->SetColorAndOpacity(Color);
			Shape->SetCornerRadius(CornerRadius);

			return Shape;
		}

		std::unique_ptr<Engine::UTextBlock> MakeText(const char* Name, const Core::FString& Text, float FontSize, const FVector4& Color, Engine::EWidgetHorizontalAlignment Alignment) {
			std::unique_ptr<Engine::UTextBlock> Block{CoreUObject::NewObject<Engine::UTextBlock>()};
			Block->SetName(Name);
			Block->SetText(Text);
			Block->SetFontSize(FontSize);
			Block->SetColorAndOpacity(Color);
			Block->SetHorizontalAlignment(Alignment);
			Block->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);

			return Block;
		}

		// 1234567 → "1,234,567명"
		Core::FString FormatCount(Uint32 Count) {
			std::string Digits{std::to_string(Count)};

			for (Int32 Index{static_cast<Int32>(Digits.size()) - 3}; Index > 0; Index -= 3) {
				Digits.insert(static_cast<std::size_t>(Index), ",");
			}

			return Core::FString{Digits + "명"};
		}
	}

	UHeavenRescuedWidget::UHeavenRescuedWidget() = default;

	UHeavenRescuedWidget::~UHeavenRescuedWidget() = default;

	void UHeavenRescuedWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}
	}

	void UHeavenRescuedWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		if (mCountText != nullptr && mCount != mShownCount) {
			mCountText->SetText(FormatCount(mCount));
			mShownCount = mCount;
		}

		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxStepSeconds) : 0.0f};
		mShownAmount = std::min(mShownAmount + (FadeSeconds > 0.0f ? Step / FadeSeconds : 1.0f), 1.0f);

		if (mRootCanvas != nullptr) {
			mRootCanvas->SetRenderOpacity(mShownAmount);
		}

		// 안내 글자는 나타난 뒤 천천히 숨 쉬듯 진해졌다 옅어진다
		if (mHintText != nullptr && mHintVisible) {
			mHintAmount = std::min(mHintAmount + Step / HintFadeSeconds, 1.0f);
			mHintTime += Step;
			const float Breath{0.75f + 0.25f * std::cos(mHintTime * 2.5f)};
			mHintText->SetRenderOpacity(mHintAmount * Breath);
		}
	}

	void UHeavenRescuedWidget::ShowReturnHint() {
		mHintVisible = true;
	}

	void UHeavenRescuedWidget::SetCount(Uint32 Count) {
		mCount = Count;
	}

	void UHeavenRescuedWidget::BuildWidgetTree() {
		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("HeavenRescuedCanvas");
		Canvas->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Canvas->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		Canvas->SetRenderOpacity(0.0f);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		std::unique_ptr<Engine::UImage> Panel{MakeShape("HeavenRescuedPanel", PanelColor, PanelCornerRadius)};
		PlaceAt(*Panel, ScreenMargin, ScreenMargin, PanelWidth, PanelHeight);
		mRootCanvas->AddChild(std::move(Panel));

		const float Top{ScreenMargin + PanelPaddingY};
		const float IconLeft{ScreenMargin + PanelPaddingX};
		const float IconTop{Top + (RowHeight - IconSize) * 0.5f};
		const float IconCenterX{IconLeft + IconSize * 0.5f};
		const float IconCenterY{IconTop + IconSize * 0.5f};

		// 빛나는 초록 원 안의 사람 모양(게임 중 구출 아이콘과 같다)
		std::unique_ptr<Engine::UImage> Glow{MakeShape("HeavenRescuedGlow", GlowColor, GlowSize * 0.5f)};
		PlaceAt(*Glow, IconCenterX - GlowSize * 0.5f, IconCenterY - GlowSize * 0.5f, GlowSize, GlowSize);
		mRootCanvas->AddChild(std::move(Glow));

		std::unique_ptr<Engine::UImage> Circle{MakeShape("HeavenRescuedIcon", CircleColor, IconSize * 0.5f)};
		Circle->SetOutlineThickness(IconOutline);
		Circle->SetOutlineColor(OutlineColor);
		PlaceAt(*Circle, IconLeft, IconTop, IconSize, IconSize);
		mRootCanvas->AddChild(std::move(Circle));

		std::unique_ptr<Engine::UImage> Head{MakeShape("HeavenRescuedHead", PersonColor, HeadSize * 0.5f)};
		PlaceAt(*Head, IconCenterX - HeadSize * 0.5f, IconTop + HeadTop, HeadSize, HeadSize);
		mRootCanvas->AddChild(std::move(Head));

		std::unique_ptr<Engine::UImage> Body{MakeShape("HeavenRescuedBody", PersonColor, BodyHeight)};
		PlaceAt(*Body, IconCenterX - BodyWidth * 0.5f, IconTop + BodyTop, BodyWidth, BodyHeight);
		mRootCanvas->AddChild(std::move(Body));

		const float LabelLeft{IconLeft + IconSize + LabelGap};

		std::unique_ptr<Engine::UTextBlock> Label{MakeText("HeavenRescuedLabel", "구출", LabelFontSize, LabelColor, Engine::EWidgetHorizontalAlignment::Left)};
		PlaceAt(*Label, LabelLeft, Top, LabelWidth, RowHeight);
		mRootCanvas->AddChild(std::move(Label));

		// 숫자는 패널 오른쪽 안쪽 끝에 맞춘다
		const float CountRight{ScreenMargin + PanelWidth - PanelPaddingX};

		std::unique_ptr<Engine::UTextBlock> Count{MakeText("HeavenRescuedCount", FormatCount(0), CountFontSize, CountColor, Engine::EWidgetHorizontalAlignment::Right)};
		PlaceAt(*Count, LabelLeft, Top, CountRight - LabelLeft, RowHeight);
		mCountText = Count.get();
		mRootCanvas->AddChild(std::move(Count));

		std::unique_ptr<Engine::UTextBlock> Hint{MakeText("HeavenReturnHint", "클릭하여 처음으로", HintFontSize, HintColor, Engine::EWidgetHorizontalAlignment::Center)};
		Hint->SetAnchors({0.5f, 1.0f}, {0.5f, 1.0f});
		Hint->SetAlignment({0.5f, 1.0f});
		Hint->SetOffsets(0.0f, HintBottom, HintWidth, HintHeight);
		Hint->SetRenderOpacity(0.0f);
		mHintText = Hint.get();
		mRootCanvas->AddChild(std::move(Hint));
	}
}
