#include "Engine/Week15/UStageClearBannerWidget.h"

#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/AHUD.h"
#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UI/UTextBlock.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/UFastForwardSubsystem.h"
#include "Engine/Week15/UStageClearSubsystem.h"
#include "Engine/Week15/UVipRecordSubsystem.h"
#include "Engine/Week15/Week15Levels.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace Engine {
	namespace {
		// 제 크기일 때 글자 크기(세로 1440 기준 논리 px. HUD가 실제 화면 높이에 맞춰 키운다)
		constexpr float TitleFontSize{140.0f};
		// 등장 시작 크기 배율. 이 배율에서 1배로 줄어든다
		constexpr float StartScale{1.2f};
		// 등장 연출 길이(초)
		constexpr float FadeInSeconds{1.0f};
		// 사라지는 연출 길이(초)
		constexpr float FadeOutSeconds{0.3f};

		constexpr const char* TitleText{"STAGE COMPLETED"};
		const FVector4 TextColor{1.0f, 1.0f, 1.0f, 1.0f};
		// 첫 프레임처럼 긴 프레임이 연출을 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float MaxStepSeconds{1.0f / 30.0f};

		// 제목 상자: 화면 중심에서 위로 올린 위치와 크기
		constexpr float TitleCenterY{-150.0f};
		constexpr float TitleBoxWidth{2400.0f};
		constexpr float TitleBoxHeight{240.0f};

		// 결과 패널: 화면 중심 기준 위쪽 끝 위치, 최소 폭, 제목이 나온 뒤 늦게 나타나는 시간(초)
		constexpr float ResultsTop{-20.0f};
		constexpr float ResultsMinWidth{1000.0f};
		constexpr float ResultsDelaySeconds{0.5f};
		constexpr float ResultsFadeSeconds{0.5f};

		// 구출·추락 줄: 한쪽 묶음의 폭, 가운데 구분선과의 간격, 아이콘, 글자
		constexpr float CountRowHeight{72.0f};
		constexpr float CountGroupWidth{340.0f};
		constexpr float CountGroupGap{40.0f};
		constexpr float CountIconSize{60.0f};
		constexpr float CountLabelLeft{78.0f};
		constexpr float CountLabelWidth{100.0f};
		constexpr float CountLabelFontSize{34.0f};
		constexpr float CountFontSize{60.0f};

		// VIP 줄: "VIP" 머리글, 한 칸 폭과 간격, 동그라미, 이름, 생존 여부 글자
		constexpr float VipHeaderTop{112.0f};
		constexpr float VipHeaderHeight{32.0f};
		constexpr float VipHeaderFontSize{24.0f};
		constexpr float VipRowTop{156.0f};
		constexpr float VipItemWidth{150.0f};
		constexpr float VipItemGap{20.0f};
		constexpr float VipIconSize{64.0f};
		constexpr float VipNameGap{8.0f};
		constexpr float VipNameHeight{30.0f};
		constexpr float VipNameFontSize{22.0f};
		constexpr float VipStatusHeight{28.0f};
		constexpr float VipStatusFontSize{20.0f};

		// 동그라미 지름에 대한 비율: 테두리, 빛 번짐, 머리, 몸, X 획 (HUD의 VIP 목록과 같다)
		constexpr float OutlineRatio{0.045f};
		constexpr float GlowRatio{1.5f};
		constexpr float HeadRatio{0.24f};
		constexpr float HeadTopRatio{0.29f};
		constexpr float BodyWidthRatio{0.44f};
		constexpr float BodyHeightRatio{0.21f};
		constexpr float BodyTopRatio{0.56f};
		constexpr float CrossLengthRatio{0.78f};
		constexpr float CrossThicknessRatio{0.125f};

		const FVector4 Gold{1.0f, 0.769f, 0.251f, 1.0f};
		const FVector4 LabelColor{1.0f, 1.0f, 1.0f, 0.75f};
		const FVector4 DividerColor{1.0f, 1.0f, 1.0f, 0.25f};
		const FVector4 SavedCountColor{0.302f, 1.0f, 0.486f, 1.0f};
		const FVector4 FellCountColor{1.0f, 0.416f, 0.373f, 1.0f};

		const FVector4 WaitingFill{0.478f, 0.502f, 0.549f, 1.0f};
		const FVector4 WaitingOutline{0.639f, 0.663f, 0.706f, 1.0f};
		const FVector4 WaitingPerson{0.902f, 0.91f, 0.925f, 1.0f};
		const FVector4 SavedFill{0.302f, 1.0f, 0.486f, 1.0f};
		const FVector4 SavedOutline{0.722f, 1.0f, 0.796f, 1.0f};
		const FVector4 SavedPerson{0.059f, 0.239f, 0.118f, 1.0f};
		const FVector4 SavedGlow{0.302f, 1.0f, 0.486f, 0.6f};
		const FVector4 DeadFill{0.227f, 0.247f, 0.29f, 1.0f};
		const FVector4 DeadOutline{0.337f, 0.361f, 0.408f, 1.0f};
		const FVector4 DeadPerson{0.42f, 0.447f, 0.502f, 1.0f};
		const FVector4 DeadCross{1.0f, 0.231f, 0.188f, 1.0f};
		// VIP 사진에 곱하는 색. 구출·대기는 그대로, 추락은 어둡게 빼서 X가 잘 보이게 한다
		const FVector4 PortraitSavedTint{1.0f, 1.0f, 1.0f, 1.0f};
		const FVector4 PortraitWaitingTint{1.0f, 1.0f, 1.0f, 1.0f};
		const FVector4 PortraitDeadTint{0.35f, 0.35f, 0.38f, 1.0f};

		// 패널 왼쪽 위 기준 고정 위치에 둔다
		void PlaceAt(Engine::UWidget& Widget, float Left, float Top, float Width, float Height) {
			Widget.SetAnchors({0.0f, 0.0f}, {0.0f, 0.0f});
			Widget.SetAlignment({0.0f, 0.0f});
			Widget.SetOffsets(Left, Top, Width, Height);
		}

		void PlaceCenteredAt(Engine::UWidget& Widget, float CenterX, float CenterY, float Width, float Height) {
			PlaceAt(Widget, CenterX - Width * 0.5f, CenterY - Height * 0.5f, Width, Height);
		}

		template <typename TWidget>
		TWidget* AddPart(Engine::UCanvasPanel& Canvas, const char* Name) {
			std::unique_ptr<TWidget> Widget{CoreUObject::NewObject<TWidget>()};
			Widget->SetName(Name);
			Widget->SetVisibility(Engine::ESlateVisibility::HitTestInvisible);
			TWidget* Raw{Widget.get()};
			Canvas.AddChild(std::move(Widget));

			return Raw;
		}

		Engine::UTextBlock* AddText(Engine::UCanvasPanel& Canvas, const char* Name, const Core::FString& Text, float FontSize, const FVector4& Color, Engine::EWidgetHorizontalAlignment Alignment) {
			Engine::UTextBlock* Block{AddPart<Engine::UTextBlock>(Canvas, Name)};
			Block->SetText(Text);
			Block->SetFontSize(FontSize);
			Block->SetColorAndOpacity(Color);
			Block->SetHorizontalAlignment(Alignment);
			Block->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);

			return Block;
		}

		const char* StatusText(Engine::EVipStatus Status) {
			switch (Status) {
				case Engine::EVipStatus::Saved:
					return "생존";
				case Engine::EVipStatus::Dead:
					return "사망";
				default:
					return "미구출";
			}
		}

		const FVector4& StatusColor(Engine::EVipStatus Status) {
			switch (Status) {
				case Engine::EVipStatus::Saved:
					return SavedCountColor;
				case Engine::EVipStatus::Dead:
					return DeadCross;
				default:
					return WaitingOutline;
			}
		}

		float EaseOutCubic(float Alpha) {
			const float Inverse{1.0f - std::clamp(Alpha, 0.0f, 1.0f)};

			return 1.0f - Inverse * Inverse * Inverse;
		}

		float Progress(float Elapsed, float Duration) {
			return Duration > 0.0f ? std::clamp(Elapsed / Duration, 0.0f, 1.0f) : 1.0f;
		}
	}

	UStageClearBannerWidget::UStageClearBannerWidget() = default;

	UStageClearBannerWidget::~UStageClearBannerWidget() = default;

	void UStageClearBannerWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}

		if (!mResultsFinal) {
			RefreshResults();
		}

		ApplyLayout();
	}

	void UStageClearBannerWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		// 배속 중에도 배너 연출은 원래 속도로 재생한다
		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		const Engine::UFastForwardSubsystem* FastForward{World != nullptr ? World->GetSubsystem<Engine::UFastForwardSubsystem>() : nullptr};
		const float TimeScale{FastForward != nullptr ? FastForward->GetScale() : 1.0f};
		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime / TimeScale, 0.0f, MaxStepSeconds) : 0.0f};

		// 최종 결과가 나올 때까지 갱신한다. HUD에 붙기 전이라 NativeConstruct에서 못 만든 경우도 여기서 만든다
		if (!mResultsFinal && mState == EState::Showing) {
			RefreshResults();
		}

		switch (mState) {
			case EState::Showing:
				mShowElapsed += Step;
				break;

			case EState::Hiding:
				mHideElapsed += Step;

				if (mHideElapsed >= FadeOutSeconds) {
					mState = EState::Hidden;
					SetVisibility(Engine::ESlateVisibility::Collapsed);
				}
				break;

			case EState::Hidden:
				return;
		}

		ApplyLayout();
	}

	void UStageClearBannerWidget::Dismiss() {
		if (mState != EState::Showing) {
			return;
		}

		mState = EState::Hiding;
		mHideElapsed = 0.0f;
	}

	void UStageClearBannerWidget::BuildWidgetTree() {
		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("StageClearBannerCanvas");
		Canvas->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Canvas->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		// 화면 중심보다 조금 위에 둔 넓은 글자 상자에 가운데 정렬해 크기가 바뀌어도 중앙을 지킨다. 아래에는 결과 패널이 온다
		std::unique_ptr<Engine::UTextBlock> Title{CoreUObject::NewObject<Engine::UTextBlock>()};
		Title->SetName("StageClearBannerTitle");
		Title->SetText(TitleText);
		Title->SetColorAndOpacity(TextColor);
		Title->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Center);
		Title->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
		Title->SetAnchors({0.5f, 0.5f}, {0.5f, 0.5f});
		Title->SetAlignment({0.5f, 0.5f});
		Title->SetOffsets(0.0f, TitleCenterY, TitleBoxWidth, TitleBoxHeight);
		mTitle = Title.get();
		mRootCanvas->AddChild(std::move(Title));
	}

	void UStageClearBannerWidget::ApplyLayout() {
		if (mTitle == nullptr) {
			return;
		}

		const float ShowAlpha{EaseOutCubic(Progress(mShowElapsed, FadeInSeconds))};
		const float HideAlpha{mState == EState::Showing ? 0.0f : Progress(mHideElapsed, FadeOutSeconds)};

		const float Scale{StartScale + (1.0f - StartScale) * ShowAlpha};

		mTitle->SetFontSize(TitleFontSize * Scale);
		mTitle->SetRenderOpacity(ShowAlpha * (1.0f - HideAlpha));

		if (mResults != nullptr) {
			const float ResultsAlpha{EaseOutCubic(Progress(mShowElapsed - ResultsDelaySeconds, ResultsFadeSeconds))};
			mResults->SetRenderOpacity(ResultsAlpha * (1.0f - HideAlpha));
		}
	}

	void UStageClearBannerWidget::RefreshResults() {
		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};

		if (mRootCanvas == nullptr || World == nullptr) {
			return;
		}

		const Engine::UStageClearSubsystem* StageClear{World->GetSubsystem<Engine::UStageClearSubsystem>()};
		mResultsFinal = StageClear == nullptr || !StageClear->IsAwaitingLava();

		// 추락은 HUD 카운터처럼 용암에 빠진 인원도 더한다
		const Engine::UCrowdSubsystem* Crowd{World->GetSubsystem<Engine::UCrowdSubsystem>()};
		const Uint32 Saved{Crowd != nullptr ? Crowd->GetArrivedCount() : 0u};
		const Uint32 Fell{Crowd != nullptr ? Crowd->GetFellCount() + Crowd->GetBurnedCount() : 0u};

		// 맵에 있는 VIP(상태가 알려진 순번)만 순서대로 보인다
		struct FVipResult {
			Int32 mSlot;
			Core::FString mName;
			Engine::EVipStatus mStatus;
		};

		Core::TArray<FVipResult> Vips{};
		const Engine::UGameInstance* GameInstance{World->GetGameInstance()};

		if (const Engine::UVipRecordSubsystem* Records{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UVipRecordSubsystem>() : nullptr}) {
			const Core::TArray<Engine::FVipRunEntry>& Run{Records->GetRun(World)};

			for (std::size_t Slot{}; Slot < Run.size(); ++Slot) {
				if (Run[Slot].mStatus == Engine::EVipStatus::Unknown) {
					continue;
				}

				Vips.push_back({static_cast<Int32>(Slot), Run[Slot].mName.empty() ? Core::FString{"VIP " + std::to_string(Slot + 1)} : Run[Slot].mName, Run[Slot].mStatus});
			}
		}

		Core::TArray<Engine::EVipStatus> VipStatuses{};

		for (const FVipResult& Vip : Vips) {
			VipStatuses.push_back(Vip.mStatus);
		}

		// VIP 상태가 그대로면 인원 숫자만 바꾼다
		if (mResults != nullptr && VipStatuses == mShownVipStatuses) {
			mSavedCount->SetText(Core::FString{std::to_string(Saved)});
			mFellCount->SetText(Core::FString{std::to_string(Fell)});
			return;
		}

		if (mResults != nullptr) {
			mRootCanvas->RemoveChild(mResults);
			mResults = nullptr;
		}

		mShownVipStatuses = std::move(VipStatuses);

		const float VipCount{static_cast<float>(Vips.size())};
		const float VipRowWidth{Vips.empty() ? 0.0f : VipCount * VipItemWidth + (VipCount - 1.0f) * VipItemGap};
		const float PanelWidth{std::max(ResultsMinWidth, VipRowWidth)};
		const float PanelHeight{Vips.empty() ? CountRowHeight : VipRowTop + VipIconSize + VipNameGap + VipNameHeight + VipStatusHeight};
		const float MidX{PanelWidth * 0.5f};

		std::unique_ptr<Engine::UCanvasPanel> Panel{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Panel->SetName("StageClearResults");
		Panel->SetVisibility(Engine::ESlateVisibility::HitTestInvisible);
		Panel->SetAnchors({0.5f, 0.5f}, {0.5f, 0.5f});
		Panel->SetAlignment({0.5f, 0.0f});
		Panel->SetOffsets(0.0f, ResultsTop, PanelWidth, PanelHeight);
		Panel->SetRenderOpacity(0.0f);
		Engine::UCanvasPanel& Results{*Panel};
		mResults = Panel.get();
		mRootCanvas->AddChild(std::move(Panel));

		// 구출·추락 줄: 가운데 구분선을 두고 왼쪽에 구출, 오른쪽에 추락
		const float RowCenterY{CountRowHeight * 0.5f};

		for (Int32 Side{}; Side < 2; ++Side) {
			const bool IsSaved{Side == 0};
			const float GroupLeft{IsSaved ? MidX - CountGroupGap - CountGroupWidth : MidX + CountGroupGap};

			AddPersonIcon(Results, GroupLeft + CountIconSize * 0.5f, RowCenterY, CountIconSize, IsSaved ? Engine::EVipStatus::Saved : Engine::EVipStatus::Dead);

			Engine::UTextBlock* Label{AddText(Results, IsSaved ? "StageClearSavedLabel" : "StageClearFellLabel", Core::FString{IsSaved ? "구출" : "추락"}, CountLabelFontSize, LabelColor, Engine::EWidgetHorizontalAlignment::Left)};
			PlaceAt(*Label, GroupLeft + CountLabelLeft, 0.0f, CountLabelWidth, CountRowHeight);

			Engine::UTextBlock* Count{AddText(Results, IsSaved ? "StageClearSavedCount" : "StageClearFellCount", Core::FString{std::to_string(IsSaved ? Saved : Fell)}, CountFontSize, IsSaved ? SavedCountColor : FellCountColor, Engine::EWidgetHorizontalAlignment::Right)};
			const float CountLeft{GroupLeft + CountLabelLeft + CountLabelWidth};
			PlaceAt(*Count, CountLeft, 0.0f, GroupLeft + CountGroupWidth - CountLeft, CountRowHeight);
			(IsSaved ? mSavedCount : mFellCount) = Count;
		}

		Engine::UImage* Divider{AddPart<Engine::UImage>(Results, "StageClearResultsDivider")};
		Divider->SetColorAndOpacity(DividerColor);
		PlaceCenteredAt(*Divider, MidX, RowCenterY, 2.0f, CountRowHeight * 0.8f);

		if (Vips.empty()) {
			return;
		}

		// VIP 줄: 금색 "VIP" 머리글 아래에 VIP마다 아이콘, 이름, 생존 여부
		Engine::UTextBlock* Header{AddText(Results, "StageClearVipHeader", Core::FString{"VIP"}, VipHeaderFontSize, Gold, Engine::EWidgetHorizontalAlignment::Center)};
		PlaceAt(*Header, 0.0f, VipHeaderTop, PanelWidth, VipHeaderHeight);

		const float RowLeft{MidX - VipRowWidth * 0.5f};
		const Int32 LevelIndex{Engine::Week15::FindCurrentLevelIndex(World)};

		for (std::size_t Index{}; Index < Vips.size(); ++Index) {
			const FVipResult& Vip{Vips[Index]};
			const float ItemLeft{RowLeft + static_cast<float>(Index) * (VipItemWidth + VipItemGap)};
			const float CenterX{ItemLeft + VipItemWidth * 0.5f};

			FVector4 PortraitUVRect{0.0f, 0.0f, 1.0f, 1.0f};
			Asset::UTexture2D* Portrait{Engine::Week15::LoadVipPortrait(World, LevelIndex, Vip.mSlot, PortraitUVRect)};
			AddPersonIcon(Results, CenterX, VipRowTop + VipIconSize * 0.5f, VipIconSize, Vip.mStatus, Portrait, PortraitUVRect);

			// 긴 이름도 잘리지 않게 칸 사이 간격까지 넓혀 둔다
			const float TextTop{VipRowTop + VipIconSize + VipNameGap};
			Engine::UTextBlock* Name{AddText(Results, "StageClearVipName", Vip.mName, VipNameFontSize, TextColor, Engine::EWidgetHorizontalAlignment::Center)};
			PlaceAt(*Name, ItemLeft - VipItemGap * 0.5f, TextTop, VipItemWidth + VipItemGap, VipNameHeight);

			Engine::UTextBlock* Status{AddText(Results, "StageClearVipStatus", Core::FString{StatusText(Vip.mStatus)}, VipStatusFontSize, StatusColor(Vip.mStatus), Engine::EWidgetHorizontalAlignment::Center)};
			PlaceAt(*Status, ItemLeft - VipItemGap * 0.5f, TextTop + VipNameHeight, VipItemWidth + VipItemGap, VipStatusHeight);
		}
	}

	void UStageClearBannerWidget::AddPersonIcon(Engine::UCanvasPanel& Panel, float CenterX, float CenterY, float Size, Engine::EVipStatus Status,
		Asset::UTexture2D* Portrait, const FVector4& PortraitUVRect) const {
		const bool Saved{Status == Engine::EVipStatus::Saved};
		const bool Dead{Status == Engine::EVipStatus::Dead};
		const float Top{CenterY - Size * 0.5f};

		// 같은 패널 안에서는 먼저 넣은 위젯이 아래에 그려진다
		if (Saved) {
			Engine::UImage* Glow{AddPart<Engine::UImage>(Panel, "StageClearIconGlow")};
			Glow->SetColorAndOpacity(SavedGlow);
			Glow->SetGradient(Engine::EWidgetGradientType::Radial, FVector4{SavedGlow.x, SavedGlow.y, SavedGlow.z, 0.0f}, 0.4f);
			Glow->SetCornerRadius(Size * GlowRatio * 0.5f);
			PlaceCenteredAt(*Glow, CenterX, CenterY, Size * GlowRatio, Size * GlowRatio);
		}

		Engine::UImage* Circle{AddPart<Engine::UImage>(Panel, "StageClearIconCircle")};
		Circle->SetColorAndOpacity(Saved ? SavedFill : Dead ? DeadFill : WaitingFill);
		Circle->SetCornerRadius(Size * 0.5f);
		Circle->SetOutlineThickness(Size * OutlineRatio);
		Circle->SetOutlineColor(Saved ? SavedOutline : Dead ? DeadOutline : WaitingOutline);
		PlaceCenteredAt(*Circle, CenterX, CenterY, Size, Size);

		if (Portrait != nullptr) {
			// 테두리 안쪽에 사진을 넣고 사람 모양은 그리지 않는다
			const float PortraitSize{Size * (1.0f - 2.0f * OutlineRatio)};
			Engine::UImage* Photo{AddPart<Engine::UImage>(Panel, "StageClearIconPortrait")};
			Photo->SetTexture(Portrait);
			Photo->SetUVRect(PortraitUVRect);
			Photo->SetColorAndOpacity(Saved ? PortraitSavedTint : Dead ? PortraitDeadTint : PortraitWaitingTint);
			Photo->SetCornerRadius(PortraitSize * 0.5f);
			PlaceCenteredAt(*Photo, CenterX, CenterY, PortraitSize, PortraitSize);
		} else {
			const FVector4& Person{Saved ? SavedPerson : Dead ? DeadPerson : WaitingPerson};

			const float HeadSize{Size * HeadRatio};
			Engine::UImage* Head{AddPart<Engine::UImage>(Panel, "StageClearIconHead")};
			Head->SetColorAndOpacity(Person);
			Head->SetCornerRadius(HeadSize * 0.5f);
			PlaceCenteredAt(*Head, CenterX, Top + Size * HeadTopRatio + HeadSize * 0.5f, HeadSize, HeadSize);

			const float BodyHeight{Size * BodyHeightRatio};
			Engine::UImage* Body{AddPart<Engine::UImage>(Panel, "StageClearIconBody")};
			Body->SetColorAndOpacity(Person);
			Body->SetCornerRadius(BodyHeight);
			PlaceCenteredAt(*Body, CenterX, Top + Size * BodyTopRatio + BodyHeight * 0.5f, Size * BodyWidthRatio, BodyHeight);
		}

		if (!Dead) {
			return;
		}

		const float CrossThickness{Size * CrossThicknessRatio};

		for (const float Angle : {45.0f, -45.0f}) {
			Engine::UImage* Stroke{AddPart<Engine::UImage>(Panel, "StageClearIconCross")};
			Stroke->SetColorAndOpacity(DeadCross);
			Stroke->SetRenderAngle(Angle);
			Stroke->SetCornerRadius(CrossThickness * 0.5f);
			PlaceCenteredAt(*Stroke, CenterX, CenterY, Size * CrossLengthRatio, CrossThickness);
		}
	}
}
