#include "Engine/Week15/UCrowdCounterWidget.h"

#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/AHUD.h"
#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UI/UTextBlock.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/UStageClearSubsystem.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace Engine {
	namespace {
		// 크기 값은 모두 세로 1440 기준 논리 px(디자인 시안 1074 높이를 약 1.34배)
		// 화면 왼쪽·위 끝에서 패널까지의 간격
		constexpr float ScreenMargin{32.0f};
		constexpr float PanelWidth{188.0f};
		constexpr float PanelPaddingX{16.0f};
		constexpr float PanelPaddingY{11.0f};
		constexpr float PanelCornerRadius{16.0f};
		// 한 줄 높이와 두 줄 사이 간격(가운데에 구분선)
		constexpr float RowHeight{34.0f};
		constexpr float RowGap{17.0f};
		constexpr float PanelHeight{PanelPaddingY * 2.0f + RowHeight * 2.0f + RowGap};

		// 상태 아이콘 원 지름과 외곽선 두께, 구출 아이콘 뒤 빛 번짐 지름
		constexpr float IconSize{32.0f};
		constexpr float IconOutline{3.0f};
		constexpr float GlowSize{44.0f};
		// 아이콘 원 안 사람 모양(머리 원, 둥근 몸통). 아이콘 원 왼쪽 위 기준
		constexpr float HeadSize{7.0f};
		constexpr float HeadTop{10.0f};
		constexpr float BodyWidth{13.5f};
		constexpr float BodyHeight{6.5f};
		constexpr float BodyTop{18.0f};
		// 추락 아이콘 위에 겹치는 X 글자 크기
		constexpr float CrossFontSize{30.0f};

		// 아이콘과 이름 사이 간격, 이름 칸 폭과 글자 크기, 숫자 글자 크기
		constexpr float LabelGap{11.0f};
		constexpr float LabelWidth{70.0f};
		constexpr float LabelFontSize{16.0f};
		constexpr float CountFontSize{27.0f};

		// 숨기고 나타나는 시간(초)
		constexpr float FadeSeconds{0.2f};
		// 첫 프레임처럼 긴 프레임이 연출을 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float MaxStepSeconds{1.0f / 30.0f};

		const FVector4 PanelColor{0.071f, 0.082f, 0.11f, 0.78f};
		const FVector4 DividerColor{1.0f, 1.0f, 1.0f, 0.1f};
		const FVector4 LabelColor{0.788f, 0.816f, 0.863f, 1.0f};

		const FVector4 SavedCircleColor{0.302f, 1.0f, 0.486f, 1.0f};
		const FVector4 SavedOutlineColor{0.722f, 1.0f, 0.796f, 1.0f};
		const FVector4 SavedGlowColor{0.302f, 1.0f, 0.486f, 0.3f};
		const FVector4 SavedPersonColor{0.059f, 0.239f, 0.118f, 1.0f};
		const FVector4 SavedCountColor{0.427f, 1.0f, 0.573f, 1.0f};

		const FVector4 FellCircleColor{0.227f, 0.247f, 0.29f, 1.0f};
		const FVector4 FellOutlineColor{0.337f, 0.361f, 0.408f, 1.0f};
		const FVector4 FellPersonColor{0.42f, 0.447f, 0.502f, 1.0f};
		const FVector4 FellCrossColor{1.0f, 0.231f, 0.188f, 1.0f};
		const FVector4 FellCountColor{1.0f, 0.416f, 0.373f, 1.0f};

		// 캔버스 왼쪽 위 기준 고정 위치에 둔다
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
	}

	UCrowdCounterWidget::UCrowdCounterWidget() = default;

	UCrowdCounterWidget::~UCrowdCounterWidget() = default;

	void UCrowdCounterWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}

		UpdateCounts();
	}

	void UCrowdCounterWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		UpdateCounts();
		UpdateFade(DeltaTime);
	}

	void UCrowdCounterWidget::SetShouldShow(bool ShouldShow) {
		mShouldShow = ShouldShow;
	}

	void UCrowdCounterWidget::BuildWidgetTree() {
		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("CrowdCounterCanvas");
		Canvas->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Canvas->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		std::unique_ptr<Engine::UImage> Panel{MakeShape("CrowdCounterPanel", PanelColor, PanelCornerRadius)};
		PlaceAt(*Panel, ScreenMargin, ScreenMargin, PanelWidth, PanelHeight);
		mRootCanvas->AddChild(std::move(Panel));

		const float FirstRowTop{ScreenMargin + PanelPaddingY};
		const float SecondRowTop{FirstRowTop + RowHeight + RowGap};

		std::unique_ptr<Engine::UImage> Divider{MakeShape("CrowdCounterDivider", DividerColor, 0.0f)};
		PlaceAt(*Divider, ScreenMargin + PanelPaddingX, FirstRowTop + RowHeight + RowGap * 0.5f - 0.5f, PanelWidth - PanelPaddingX * 2.0f, 1.0f);
		mRootCanvas->AddChild(std::move(Divider));

		mSavedText = BuildRow(FirstRowTop, true);
		mFellText = BuildRow(SecondRowTop, false);
	}

	Engine::UTextBlock* UCrowdCounterWidget::BuildRow(float Top, bool Saved) {
		const float IconLeft{ScreenMargin + PanelPaddingX};
		const float IconTop{Top + (RowHeight - IconSize) * 0.5f};
		const float IconCenterX{IconLeft + IconSize * 0.5f};
		const float IconCenterY{IconTop + IconSize * 0.5f};

		// 구출 아이콘은 빛나 보이게 뒤에 옅은 원을 하나 더 깐다
		if (Saved) {
			std::unique_ptr<Engine::UImage> Glow{MakeShape("CrowdCounterSavedGlow", SavedGlowColor, GlowSize * 0.5f)};
			PlaceAt(*Glow, IconCenterX - GlowSize * 0.5f, IconCenterY - GlowSize * 0.5f, GlowSize, GlowSize);
			mRootCanvas->AddChild(std::move(Glow));
		}

		std::unique_ptr<Engine::UImage> Circle{MakeShape(Saved ? "CrowdCounterSavedIcon" : "CrowdCounterFellIcon", Saved ? SavedCircleColor : FellCircleColor, IconSize * 0.5f)};
		Circle->SetOutlineThickness(IconOutline);
		Circle->SetOutlineColor(Saved ? SavedOutlineColor : FellOutlineColor);
		PlaceAt(*Circle, IconLeft, IconTop, IconSize, IconSize);
		mRootCanvas->AddChild(std::move(Circle));

		const FVector4& PersonColor{Saved ? SavedPersonColor : FellPersonColor};

		std::unique_ptr<Engine::UImage> Head{MakeShape("CrowdCounterHead", PersonColor, HeadSize * 0.5f)};
		PlaceAt(*Head, IconCenterX - HeadSize * 0.5f, IconTop + HeadTop, HeadSize, HeadSize);
		mRootCanvas->AddChild(std::move(Head));

		std::unique_ptr<Engine::UImage> Body{MakeShape("CrowdCounterBody", PersonColor, BodyHeight)};
		PlaceAt(*Body, IconCenterX - BodyWidth * 0.5f, IconTop + BodyTop, BodyWidth, BodyHeight);
		mRootCanvas->AddChild(std::move(Body));

		// 추락 아이콘은 사람 모양 위에 빨간 X를 겹친다
		if (!Saved) {
			std::unique_ptr<Engine::UTextBlock> Cross{MakeText("CrowdCounterFellCross", "X", CrossFontSize, FellCrossColor, Engine::EWidgetHorizontalAlignment::Center)};
			PlaceAt(*Cross, IconLeft, IconTop, IconSize, IconSize);
			mRootCanvas->AddChild(std::move(Cross));
		}

		const float LabelLeft{IconLeft + IconSize + LabelGap};

		std::unique_ptr<Engine::UTextBlock> Label{MakeText(Saved ? "CrowdCounterSavedLabel" : "CrowdCounterFellLabel", Saved ? "구출" : "추락", LabelFontSize, LabelColor, Engine::EWidgetHorizontalAlignment::Left)};
		PlaceAt(*Label, LabelLeft, Top, LabelWidth, RowHeight);
		mRootCanvas->AddChild(std::move(Label));

		// 숫자는 패널 오른쪽 안쪽 끝에 맞춘다
		const float CountRight{ScreenMargin + PanelWidth - PanelPaddingX};

		std::unique_ptr<Engine::UTextBlock> Count{MakeText(Saved ? "CrowdCounterSavedCount" : "CrowdCounterFellCount", "0", CountFontSize, Saved ? SavedCountColor : FellCountColor, Engine::EWidgetHorizontalAlignment::Right)};
		PlaceAt(*Count, LabelLeft, Top, CountRight - LabelLeft, RowHeight);
		Engine::UTextBlock* RawCount{Count.get()};
		mRootCanvas->AddChild(std::move(Count));

		return RawCount;
	}

	void UCrowdCounterWidget::UpdateCounts() {
		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		const Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};

		const Uint32 Saved{Crowd != nullptr ? Crowd->GetArrivedCount() : 0u};
		// 용암에 빠진 사람도 잃은 사람으로 함께 센다
		// 앞 스테이지에서 잃은 사람도 이어서 센다(스테이지가 바뀌어도 추락 수 유지)
		const Uint32 Fell{(Crowd != nullptr ? Crowd->GetFellCount() + Crowd->GetBurnedCount() : 0u) + Engine::UStageClearSubsystem::GetCarriedFell(World)};

		if (mSavedText != nullptr && Saved != mShownSaved) {
			mSavedText->SetText(Core::FString{std::to_string(Saved)});
			mShownSaved = Saved;
		}

		if (mFellText != nullptr && Fell != mShownFell) {
			mFellText->SetText(Core::FString{std::to_string(Fell)});
			mShownFell = Fell;
		}
	}

	void UCrowdCounterWidget::UpdateFade(float DeltaTime) {
		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxStepSeconds) : 0.0f};
		const float Target{mShouldShow ? 1.0f : 0.0f};
		const float MaxDelta{FadeSeconds > 0.0f ? Step / FadeSeconds : 1.0f};

		mShownAmount = mShownAmount < Target ? std::min(mShownAmount + MaxDelta, Target) : std::max(mShownAmount - MaxDelta, Target);

		if (mRootCanvas != nullptr) {
			mRootCanvas->SetRenderOpacity(mShownAmount);
		}
	}
}
