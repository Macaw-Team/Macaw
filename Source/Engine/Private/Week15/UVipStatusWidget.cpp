#include "Engine/Week15/UVipStatusWidget.h"

#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/AHUD.h"
#include "Engine/UGameInstance.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UI/UTextBlock.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/UVipRecordSubsystem.h"
#include "Engine/Week15/Week15Levels.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace Engine {
	namespace {
		// 크기 값은 모두 세로 1440 기준 논리 px(디자인 시안 1074 높이를 약 1.34배)
		// 화면 아래 끝에서 목록 아래 끝까지의 거리. 조작법 띠 높이(100) 위에 둔다
		constexpr float BottomMargin{120.0f};
		constexpr float PaddingX{24.0f};
		constexpr float PaddingY{13.0f};

		// 왼쪽 "VIP" 표시: 왕관 크기, 글자, 오른쪽 구분선까지의 여백
		constexpr float CrownWidth{38.0f};
		constexpr float CrownHeight{30.0f};
		constexpr float TitleFontSize{19.0f};
		constexpr float TitleHeight{26.0f};
		constexpr float TitleGap{3.0f};
		constexpr float TitleBlockWidth{56.0f};
		constexpr float DividerPadding{21.0f};
		constexpr float DividerHeightRatio{0.8f};

		// VIP 한 칸: 폭, 칸 사이 간격, 동그라미, 이름
		constexpr float ItemWidth{118.0f};
		constexpr float ItemGap{24.0f};
		constexpr float CircleSize{64.0f};
		constexpr float NameGap{8.0f};
		constexpr float NameFontSize{18.0f};
		constexpr float NameHeight{26.0f};
		constexpr float ItemHeight{CircleSize + NameGap + NameHeight};
		constexpr float PanelHeight{PaddingY * 2.0f + ItemHeight};

		// 동그라미 지름에 대한 비율: 테두리, 빛 번짐, 머리, 몸, X 획
		constexpr float OutlineRatio{0.045f};
		constexpr float GlowRatio{1.5f};
		constexpr float HeadRatio{0.24f};
		constexpr float HeadTopRatio{0.29f};
		constexpr float BodyWidthRatio{0.44f};
		constexpr float BodyHeightRatio{0.21f};
		constexpr float BodyTopRatio{0.56f};
		constexpr float CrossLengthRatio{0.78f};
		constexpr float CrossThicknessRatio{0.125f};

		// 상태가 바뀔 때 커지는 배율과 돌아오는 시간(초)
		constexpr float PopScale{1.3f};
		constexpr float PopSeconds{0.3f};

		constexpr float FadeSeconds{0.2f};
		// 첫 프레임처럼 긴 프레임이 연출을 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float MaxStepSeconds{1.0f / 30.0f};

		const FVector4 Gold{1.0f, 0.769f, 0.251f, 1.0f};
		const FVector4 DividerColor{1.0f, 1.0f, 1.0f, 0.12f};
		const FVector4 NameColor{1.0f, 1.0f, 1.0f, 1.0f};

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

		void SetShown(Engine::UWidget* Widget, bool Shown) {
			if (Widget != nullptr) {
				Widget->SetVisibility(Shown ? Engine::ESlateVisibility::HitTestInvisible : Engine::ESlateVisibility::Collapsed);
			}
		}

		Core::FString MakeDisplayName(const Engine::FVipRunEntry& Entry, Int32 Slot) {
			return Entry.mName.empty() ? Core::FString{"VIP " + std::to_string(Slot + 1)} : Entry.mName;
		}
	}

	UVipStatusWidget::UVipStatusWidget() = default;

	UVipStatusWidget::~UVipStatusWidget() = default;

	void UVipStatusWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}

		SyncItems();
	}

	void UVipStatusWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		SyncItems();
		UpdatePop(DeltaTime);
		UpdateFade(DeltaTime);
	}

	void UVipStatusWidget::SetShouldShow(bool ShouldShow) {
		mShouldShow = ShouldShow;
	}

	void UVipStatusWidget::BuildWidgetTree() {
		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("VipStatusCanvas");
		Canvas->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Canvas->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		// 화면 아래 가운데 기준으로 붙는다. 폭은 VIP 수에 맞춰 RebuildPanel 이 정한다
		std::unique_ptr<Engine::UCanvasPanel> Panel{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Panel->SetName("VipStatusPanel");
		Panel->SetAnchors({0.5f, 1.0f}, {0.5f, 1.0f});
		Panel->SetAlignment({0.5f, 1.0f});
		Panel->SetOffsets(0.0f, -BottomMargin, 0.0f, PanelHeight);
		Panel->SetVisibility(Engine::ESlateVisibility::Collapsed);
		mPanel = Panel.get();
		mRootCanvas->AddChild(std::move(Panel));
	}

	void UVipStatusWidget::SyncItems() {
		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		const Engine::UVipRecordSubsystem* Records{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UVipRecordSubsystem>() : nullptr};

		if (Records == nullptr) {
			return;
		}

		// 맵에 있는 순번(상태가 알려진 순번)만 순서대로 보인다
		const Core::TArray<Engine::FVipRunEntry>& Run{Records->GetRun(World)};
		Core::TArray<FItem> Wanted{};

		for (std::size_t Slot{}; Slot < Run.size(); ++Slot) {
			if (Run[Slot].mStatus == Engine::EVipStatus::Unknown) {
				continue;
			}

			FItem Item{};
			Item.mSlot = static_cast<Int32>(Slot);
			Item.mName = MakeDisplayName(Run[Slot], Item.mSlot);
			Item.mStatus = Run[Slot].mStatus;
			Item.mPopElapsed = PopSeconds;
			Wanted.push_back(std::move(Item));
		}

		bool SamePeople{Wanted.size() == mItems.size()};

		for (std::size_t Index{}; SamePeople && Index < Wanted.size(); ++Index) {
			SamePeople = Wanted[Index].mSlot == mItems[Index].mSlot && Wanted[Index].mName == mItems[Index].mName;
		}

		if (!SamePeople) {
			mItems = std::move(Wanted);
			RebuildPanel();
			return;
		}

		for (std::size_t Index{}; Index < mItems.size(); ++Index) {
			FItem& Item{mItems[Index]};

			if (Item.mStatus != Wanted[Index].mStatus) {
				Item.mStatus = Wanted[Index].mStatus;
				// 구출·추락이 되는 순간만 눈에 띄게 한다
				Item.mPopElapsed = Item.mStatus == Engine::EVipStatus::Waiting ? PopSeconds : 0.0f;
				ApplyItem(Item);
			}
		}
	}

	void UVipStatusWidget::RebuildPanel() {
		if (mPanel == nullptr) {
			return;
		}

		mPanel->ClearChildren();

		if (mItems.empty()) {
			mPanel->SetVisibility(Engine::ESlateVisibility::Collapsed);
			return;
		}

		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		const Int32 LevelIndex{Engine::Week15::FindCurrentLevelIndex(World)};

		const float Count{static_cast<float>(mItems.size())};
		const float ItemsLeft{PaddingX + TitleBlockWidth + DividerPadding * 2.0f + 1.0f};
		const float PanelWidth{ItemsLeft + Count * ItemWidth + (Count - 1.0f) * ItemGap + PaddingX};

		mPanel->SetVisibility(Engine::ESlateVisibility::HitTestInvisible);
		mPanel->SetOffsets(0.0f, -BottomMargin, PanelWidth, PanelHeight);

		// 왕관: 아래 띠와 그 위의 마름모 세 개(가운데가 더 높다)
		const float TitleTop{(PanelHeight - CrownHeight - TitleGap - TitleHeight) * 0.5f};
		const float CrownCenterX{PaddingX + TitleBlockWidth * 0.5f};
		const float CrownLeft{CrownCenterX - CrownWidth * 0.5f};

		Engine::UImage* Band{AddPart<Engine::UImage>(*mPanel, "VipStatusCrownBand")};
		Band->SetColorAndOpacity(Gold);
		Band->SetCornerRadius(2.0f);
		PlaceAt(*Band, CrownLeft + CrownWidth * 0.12f, TitleTop + CrownHeight * 0.55f, CrownWidth * 0.76f, CrownHeight * 0.45f);

		const float PointSize{CrownWidth * 0.3f};
		const float PointX[3]{CrownLeft + CrownWidth * 0.14f, CrownCenterX, CrownLeft + CrownWidth * 0.86f};
		const float PointY[3]{TitleTop + CrownHeight * 0.42f, TitleTop + CrownHeight * 0.24f, TitleTop + CrownHeight * 0.42f};

		for (Int32 Point{}; Point < 3; ++Point) {
			Engine::UImage* Diamond{AddPart<Engine::UImage>(*mPanel, "VipStatusCrownPoint")};
			Diamond->SetColorAndOpacity(Gold);
			Diamond->SetCornerRadius(1.5f);
			Diamond->SetRenderAngle(45.0f);
			PlaceCenteredAt(*Diamond, PointX[Point], PointY[Point], PointSize, PointSize);
		}

		Engine::UTextBlock* Title{AddPart<Engine::UTextBlock>(*mPanel, "VipStatusTitle")};
		Title->SetText(Core::FString{"VIP"});
		Title->SetFontSize(TitleFontSize);
		Title->SetColorAndOpacity(Gold);
		Title->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Center);
		Title->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
		PlaceAt(*Title, PaddingX, TitleTop + CrownHeight + TitleGap, TitleBlockWidth, TitleHeight);

		Engine::UImage* Divider{AddPart<Engine::UImage>(*mPanel, "VipStatusDivider")};
		Divider->SetColorAndOpacity(DividerColor);
		PlaceCenteredAt(*Divider, PaddingX + TitleBlockWidth + DividerPadding + 0.5f, PanelHeight * 0.5f, 1.0f, ItemHeight * DividerHeightRatio);

		for (std::size_t Index{}; Index < mItems.size(); ++Index) {
			FItem& Item{mItems[Index]};
			const float ItemLeft{ItemsLeft + static_cast<float>(Index) * (ItemWidth + ItemGap)};

			Item.mCenterX = ItemLeft + ItemWidth * 0.5f;
			Item.mCenterY = PaddingY + CircleSize * 0.5f;
			// 같은 패널 안에서는 먼저 넣은 위젯이 아래에 그려진다
			Item.mGlow = AddPart<Engine::UImage>(*mPanel, "VipStatusGlow");
			Item.mGlow->SetColorAndOpacity(SavedGlow);
			Item.mGlow->SetGradient(Engine::EWidgetGradientType::Radial, FVector4{SavedGlow.x, SavedGlow.y, SavedGlow.z, 0.0f}, 0.4f);
			Item.mCircle = AddPart<Engine::UImage>(*mPanel, "VipStatusCircle");

			FVector4 PortraitUVRect{};

			if (Asset::UTexture2D* Portrait{Engine::Week15::LoadVipPortrait(World, LevelIndex, Item.mSlot, PortraitUVRect)}) {
				Item.mPortrait = AddPart<Engine::UImage>(*mPanel, "VipStatusPortrait");
				Item.mPortrait->SetTexture(Portrait);
				Item.mPortrait->SetUVRect(PortraitUVRect);
			} else {
				Item.mPortrait = nullptr;
			}

			Item.mHead = AddPart<Engine::UImage>(*mPanel, "VipStatusHead");
			Item.mBody = AddPart<Engine::UImage>(*mPanel, "VipStatusBody");
			Item.mCrossA = AddPart<Engine::UImage>(*mPanel, "VipStatusCross");
			Item.mCrossA->SetColorAndOpacity(DeadCross);
			Item.mCrossA->SetRenderAngle(45.0f);
			Item.mCrossB = AddPart<Engine::UImage>(*mPanel, "VipStatusCross");
			Item.mCrossB->SetColorAndOpacity(DeadCross);
			Item.mCrossB->SetRenderAngle(-45.0f);

			Engine::UTextBlock* Name{AddPart<Engine::UTextBlock>(*mPanel, "VipStatusName")};
			Name->SetText(Item.mName);
			Name->SetFontSize(NameFontSize);
			Name->SetColorAndOpacity(NameColor);
			Name->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Center);
			Name->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
			// 긴 이름도 잘리지 않게 칸 사이 간격까지 넓혀 둔다
			PlaceAt(*Name, ItemLeft - ItemGap * 0.5f, PaddingY + CircleSize + NameGap, ItemWidth + ItemGap, NameHeight);

			ApplyItem(Item);
		}
	}

	void UVipStatusWidget::ApplyItem(const FItem& Item) const {
		if (Item.mCircle == nullptr) {
			return;
		}

		const bool Saved{Item.mStatus == Engine::EVipStatus::Saved};
		const bool Dead{Item.mStatus == Engine::EVipStatus::Dead};
		const FVector4& Fill{Saved ? SavedFill : Dead ? DeadFill : WaitingFill};
		const FVector4& Outline{Saved ? SavedOutline : Dead ? DeadOutline : WaitingOutline};
		const FVector4& Person{Saved ? SavedPerson : Dead ? DeadPerson : WaitingPerson};

		// 커졌다가 끝으로 갈수록 느려지며 돌아온다
		const float Progress{std::clamp(Item.mPopElapsed / PopSeconds, 0.0f, 1.0f)};
		const float Inverse{1.0f - Progress};
		const float Size{CircleSize * (1.0f + (PopScale - 1.0f) * Inverse * Inverse * Inverse)};
		const float X{Item.mCenterX};
		const float Y{Item.mCenterY};
		const float Top{Y - Size * 0.5f};

		SetShown(Item.mGlow, Saved);
		PlaceCenteredAt(*Item.mGlow, X, Y, Size * GlowRatio, Size * GlowRatio);
		Item.mGlow->SetCornerRadius(Size * GlowRatio * 0.5f);

		PlaceCenteredAt(*Item.mCircle, X, Y, Size, Size);
		Item.mCircle->SetCornerRadius(Size * 0.5f);
		Item.mCircle->SetColorAndOpacity(Fill);
		Item.mCircle->SetOutlineThickness(Size * OutlineRatio);
		Item.mCircle->SetOutlineColor(Outline);

		// 사진이 있으면 테두리 안쪽에 사진을 넣고 사람 모양은 숨긴다
		const bool HasPortrait{Item.mPortrait != nullptr};

		if (HasPortrait) {
			const float PortraitSize{Size * (1.0f - 2.0f * OutlineRatio)};
			PlaceCenteredAt(*Item.mPortrait, X, Y, PortraitSize, PortraitSize);
			Item.mPortrait->SetCornerRadius(PortraitSize * 0.5f);
			Item.mPortrait->SetColorAndOpacity(Saved ? PortraitSavedTint : Dead ? PortraitDeadTint : PortraitWaitingTint);
		}

		SetShown(Item.mHead, !HasPortrait);
		SetShown(Item.mBody, !HasPortrait);

		const float HeadSize{Size * HeadRatio};
		PlaceCenteredAt(*Item.mHead, X, Top + Size * HeadTopRatio + HeadSize * 0.5f, HeadSize, HeadSize);
		Item.mHead->SetCornerRadius(HeadSize * 0.5f);
		Item.mHead->SetColorAndOpacity(Person);

		const float BodyHeight{Size * BodyHeightRatio};
		PlaceCenteredAt(*Item.mBody, X, Top + Size * BodyTopRatio + BodyHeight * 0.5f, Size * BodyWidthRatio, BodyHeight);
		Item.mBody->SetCornerRadius(BodyHeight);
		Item.mBody->SetColorAndOpacity(Person);

		const float CrossThickness{Size * CrossThicknessRatio};

		for (Engine::UImage* Stroke : {Item.mCrossA, Item.mCrossB}) {
			SetShown(Stroke, Dead);
			PlaceCenteredAt(*Stroke, X, Y, Size * CrossLengthRatio, CrossThickness);
			Stroke->SetCornerRadius(CrossThickness * 0.5f);
		}
	}

	void UVipStatusWidget::UpdatePop(float DeltaTime) {
		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxStepSeconds) : 0.0f};

		for (FItem& Item : mItems) {
			if (Item.mPopElapsed >= PopSeconds) {
				continue;
			}

			Item.mPopElapsed = std::min(Item.mPopElapsed + Step, PopSeconds);
			ApplyItem(Item);
		}
	}

	void UVipStatusWidget::UpdateFade(float DeltaTime) {
		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxStepSeconds) : 0.0f};
		const float Target{mShouldShow ? 1.0f : 0.0f};
		const float MaxDelta{FadeSeconds > 0.0f ? Step / FadeSeconds : 1.0f};

		mShownAmount = mShownAmount < Target ? std::min(mShownAmount + MaxDelta, Target) : std::max(mShownAmount - MaxDelta, Target);

		if (mRootCanvas != nullptr) {
			mRootCanvas->SetRenderOpacity(mShownAmount);
		}
	}
}
