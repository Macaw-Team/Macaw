#include "Engine/Week15/ULevelSelectOverlayWidget.h"
#include "Engine/Week15/UControlsBarWidget.h"

#include "Asset/FAssetManager.h"
#include "Asset/UTexture2D.h"
#include "Core/FilePath.h"
#include "Core/Log/Log.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Core/Input.h"
#include "Engine/AHUD.h"
#include "Engine/FWorldContext.h"
#include "Engine/Subsystem/UScreenTransitionSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/UWorldSettings.h"
#include "Engine/UI/UBackgroundBlur.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UI/UTextBlock.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/UStageClearSubsystem.h"
#include "Engine/Week15/UVipRecordSubsystem.h"
#include "Engine/Week15/Week15Levels.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace Engine {
	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogLevelSelect, Log, All);

		// 배경 흐림 세기(화면 픽셀 표준편차)
		constexpr float BlurStrength{24.0f};
		// 흐린 배경 위에 덮는 어두운 색(알파가 어둡기)
		const FVector4 DimColor{0.04f, 0.07f, 0.11f, 0.35f};

		// 등장 연출 전체 길이(초)
		constexpr float IntroSeconds{0.5f};
		// 닫는 연출 길이(초). 조작 안내 띠가 내려가는 시간과 같다
		constexpr float CloseSeconds{0.35f};

		// 선택을 한 칸 옮길 때 노드 위치·크기가 바뀌는 시간(초)
		constexpr float MoveSeconds{0.3f};

		// 등장 연출 구간(전체 길이 대비 비율): 흐림·어둡기는 처음부터 이 비율까지, 노드는 이 비율부터 끝까지 나타난다
		constexpr float BackgroundEndRatio{0.6f};
		constexpr float ContentStartRatio{0.3f};
		// 노드 묶음이 커지기 시작하는 배율
		constexpr float ContentStartScale{0.85f};
		// 오버레이를 띄운 첫 프레임처럼 긴 프레임이 연출을 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float MaxIntroStepSeconds{1.0f / 30.0f};

		// 0~1 구간 진행률을 끝으로 갈수록 느려지게 바꾼다(ease-out cubic)
		float EaseOutCubic(float Alpha) {
			const float Inverse{1.0f - std::clamp(Alpha, 0.0f, 1.0f)};

			return 1.0f - Inverse * Inverse * Inverse;
		}

		float Lerp(float From, float To, float Alpha) {
			return From + (To - From) * Alpha;
		}

		FVector4 Lerp(const FVector4& From, const FVector4& To, float Alpha) {
			return {Lerp(From.x, To.x, Alpha), Lerp(From.y, To.y, Alpha), Lerp(From.z, To.z, Alpha), Lerp(From.w, To.w, Alpha)};
		}

		// Elapsed가 [Start, End] 구간에서 차지하는 진행률(0~1)
		float RangeProgress(float Elapsed, float Start, float End) {
			return End > Start ? std::clamp((Elapsed - Start) / (End - Start), 0.0f, 1.0f) : 1.0f;
		}

		// 노드 지름(px): 선택, 클리어·현재, 잠김
		constexpr float SelectedDiameter{700.0f};
		constexpr float NodeDiameter{130.0f};
		constexpr float LockedDiameter{60.0f};
		// 이웃 노드 중심 사이 거리(px). 선택 노드가 커져도 이웃과의 틈이 전과 같도록 반지름이 는 만큼 더 벌린다
		constexpr float NodeSpacing{605.0f};
		constexpr float OutlineThickness{6.0f};
		// 노드 사이 선 두께와 노드 가장자리와의 간격(px)
		constexpr float LineThickness{3.0f};
		constexpr float LineGap{28.0f};

		// 선택 노드 안 글자(px). 단계 번호는 이름 위에 작게 쓴다
		constexpr float StageFontSize{44.0f};
		constexpr float NameFontSize{88.0f};
		constexpr float StageLabelY{-96.0f};
		constexpr float NameLabelY{12.0f};
		// 기록 배지(구출·추락): 선택 노드 동그라미 위 가장자리에 걸쳐 나란히 놓는다
		constexpr float BadgeWidth{230.0f};
		constexpr float BadgeHeight{68.0f};
		constexpr float BadgeGap{24.0f};
		constexpr float BadgeOutline{3.0f};
		constexpr float BadgeIconSize{48.0f};
		constexpr float BadgeIconInset{12.0f};
		constexpr float BadgeLabelFontSize{22.0f};
		constexpr float BadgeCountFontSize{34.0f};
		constexpr float BadgeTextInset{18.0f};
		// 배지 판 색(어두운 유리)과 글자 색. 아이콘은 VIP 칸과 같은 색을 쓴다
		const FVector4 BadgePanelColor{0.055f, 0.075f, 0.11f, 0.88f};
		const FVector4 BadgeLabelColor{0.78f, 0.8f, 0.84f, 1.0f};
		const FVector4 BadgeSavedCount{0.427f, 1.0f, 0.573f, 1.0f};
		const FVector4 BadgeFellCount{1.0f, 0.416f, 0.373f, 1.0f};
		constexpr float LabelHeightPerFontSize{1.5f};
		constexpr float LabelSidePadding{60.0f};

		const FVector4 White{1.0f, 1.0f, 1.0f, 1.0f};
		const FVector4 Yellow{1.0f, 0.93f, 0.3f, 1.0f};
		const FVector4 Transparent{0.0f, 0.0f, 0.0f, 0.0f};
		// 썸네일 위 글자가 읽히도록 썸네일을 조금 어둡게 한다
		const FVector4 SelectedThumbnailTint{0.75f, 0.75f, 0.75f, 1.0f};
		const FVector4 ThumbnailTint{0.9f, 0.9f, 0.9f, 1.0f};
		// 썸네일이 없을 때 채우는 색
		const FVector4 EmptyNodeFill{0.12f, 0.15f, 0.2f, 1.0f};

		// 오버레이 위젯 트리의 층(ZOrder)
		constexpr Int32 BlurZOrder{0};
		constexpr Int32 DimZOrder{1};
		constexpr Int32 LineZOrder{2};
		constexpr Int32 NodeZOrder{3};
		constexpr Int32 LabelZOrder{4};
		constexpr Int32 ControlsBarZOrder{5};

		// VIP 칸 지름(px): 선택하지 않은 노드, 선택한 노드. 칸 사이 간격과 노드 가장자리와의 간격
		constexpr float VipIconSize{32.0f};
		constexpr float SelectedVipIconSize{100.0f};
		constexpr float VipIconGap{10.0f};
		constexpr float VipRowGap{16.0f};
		// 선택한 노드에서 VIP 칸 중심 사이 거리(이름이 겹치지 않을 만큼). 이름 글자 크기와 칸과의 간격
		constexpr float SelectedVipPitch{150.0f};
		constexpr float VipNameFontSize{24.0f};
		constexpr float VipNameGap{8.0f};
		// 칸 지름에 대한 비율: 테두리, 빛 번짐, 머리, 몸, X 획, "?" 글자
		constexpr float VipOutlineRatio{0.07f};
		constexpr float VipGlowRatio{1.45f};
		constexpr float VipHeadRatio{0.24f};
		constexpr float VipHeadTopRatio{0.29f};
		constexpr float VipBodyWidthRatio{0.44f};
		constexpr float VipBodyHeightRatio{0.21f};
		constexpr float VipBodyTopRatio{0.56f};
		constexpr float VipCrossLengthRatio{0.72f};
		constexpr float VipCrossThicknessRatio{0.13f};
		constexpr float VipMarkFontRatio{0.55f};

		// VIP 칸 색: 구조 대기, 구출, 추락, 모름(잠긴 스테이지)
		const FVector4 VipWaitingFill{0.478f, 0.502f, 0.549f, 1.0f};
		const FVector4 VipWaitingOutline{0.639f, 0.663f, 0.706f, 1.0f};
		const FVector4 VipWaitingPerson{0.902f, 0.91f, 0.925f, 1.0f};
		const FVector4 VipSavedFill{0.302f, 1.0f, 0.486f, 1.0f};
		const FVector4 VipSavedOutline{0.722f, 1.0f, 0.796f, 1.0f};
		const FVector4 VipSavedPerson{0.059f, 0.239f, 0.118f, 1.0f};
		const FVector4 VipSavedGlow{0.302f, 1.0f, 0.486f, 0.55f};
		const FVector4 VipDeadFill{0.227f, 0.247f, 0.29f, 1.0f};
		const FVector4 VipDeadOutline{0.337f, 0.361f, 0.408f, 1.0f};
		const FVector4 VipDeadPerson{0.42f, 0.447f, 0.502f, 1.0f};
		const FVector4 VipDeadCross{1.0f, 0.231f, 0.188f, 1.0f};
		// VIP 사진에 곱하는 색. 구출·대기는 그대로, 추락은 어둡게 빼서 X가 잘 보이게 한다
		const FVector4 VipPortraitSavedTint{1.0f, 1.0f, 1.0f, 1.0f};
		const FVector4 VipPortraitWaitingTint{1.0f, 1.0f, 1.0f, 1.0f};
		const FVector4 VipPortraitDeadTint{0.35f, 0.35f, 0.38f, 1.0f};
		const FVector4 VipUnknownFill{0.078f, 0.094f, 0.125f, 0.55f};
		const FVector4 VipUnknownMark{0.835f, 0.851f, 0.878f, 1.0f};

		// 말풍선: 크기, VIP 줄과의 간격, 꼬리 크기, 글자 크기와 색
		constexpr float BubbleWidth{190.0f};
		constexpr float BubbleHeight{50.0f};
		constexpr float BubbleCornerRadius{18.0f};
		constexpr float BubbleGap{22.0f};
		constexpr float BubbleTailSize{16.0f};
		constexpr float BubbleFontSize{22.0f};
		const FVector4 BubbleTextColor{0.11f, 0.125f, 0.161f, 1.0f};

		// 이미 올라와 있던 조작 안내 띠가 다 내려간 뒤에 올라오도록 기다리는 시간(초). 띠가 내려가는 시간과 같다
		constexpr float ControlsBarDelaySeconds{0.35f};

		Core::FString MakeStageLabel(Int32 Index) {
			const Int32 Number{Index + 1};

			return Core::FString{"STAGE "} + (Number < 10 ? "0" : "") + std::to_string(Number);
		}

		void PlaceCentered(Engine::UWidget* Widget, float CenterX, float CenterY, float Width, float Height) {
			if (Widget == nullptr) {
				return;
			}

			Widget->SetAnchors({0.5f, 0.5f}, {0.5f, 0.5f});
			Widget->SetAlignment({0.5f, 0.5f});
			Widget->SetOffsets(CenterX, CenterY, Width, Height);
		}

		// 오버레이에 올리는 장식용 위젯(포인터 판정 없음)
		template <typename TWidget>
		TWidget* AddDecoration(Engine::UCanvasPanel& Canvas, const char* Name, Int32 ZOrder) {
			std::unique_ptr<TWidget> Widget{CoreUObject::NewObject<TWidget>()};
			Widget->SetName(Name);
			Widget->SetZOrder(ZOrder);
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

		// 아직 구하지 못한 VIP인지. 기록이 없는 VIP도 구조를 기다리는 것으로 본다
		bool IsVipWaiting(Engine::EVipStatus Status) {
			return Status == Engine::EVipStatus::Unknown || Status == Engine::EVipStatus::Waiting;
		}
	}

	ULevelSelectOverlayWidget::ULevelSelectOverlayWidget() = default;

	ULevelSelectOverlayWidget::~ULevelSelectOverlayWidget() = default;

	void ULevelSelectOverlayWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}

		ResetState();
	}

	void ULevelSelectOverlayWidget::ResetState() {
		mTravelling = false;
		mInputReady = false;
		mClosing = false;

		// 첫 프레임부터 연출 시작 상태(투명)로 그린다
		mIntroElapsed = 0.0f;
		mIntroFinished = false;
		mSelectionTweening = false;
		UpdateIntro(0.0f);
		UpdateSelectionTween(0.0f);
		ApplyLayout();
	}

	void ULevelSelectOverlayWidget::UpdateIntro(float DeltaTime) {
		if (mIntroFinished && !mClosing) {
			return;
		}

		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxIntroStepSeconds) : 0.0f};
		const float Duration{IntroSeconds};
		// 닫는 중에는 CloseSeconds 동안 등장 연출 전체를 거꾸로 되감는다
		mIntroElapsed = mClosing
			? std::max(mIntroElapsed - Step * Duration / CloseSeconds, 0.0f)
			: std::min(mIntroElapsed + Step, Duration);

		const float BackgroundAlpha{EaseOutCubic(RangeProgress(mIntroElapsed, 0.0f, Duration * BackgroundEndRatio))};
		const float ContentAlpha{EaseOutCubic(RangeProgress(mIntroElapsed, Duration * ContentStartRatio, Duration))};

		if (mBlur != nullptr) {
			mBlur->SetRenderOpacity(BackgroundAlpha);
		}

		if (mDim != nullptr) {
			mDim->SetRenderOpacity(BackgroundAlpha);
		}

		mContentOpacity = ContentAlpha;
		mContentScale = ContentStartScale + (1.0f - ContentStartScale) * ContentAlpha;
		mIntroFinished = mIntroElapsed >= Duration;

		if (mClosing && mIntroElapsed <= 0.0f) {
			mClosing = false;
			// HUD가 위젯 목록을 도는 중이라 스스로 빠질 수 없으므로 숨기기만 한다
			SetVisibility(Engine::ESlateVisibility::Collapsed);
		}
	}

	void ULevelSelectOverlayWidget::BeginClose() {
		mClosing = true;

		if (mControlsBar != nullptr) {
			mControlsBar->SlideOut();
		}
	}

	void ULevelSelectOverlayWidget::UpdateSelectionTween(float DeltaTime) {
		if (!mSelectionTweening) {
			mVisualIndex = static_cast<float>(mSelectedIndex);
			return;
		}

		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxIntroStepSeconds) : 0.0f};
		const float Duration{MoveSeconds};
		mSelectionTweenElapsed = std::min(mSelectionTweenElapsed + Step, Duration);

		const float Alpha{EaseOutCubic(mSelectionTweenElapsed / Duration)};
		mVisualIndex = Lerp(mSelectionTweenFrom, static_cast<float>(mSelectedIndex), Alpha);
		mSelectionTweening = mSelectionTweenElapsed < Duration;
	}

	void ULevelSelectOverlayWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		UpdateIntro(DeltaTime);
		UpdateSelectionTween(DeltaTime);
		ApplyLayout();

		if (mInputReady) {
			HandleInput();
		} else {
			mInputReady = true;
		}
	}

	bool ULevelSelectOverlayWidget::CanAcceptInput() const {
		return mInputReady && !mTravelling && !mClosing && IsOpen();
	}

	bool ULevelSelectOverlayWidget::HandlePointerDown(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) {
		if (!CanAcceptInput()) {
			// 떠 있는 동안에는 아래 위젯으로 클릭이 새지 않게 막는다
			return IsOpen();
		}

		// 화면 가운데(선택 노드 중심) 기준 좌표
		const float OffsetX{PointerPosition.x - (AllocatedRect.mX + AllocatedRect.mWidth * 0.5f)};
		const float OffsetY{PointerPosition.y - (AllocatedRect.mY + AllocatedRect.mHeight * 0.5f)};
		const Int32 Index{FindNodeAt(OffsetX, OffsetY)};

		if (Index < 0 || Index > GetLastSelectableIndex()) {
			return true;
		}

		if (Index == mSelectedIndex) {
			mTravelling = TravelToSelected();
		} else {
			MoveSelection(Index - mSelectedIndex);
		}

		return true;
	}

	float ULevelSelectOverlayWidget::GetNodeDiameter(Int32 Index) const {
		// 선택 이동 중에는 정수가 아닌 위치를 지나므로 노드마다 "선택된 정도"(0~1)를 구해 크기를 섞는다
		const float Weight{std::clamp(1.0f - std::abs(static_cast<float>(Index) - mVisualIndex), 0.0f, 1.0f)};
		const float Base{Index > GetLastSelectableIndex() ? LockedDiameter : NodeDiameter};

		return Lerp(Base, SelectedDiameter, Weight) * mContentScale;
	}

	float ULevelSelectOverlayWidget::GetNodeCenterX(Int32 Index) const {
		// 선택 위치를 화면 가운데에 두고 나머지는 같은 간격으로 늘어놓는다
		return (static_cast<float>(Index) - mVisualIndex) * NodeSpacing * mContentScale;
	}

	Int32 ULevelSelectOverlayWidget::FindNodeAt(float OffsetX, float OffsetY) const {
		for (Int32 Index{}; Index < static_cast<Int32>(mNodes.size()); ++Index) {
			const float DeltaX{OffsetX - GetNodeCenterX(Index)};
			const float Radius{GetNodeDiameter(Index) * 0.5f};

			if (DeltaX * DeltaX + OffsetY * OffsetY <= Radius * Radius) {
				return Index;
			}
		}

		return -1;
	}

	void ULevelSelectOverlayWidget::SetCanClose(bool CanClose) {
		mCanClose = CanClose;
	}

	void ULevelSelectOverlayWidget::SetIgnoreInputWhilePaused(bool Ignore) {
		mIgnoreInputWhilePaused = Ignore;
	}

	void ULevelSelectOverlayWidget::Reopen() {
		if (mRootCanvas == nullptr) {
			return;
		}

		ResetState();

		if (mControlsBar != nullptr) {
			mControlsBar->RestartIntro();
		}

		SetVisibility(Engine::ESlateVisibility::Visible);
	}

	bool ULevelSelectOverlayWidget::IsOpen() const {
		return IsRendered();
	}

	void ULevelSelectOverlayWidget::HandleInput() {
		if (mTravelling || mClosing || !IsOpen()) {
			return;
		}

		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

		if (Input == nullptr || (mIgnoreInputWhilePaused && World->GetPlayState() == Engine::EWorldPlayState::Paused)) {
			return;
		}

		const auto Pressed = [Input](Core::EKey Key) {
			return Input->WasPressed(Key, Core::EInputRoute::Game);
		};

		// TEMP: 디버그용 모든 스테이지 열기(F7). 진행 기록에 남아 다른 메뉴에서도 열린다
		// F8은 에디터의 PIE 빠져나오기(Eject)와 겹쳐 쓰지 않는다
		if (Pressed(Core::EKey::F7)) {
			const Engine::UGameInstance* GameInstance{World->GetGameInstance()};

			if (Engine::UVipRecordSubsystem* Records{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UVipRecordSubsystem>() : nullptr}) {
				Records->UnlockAllLevels();
			}
		}

		if (mCanClose && Pressed(Core::EKey::Escape)) {
			BeginClose();
		} else if (Pressed(Core::EKey::Left) || Pressed(Core::EKey::A)) {
			MoveSelection(-1);
		} else if (Pressed(Core::EKey::Right) || Pressed(Core::EKey::D)) {
			MoveSelection(1);
		} else if (Pressed(Core::EKey::Enter) || Pressed(Core::EKey::Space)) {
			// 좌클릭은 HandlePointerDown에서 누른 위치에 따라 처리한다
			mTravelling = TravelToSelected();
		}
	}

	bool ULevelSelectOverlayWidget::TravelToSelected() {
		const Core::FString TargetScenePath{GetSelectedScenePath()};
		const Engine::AHUD* Hud{GetOwningHUD()};
		Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};

		if (World == nullptr || TargetScenePath.empty()) {
			return false;
		}

		const Engine::UWorldSettings* WorldSettings{World->GetWorldSettings()};

		Engine::FLevelTransitionRequest Request{};
		Request.mMode = WorldSettings != nullptr ? WorldSettings->GetDefaultTransitionMode() : Engine::ELevelTransitionMode::Direct;
		Request.mTargetScenePath = TargetScenePath;

		Engine::UGameInstance* GameInstance{World->GetGameInstance()};
		Engine::UScreenTransitionSubsystem* ScreenTransition{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UScreenTransitionSubsystem>() : nullptr};

		// 이미 다른 전환 중이면 끝날 때까지 확정을 받지 않는다
		if (ScreenTransition != nullptr && ScreenTransition->IsTransitioning()) {
			return false;
		}

		const bool Accepted{ScreenTransition != nullptr ? ScreenTransition->StartWipeTransition(Request) : World->RequestLevelTransitionWithConfig(Request)};

		if (!Accepted) {
			MACAW_LOG(LogLevelSelect, Warning, "[LevelSelect] Transition to '{}' was rejected", TargetScenePath);
		}

		return Accepted;
	}

	void ULevelSelectOverlayWidget::SetNextLevelIndex(Int32 NextIndex) {
		const Int32 LevelCount{static_cast<Int32>(Week15::GetLevels().size())};

		mNextIndex = NextIndex >= 0 && NextIndex < LevelCount ? NextIndex : -1;
		mSelectedIndex = mNextIndex >= 0 ? mNextIndex : std::max(LevelCount - 1, 0);
		// 처음 정하는 선택은 연출 없이 바로 그 위치에 둔다
		mSelectionTweening = false;
		mVisualIndex = static_cast<float>(mSelectedIndex);

		if (mRootCanvas != nullptr) {
			ApplyLayout();
		}
	}

	void ULevelSelectOverlayWidget::SetSelectedLevelIndex(Int32 Index) {
		mSelectedIndex = std::clamp(Index, 0, GetLastSelectableIndex());
		mSelectionTweening = false;
		mVisualIndex = static_cast<float>(mSelectedIndex);

		if (mRootCanvas != nullptr) {
			ApplyLayout();
		}
	}

	bool ULevelSelectOverlayWidget::MoveSelection(Int32 Delta) {
		const Int32 Target{std::clamp(mSelectedIndex + Delta, 0, GetLastSelectableIndex())};

		if (Target == mSelectedIndex) {
			return false;
		}

		// 연출 중에 다시 옮겨도 지금 보이는 위치에서 새 목표로 이어서 움직인다
		mSelectedIndex = Target;
		mSelectionTweenFrom = mVisualIndex;
		mSelectionTweenElapsed = 0.0f;
		mSelectionTweening = true;

		return true;
	}

	Core::FString ULevelSelectOverlayWidget::GetSelectedScenePath() const {
		const Core::TArray<Week15::FLevelInfo>& Levels{Week15::GetLevels()};

		if (mSelectedIndex < 0 || mSelectedIndex >= static_cast<Int32>(Levels.size())) {
			return {};
		}

		return Levels[static_cast<std::size_t>(mSelectedIndex)].mScenePath;
	}

	Int32 ULevelSelectOverlayWidget::GetLastSelectableIndex() const {
		const Int32 LevelCount{static_cast<Int32>(Week15::GetLevels().size())};

		// 다음 스테이지가 없으면 모두 클리어한 것으로 보고 전부 고를 수 있다
		const Int32 FromNext{mNextIndex >= 0 ? mNextIndex : std::max(LevelCount - 1, 0)};

		// 진행 기록으로 더 뒤까지 열렸으면 그만큼 고를 수 있다
		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		const Engine::UVipRecordSubsystem* Records{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UVipRecordSubsystem>() : nullptr};
		const Int32 FromRecords{Records != nullptr ? Records->GetLastUnlockedLevelIndex() : 0};

		return std::min(std::max(FromNext, FromRecords), std::max(LevelCount - 1, 0));
	}

	void ULevelSelectOverlayWidget::BuildWidgetTree() {
		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("LevelSelectCanvas");
		Canvas->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Canvas->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		// 화면 전체를 흐리고 그 위를 살짝 어둡게 덮는다
		std::unique_ptr<Engine::UBackgroundBlur> Blur{CoreUObject::NewObject<Engine::UBackgroundBlur>()};
		Blur->SetName("LevelSelectBlur");
		Blur->SetBlurStrength(BlurStrength);
		Blur->SetZOrder(BlurZOrder);
		Blur->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Blur->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mBlur = Blur.get();
		mRootCanvas->AddChild(std::move(Blur));

		std::unique_ptr<Engine::UImage> Dim{CoreUObject::NewObject<Engine::UImage>()};
		Dim->SetName("LevelSelectDim");
		Dim->SetColorAndOpacity(DimColor);
		Dim->SetZOrder(DimZOrder);
		Dim->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Dim->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mDim = Dim.get();
		mRootCanvas->AddChild(std::move(Dim));

		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};
		const Core::TArray<Week15::FLevelInfo>& Levels{Week15::GetLevels()};

		for (std::size_t Index{}; Index < Levels.size(); ++Index) {
			const Week15::FLevelInfo& Level{Levels[Index]};

			std::unique_ptr<Engine::UImage> Image{CoreUObject::NewObject<Engine::UImage>()};
			Image->SetName("LevelSelectNode");
			Image->SetZOrder(NodeZOrder);
			Image->SetOutlineThickness(OutlineThickness);

			if (Assets != nullptr && Level.mThumbnailPath != nullptr) {
				Core::FString Error{};

				if (Asset::UTexture2D* Texture{Assets->LoadTexture(Core::FilePath::FromUtf8(Level.mThumbnailPath), Error)}) {
					Image->SetTexture(Texture);
					Image->SetUVRect(Level.mThumbnailUVRect);
				} else {
					MACAW_LOG(LogLevelSelect, Warning, "[LevelSelect] Cannot load thumbnail '{}': {}", Level.mThumbnailPath, Error);
				}
			}

			mNodes.push_back({Image.get()});
			mRootCanvas->AddChild(std::move(Image));

			if (Index + 1 < Levels.size()) {
				std::unique_ptr<Engine::UImage> Line{CoreUObject::NewObject<Engine::UImage>()};
				Line->SetName("LevelSelectLine");
				Line->SetZOrder(LineZOrder);
				mLines.push_back(Line.get());
				mRootCanvas->AddChild(std::move(Line));
			}
		}

		BuildVipWidgets(World);

		std::unique_ptr<Engine::UTextBlock> StageLabel{CoreUObject::NewObject<Engine::UTextBlock>()};
		StageLabel->SetName("LevelSelectStageLabel");
		StageLabel->SetFontSize(StageFontSize);
		StageLabel->SetColorAndOpacity(White);
		StageLabel->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Center);
		StageLabel->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
		StageLabel->SetZOrder(LabelZOrder);
		mStageLabel = StageLabel.get();
		mRootCanvas->AddChild(std::move(StageLabel));

		std::unique_ptr<Engine::UTextBlock> NameLabel{CoreUObject::NewObject<Engine::UTextBlock>()};
		NameLabel->SetName("LevelSelectNameLabel");
		NameLabel->SetFontSize(NameFontSize);
		NameLabel->SetColorAndOpacity(White);
		NameLabel->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Center);
		NameLabel->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
		NameLabel->SetZOrder(LabelZOrder);
		mNameLabel = NameLabel.get();
		mRootCanvas->AddChild(std::move(NameLabel));

		BuildRecordBadges();

		// 흐린 배경 위에 보이도록 띠를 오버레이 안에 둔다. HUD에 직접 올리지 않으므로 소유 HUD와 초기화를 여기서 챙긴다
		std::unique_ptr<Engine::UControlsBarWidget> ControlsBar{CoreUObject::NewObject<Engine::UControlsBarWidget>()};
		ControlsBar->SetName("LevelSelectControlsBar");
		ControlsBar->SetOwningHUD(GetOwningHUD());
		ControlsBar->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		ControlsBar->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		ControlsBar->SetZOrder(ControlsBarZOrder);
		ControlsBar->SetPromptSet(Engine::EControlsPromptSet::LevelSelect);
		ControlsBar->SetIntroDelay(ControlsBarDelaySeconds);
		ControlsBar->NativeConstruct();
		mControlsBar = ControlsBar.get();
		mRootCanvas->AddChild(std::move(ControlsBar));
	}

	void ULevelSelectOverlayWidget::ApplyLayout() {
		const Core::TArray<Week15::FLevelInfo>& Levels{Week15::GetLevels()};
		const Int32 LastSelectable{GetLastSelectableIndex()};

		const auto IsLocked = [LastSelectable](Int32 Index) {
			return Index > LastSelectable;
		};

		// 노드 묶음 전체를 화면 가운데 기준으로 mContentScale만큼 키우거나 줄인다
		const float Scale{mContentScale};
		// 선택 이동 중에는 정수가 아닌 위치를 지나므로 노드마다 "선택된 정도"(0~1)를 구해 색을 섞는다
		const float Visual{mVisualIndex};

		const auto SelectionWeightOf = [Visual](Int32 Index) {
			return std::clamp(1.0f - std::abs(static_cast<float>(Index) - Visual), 0.0f, 1.0f);
		};


		for (std::size_t Slot{}; Slot < mNodes.size(); ++Slot) {
			Engine::UImage* Image{mNodes[Slot].mImage};

			if (Image == nullptr) {
				continue;
			}

			const Int32 Index{static_cast<Int32>(Slot)};
			const float Diameter{GetNodeDiameter(Index)};
			const float Weight{SelectionWeightOf(Index)};
			const bool HasThumbnail{Image->GetTexture() != nullptr};

			PlaceCentered(Image, GetNodeCenterX(Index), 0.0f, Diameter, Diameter);
			Image->SetRenderOpacity(mContentOpacity);
			Image->SetCornerRadius(Diameter * 0.5f);
			Image->SetOutlineThickness(OutlineThickness * Scale);
			Image->SetOutlineColor(Lerp(White, Yellow, Weight));

			if (IsLocked(Index)) {
				// 잠긴 스테이지는 속이 빈 링
				Image->SetColorAndOpacity(Transparent);
			} else if (HasThumbnail) {
				Image->SetColorAndOpacity(Lerp(ThumbnailTint, SelectedThumbnailTint, Weight));
			} else {
				Image->SetColorAndOpacity(EmptyNodeFill);
			}
		}

		for (std::size_t Slot{}; Slot < mLines.size(); ++Slot) {
			Engine::UImage* Line{mLines[Slot]};

			if (Line == nullptr) {
				continue;
			}

			const Int32 Left{static_cast<Int32>(Slot)};
			const Int32 Right{Left + 1};
			const float StartX{GetNodeCenterX(Left) + GetNodeDiameter(Left) * 0.5f + LineGap * Scale};
			const float EndX{GetNodeCenterX(Right) - GetNodeDiameter(Right) * 0.5f - LineGap * Scale};
			const float Length{std::max(EndX - StartX, 0.0f)};

			PlaceCentered(Line, (StartX + EndX) * 0.5f, 0.0f, Length, LineThickness * Scale);
			Line->SetRenderOpacity(mContentOpacity);
			// 두 끝이 모두 열린 구간은 노란색으로 이어 진행 경로를 보여 준다
			Line->SetColorAndOpacity(IsLocked(Right) ? White : Yellow);
		}

		// 글자는 선택 위치에 가장 가까운 노드에 붙고, 노드 사이 가운데에 가까울수록 흐려져 이름이 바뀔 때 교차해서 보인다
		const Int32 LabelIndex{static_cast<Int32>(std::lround(Visual))};
		const bool HasLabel{LabelIndex >= 0 && LabelIndex < static_cast<Int32>(Levels.size())};
		const float LabelOpacity{mContentOpacity * std::clamp(1.0f - 2.0f * std::abs(static_cast<float>(LabelIndex) - Visual), 0.0f, 1.0f)};
		const float LabelX{HasLabel ? GetNodeCenterX(LabelIndex) : 0.0f};
		const float LabelWidth{(SelectedDiameter - LabelSidePadding * 2.0f) * Scale};
		const Engine::ESlateVisibility LabelVisibility{HasLabel ? Engine::ESlateVisibility::HitTestInvisible : Engine::ESlateVisibility::Collapsed};

		if (mStageLabel != nullptr) {
			mStageLabel->SetVisibility(LabelVisibility);
			mStageLabel->SetText(HasLabel ? MakeStageLabel(LabelIndex) : Core::FString{});
			mStageLabel->SetFontSize(StageFontSize * Scale);
			mStageLabel->SetRenderOpacity(LabelOpacity);
			PlaceCentered(mStageLabel, LabelX, StageLabelY * Scale, LabelWidth, StageFontSize * Scale * LabelHeightPerFontSize);
		}

		if (mNameLabel != nullptr) {
			mNameLabel->SetVisibility(LabelVisibility);
			mNameLabel->SetText(HasLabel ? Core::FString{Levels[static_cast<std::size_t>(LabelIndex)].mDisplayName} : Core::FString{});
			mNameLabel->SetFontSize(NameFontSize * Scale);
			mNameLabel->SetRenderOpacity(LabelOpacity);
			PlaceCentered(mNameLabel, LabelX, NameLabelY * Scale, LabelWidth, NameFontSize * Scale * LabelHeightPerFontSize);
		}

		// 그 스테이지의 최근 클리어 기록(구출·추락)을 동그라미 위 가장자리 배지로 보인다
		ApplyRecordLayout(HasLabel, LabelIndex, LabelX, LabelOpacity, Scale);

		ApplyVipLayout();
	}

	void ULevelSelectOverlayWidget::BuildRecordBadges() {
		for (Int32 Slot{}; Slot < 2; ++Slot) {
			const bool Saved{Slot == 0};
			FRecordBadge& Badge{mRecordBadges[Slot]};

			// 같은 층에서는 먼저 넣은 위젯이 아래에 그려진다
			Badge.mPanel = AddDecoration<Engine::UImage>(*mRootCanvas, "LevelSelectRecordPanel", LabelZOrder);
			Badge.mPanel->SetColorAndOpacity(BadgePanelColor);
			Badge.mPanel->SetOutlineColor(Saved ? VipSavedOutline : VipDeadOutline);

			Badge.mIcon = AddDecoration<Engine::UImage>(*mRootCanvas, "LevelSelectRecordIcon", LabelZOrder);
			Badge.mIcon->SetColorAndOpacity(Saved ? VipSavedFill : VipDeadFill);
			Badge.mIcon->SetOutlineColor(Saved ? VipSavedOutline : VipDeadOutline);

			Badge.mHead = AddDecoration<Engine::UImage>(*mRootCanvas, "LevelSelectRecordHead", LabelZOrder);
			Badge.mHead->SetColorAndOpacity(Saved ? VipSavedPerson : VipDeadPerson);
			Badge.mBody = AddDecoration<Engine::UImage>(*mRootCanvas, "LevelSelectRecordBody", LabelZOrder);
			Badge.mBody->SetColorAndOpacity(Saved ? VipSavedPerson : VipDeadPerson);

			// 추락은 VIP 칸처럼 사람 위에 빨간 X를 겹친다
			if (!Saved) {
				Badge.mCrossA = AddDecoration<Engine::UImage>(*mRootCanvas, "LevelSelectRecordCross", LabelZOrder);
				Badge.mCrossA->SetColorAndOpacity(VipDeadCross);
				Badge.mCrossA->SetRenderAngle(45.0f);
				Badge.mCrossB = AddDecoration<Engine::UImage>(*mRootCanvas, "LevelSelectRecordCross", LabelZOrder);
				Badge.mCrossB->SetColorAndOpacity(VipDeadCross);
				Badge.mCrossB->SetRenderAngle(-45.0f);
			}

			Badge.mLabel = AddDecoration<Engine::UTextBlock>(*mRootCanvas, "LevelSelectRecordLabel", LabelZOrder);
			Badge.mLabel->SetText(Core::FString{Saved ? "구출" : "추락"});
			Badge.mLabel->SetColorAndOpacity(BadgeLabelColor);
			Badge.mLabel->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Left);
			Badge.mLabel->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);

			Badge.mCount = AddDecoration<Engine::UTextBlock>(*mRootCanvas, "LevelSelectRecordCount", LabelZOrder);
			Badge.mCount->SetColorAndOpacity(Saved ? BadgeSavedCount : BadgeFellCount);
			Badge.mCount->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Right);
			Badge.mCount->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
		}
	}

	void ULevelSelectOverlayWidget::ApplyRecordLayout(bool HasLabel, Int32 LabelIndex, float CenterX, float Opacity, float Scale) {
		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		Uint32 Counts[2]{};
		// 기록이 없으면(아직 클리어 안 함, 앞 스테이지를 다시 해 지워짐) 배지를 숨긴다
		const bool Shown{HasLabel && Engine::UStageClearSubsystem::GetStageRecord(World, LabelIndex, Counts[0], Counts[1])};

		// 동그라미 맨 위 가장자리에 배지 가운데가 걸치게 두 개를 나란히 놓는다
		const float RingTop{HasLabel ? -GetNodeDiameter(LabelIndex) * 0.5f : 0.0f};
		const float Width{BadgeWidth * Scale};
		const float Height{BadgeHeight * Scale};
		const float IconSize{BadgeIconSize * Scale};

		for (Int32 Slot{}; Slot < 2; ++Slot) {
			FRecordBadge& Badge{mRecordBadges[Slot]};
			const float X{CenterX + (Slot == 0 ? -1.0f : 1.0f) * (Width + BadgeGap * Scale) * 0.5f};
			const float Left{X - Width * 0.5f};

			for (Engine::UWidget* Widget : {static_cast<Engine::UWidget*>(Badge.mPanel), static_cast<Engine::UWidget*>(Badge.mIcon), static_cast<Engine::UWidget*>(Badge.mHead),
					static_cast<Engine::UWidget*>(Badge.mBody), static_cast<Engine::UWidget*>(Badge.mCrossA), static_cast<Engine::UWidget*>(Badge.mCrossB),
					static_cast<Engine::UWidget*>(Badge.mLabel), static_cast<Engine::UWidget*>(Badge.mCount)}) {
				SetShown(Widget, Shown);

				if (Widget != nullptr) {
					Widget->SetRenderOpacity(Opacity);
				}
			}

			if (!Shown) {
				continue;
			}

			PlaceCentered(Badge.mPanel, X, RingTop, Width, Height);
			Badge.mPanel->SetCornerRadius(Height * 0.5f);
			Badge.mPanel->SetOutlineThickness(BadgeOutline * Scale);

			// 아이콘: VIP 칸과 같은 동그라미 + 사람 모양(추락은 빨간 X)
			const float IconX{Left + BadgeIconInset * Scale + IconSize * 0.5f};
			const float IconTop{RingTop - IconSize * 0.5f};
			PlaceCentered(Badge.mIcon, IconX, RingTop, IconSize, IconSize);
			Badge.mIcon->SetCornerRadius(IconSize * 0.5f);
			Badge.mIcon->SetOutlineThickness(std::max(IconSize * VipOutlineRatio, 1.0f));

			const float HeadSize{IconSize * VipHeadRatio};
			PlaceCentered(Badge.mHead, IconX, IconTop + IconSize * VipHeadTopRatio + HeadSize * 0.5f, HeadSize, HeadSize);
			Badge.mHead->SetCornerRadius(HeadSize * 0.5f);

			const float BodyHeight{IconSize * VipBodyHeightRatio};
			PlaceCentered(Badge.mBody, IconX, IconTop + IconSize * VipBodyTopRatio + BodyHeight * 0.5f, IconSize * VipBodyWidthRatio, BodyHeight);
			Badge.mBody->SetCornerRadius(BodyHeight);

			for (Engine::UImage* Stroke : {Badge.mCrossA, Badge.mCrossB}) {
				if (Stroke != nullptr) {
					const float Thickness{IconSize * VipCrossThicknessRatio};
					PlaceCentered(Stroke, IconX, RingTop, IconSize * VipCrossLengthRatio, Thickness);
					Stroke->SetCornerRadius(Thickness * 0.5f);
				}
			}

			// 글자: 아이콘 오른쪽에 이름, 오른쪽 끝에 숫자
			const float TextLeft{IconX + IconSize * 0.5f + 10.0f * Scale};
			const float TextRight{Left + Width - BadgeTextInset * Scale};
			const float TextWidth{std::max(TextRight - TextLeft, 1.0f)};

			Badge.mLabel->SetFontSize(BadgeLabelFontSize * Scale);
			PlaceCentered(Badge.mLabel, TextLeft + TextWidth * 0.5f, RingTop, TextWidth, Height);

			Badge.mCount->SetText(Core::FString{std::to_string(Counts[Slot])});
			Badge.mCount->SetFontSize(BadgeCountFontSize * Scale);
			PlaceCentered(Badge.mCount, TextLeft + TextWidth * 0.5f, RingTop, TextWidth, Height);
		}
	}

	void ULevelSelectOverlayWidget::BuildVipWidgets(const Engine::UWorld* World) {
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		const Engine::UVipRecordSubsystem* Records{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UVipRecordSubsystem>() : nullptr};
		const Int32 LevelCount{static_cast<Int32>(Week15::GetLevels().size())};

		for (Int32 LevelIndex{}; LevelIndex < LevelCount; ++LevelIndex) {
			const Int32 Count{Records != nullptr ? Records->GetVipCount(LevelIndex) : static_cast<Int32>(Week15::GetLevels()[static_cast<std::size_t>(LevelIndex)].mVips.size())};
			mVipCounts.push_back(Count);

			for (Int32 Slot{}; Slot < Count; ++Slot) {
				FVipWidgets Vip{};
				Vip.mStatus = Records != nullptr ? Records->GetVipStatus(LevelIndex, Slot) : Engine::EVipStatus::Unknown;
				// 같은 층에서는 먼저 넣은 위젯이 아래에 그려진다
				Vip.mGlow = AddDecoration<Engine::UImage>(*mRootCanvas, "LevelSelectVipGlow", LabelZOrder);
				Vip.mCircle = AddDecoration<Engine::UImage>(*mRootCanvas, "LevelSelectVipCircle", LabelZOrder);

				FVector4 PortraitUVRect{};

				if (Asset::UTexture2D* Portrait{Week15::LoadVipPortrait(World, LevelIndex, Slot, PortraitUVRect)}) {
					Vip.mPortrait = AddDecoration<Engine::UImage>(*mRootCanvas, "LevelSelectVipPortrait", LabelZOrder);
					Vip.mPortrait->SetTexture(Portrait);
					Vip.mPortrait->SetUVRect(PortraitUVRect);
				}

				Vip.mHead = AddDecoration<Engine::UImage>(*mRootCanvas, "LevelSelectVipHead", LabelZOrder);
				Vip.mBody = AddDecoration<Engine::UImage>(*mRootCanvas, "LevelSelectVipBody", LabelZOrder);
				Vip.mCrossA = AddDecoration<Engine::UImage>(*mRootCanvas, "LevelSelectVipCross", LabelZOrder);
				Vip.mCrossB = AddDecoration<Engine::UImage>(*mRootCanvas, "LevelSelectVipCross", LabelZOrder);
				Vip.mMark = AddDecoration<Engine::UTextBlock>(*mRootCanvas, "LevelSelectVipMark", LabelZOrder);
				Vip.mName = AddDecoration<Engine::UTextBlock>(*mRootCanvas, "LevelSelectVipName", LabelZOrder);
				Vip.mName->SetText(Week15::GetVipDisplayName(LevelIndex, Slot));
				Vip.mName->SetColorAndOpacity(White);
				Vip.mName->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Center);
				Vip.mName->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);

				Vip.mGlow->SetGradient(Engine::EWidgetGradientType::Radial, FVector4{VipSavedGlow.x, VipSavedGlow.y, VipSavedGlow.z, 0.0f}, 0.35f);
				Vip.mGlow->SetColorAndOpacity(VipSavedGlow);
				Vip.mCrossA->SetColorAndOpacity(VipDeadCross);
				Vip.mCrossA->SetRenderAngle(45.0f);
				Vip.mCrossB->SetColorAndOpacity(VipDeadCross);
				Vip.mCrossB->SetRenderAngle(-45.0f);
				Vip.mMark->SetText(Core::FString{"?"});
				Vip.mMark->SetColorAndOpacity(VipUnknownMark);
				Vip.mMark->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Center);
				Vip.mMark->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);

				mVips.push_back(Vip);
			}
		}

		// 말풍선은 흰 둥근 사각형과, 45도 돌린 작은 사각형으로 만든 꼬리
		mBubbleTail = AddDecoration<Engine::UImage>(*mRootCanvas, "LevelSelectBubbleTail", LabelZOrder);
		mBubbleTail->SetColorAndOpacity(White);
		mBubbleTail->SetRenderAngle(45.0f);
		mBubble = AddDecoration<Engine::UImage>(*mRootCanvas, "LevelSelectBubble", LabelZOrder);
		mBubble->SetColorAndOpacity(White);
		mBubbleText = AddDecoration<Engine::UTextBlock>(*mRootCanvas, "LevelSelectBubbleText", LabelZOrder);
		mBubbleText->SetText(Core::FString{"살려주세요..!"});
		mBubbleText->SetColorAndOpacity(BubbleTextColor);
		mBubbleText->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Center);
		mBubbleText->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
	}

	void ULevelSelectOverlayWidget::ApplyVipLayout() {
		const Int32 LastSelectable{GetLastSelectableIndex()};
		const float Scale{mContentScale};
		const float Opacity{mContentOpacity};
		std::size_t Cursor{};

		// 말풍선은 선택 위치에 가장 가까운 스테이지에 붙고, 이름 글자처럼 노드 사이에서 흐려진다
		const Int32 BubbleLevel{static_cast<Int32>(std::lround(mVisualIndex))};
		bool BubbleShown{};
		bool BubbleThanks{};
		float BubbleLeft{};
		float BubbleCenterY{};

		for (Int32 LevelIndex{}; LevelIndex < static_cast<Int32>(mVipCounts.size()); ++LevelIndex) {
			const Int32 Count{mVipCounts[static_cast<std::size_t>(LevelIndex)]};

			if (Count <= 0) {
				continue;
			}

			const bool Locked{LevelIndex > LastSelectable};
			const float Weight{std::clamp(1.0f - std::abs(static_cast<float>(LevelIndex) - mVisualIndex), 0.0f, 1.0f)};
			const float Size{Lerp(VipIconSize, SelectedVipIconSize, Weight) * Scale};
			// 선택될수록 칸 사이를 벌려 이름이 들어갈 자리를 만든다
			const float Pitch{Lerp(VipIconSize + VipIconGap, SelectedVipPitch, Weight) * Scale};
			const float RowWidth{static_cast<float>(Count - 1) * Pitch + Size};
			const float FirstX{GetNodeCenterX(LevelIndex) - RowWidth * 0.5f + Size * 0.5f};
			// 이름은 열린 스테이지에서 선택된 정도만큼 보인다
			const float NameOpacity{Locked ? 0.0f : Opacity * Weight};
			const float CenterY{GetNodeDiameter(LevelIndex) * 0.5f + VipRowGap * Scale + Size * 0.5f};
			bool AnyWaiting{};
			bool AnySaved{};

			for (Int32 Slot{}; Slot < Count && Cursor < mVips.size(); ++Slot, ++Cursor) {
				const FVipWidgets& Vip{mVips[Cursor]};
				const float CenterX{FirstX + static_cast<float>(Slot) * Pitch};
				const bool Unknown{Locked};
				const bool Saved{!Locked && Vip.mStatus == Engine::EVipStatus::Saved};
				const bool Dead{!Locked && Vip.mStatus == Engine::EVipStatus::Dead};

				AnyWaiting = AnyWaiting || (!Locked && IsVipWaiting(Vip.mStatus));
				AnySaved = AnySaved || Saved;

				const FVector4& Fill{Unknown ? VipUnknownFill : Saved ? VipSavedFill : Dead ? VipDeadFill : VipWaitingFill};
				const FVector4& Outline{Saved ? VipSavedOutline : Dead ? VipDeadOutline : VipWaitingOutline};
				const FVector4& Person{Saved ? VipSavedPerson : Dead ? VipDeadPerson : VipWaitingPerson};

				SetShown(Vip.mGlow, Saved);
				PlaceCentered(Vip.mGlow, CenterX, CenterY, Size * VipGlowRatio, Size * VipGlowRatio);
				Vip.mGlow->SetCornerRadius(Size * VipGlowRatio * 0.5f);
				Vip.mGlow->SetRenderOpacity(Opacity);

				PlaceCentered(Vip.mCircle, CenterX, CenterY, Size, Size);
				Vip.mCircle->SetCornerRadius(Size * 0.5f);
				Vip.mCircle->SetColorAndOpacity(Fill);
				Vip.mCircle->SetOutlineThickness(std::max(Size * VipOutlineRatio, 1.0f));
				Vip.mCircle->SetOutlineColor(Outline);
				Vip.mCircle->SetRenderOpacity(Opacity);

				const float Top{CenterY - Size * 0.5f};
				const float HeadSize{Size * VipHeadRatio};
				const float BodyHeight{Size * VipBodyHeightRatio};
				// 사진이 있으면 테두리 안쪽에 사진을 넣고 사람 모양은 숨긴다. 잠긴 스테이지는 사진도 숨겨 "?"만 보인다
				const bool ShowPortrait{Vip.mPortrait != nullptr && !Unknown};

				if (Vip.mPortrait != nullptr) {
					const float PortraitSize{Size - 2.0f * std::max(Size * VipOutlineRatio, 1.0f)};
					SetShown(Vip.mPortrait, ShowPortrait);
					PlaceCentered(Vip.mPortrait, CenterX, CenterY, PortraitSize, PortraitSize);
					Vip.mPortrait->SetCornerRadius(PortraitSize * 0.5f);
					Vip.mPortrait->SetColorAndOpacity(Saved ? VipPortraitSavedTint : Dead ? VipPortraitDeadTint : VipPortraitWaitingTint);
					Vip.mPortrait->SetRenderOpacity(Opacity);
				}

				SetShown(Vip.mHead, !Unknown && !ShowPortrait);
				PlaceCentered(Vip.mHead, CenterX, Top + Size * VipHeadTopRatio + HeadSize * 0.5f, HeadSize, HeadSize);
				Vip.mHead->SetCornerRadius(HeadSize * 0.5f);
				Vip.mHead->SetColorAndOpacity(Person);
				Vip.mHead->SetRenderOpacity(Opacity);

				// 몸은 위가 둥근 반원 모양 대신 모서리를 크게 둥글린 납작한 사각형
				SetShown(Vip.mBody, !Unknown && !ShowPortrait);
				PlaceCentered(Vip.mBody, CenterX, Top + Size * VipBodyTopRatio + BodyHeight * 0.5f, Size * VipBodyWidthRatio, BodyHeight);
				Vip.mBody->SetCornerRadius(BodyHeight);
				Vip.mBody->SetColorAndOpacity(Person);
				Vip.mBody->SetRenderOpacity(Opacity);

				const float CrossLength{Size * VipCrossLengthRatio};
				const float CrossThickness{Size * VipCrossThicknessRatio};

				for (Engine::UImage* Stroke : {Vip.mCrossA, Vip.mCrossB}) {
					SetShown(Stroke, Dead);
					PlaceCentered(Stroke, CenterX, CenterY, CrossLength, CrossThickness);
					Stroke->SetCornerRadius(CrossThickness * 0.5f);
					Stroke->SetRenderOpacity(Opacity);
				}

				SetShown(Vip.mMark, Unknown);
				Vip.mMark->SetFontSize(Size * VipMarkFontRatio);
				Vip.mMark->SetRenderOpacity(Opacity);
				PlaceCentered(Vip.mMark, CenterX, CenterY, Size, Size);

				const float NameFontSize{VipNameFontSize * Scale};
				SetShown(Vip.mName, NameOpacity > 0.0f);
				Vip.mName->SetFontSize(NameFontSize);
				Vip.mName->SetRenderOpacity(NameOpacity);
				PlaceCentered(Vip.mName, CenterX, CenterY + Size * 0.5f + VipNameGap * Scale + NameFontSize * LabelHeightPerFontSize * 0.5f, SelectedVipPitch * Scale, NameFontSize * LabelHeightPerFontSize);
			}

			// 구하지 못한 VIP가 있으면 도움 요청, 없고 구한 VIP가 있으면 감사 인사
			if (LevelIndex == BubbleLevel && (AnyWaiting || AnySaved)) {
				BubbleShown = true;
				BubbleThanks = !AnyWaiting;
				BubbleLeft = GetNodeCenterX(LevelIndex) + RowWidth * 0.5f + BubbleGap * Scale;
				BubbleCenterY = CenterY;
			}
		}

		const float BubbleOpacity{BubbleShown ? Opacity * std::clamp(1.0f - 2.0f * std::abs(static_cast<float>(BubbleLevel) - mVisualIndex), 0.0f, 1.0f) : 0.0f};
		const float Width{BubbleWidth * Scale};
		const float Height{BubbleHeight * Scale};
		const float TailSize{BubbleTailSize * Scale};

		for (Engine::UWidget* Part : {static_cast<Engine::UWidget*>(mBubble), static_cast<Engine::UWidget*>(mBubbleTail), static_cast<Engine::UWidget*>(mBubbleText)}) {
			SetShown(Part, BubbleShown);

			if (Part != nullptr) {
				Part->SetRenderOpacity(BubbleOpacity);
			}
		}

		if (!BubbleShown || mBubble == nullptr || mBubbleTail == nullptr || mBubbleText == nullptr) {
			return;
		}

		PlaceCentered(mBubble, BubbleLeft + Width * 0.5f, BubbleCenterY, Width, Height);
		mBubble->SetCornerRadius(BubbleCornerRadius * Scale);
		// 꼬리는 반쯤 말풍선 왼쪽 가장자리 밖으로 나오게 둔다
		PlaceCentered(mBubbleTail, BubbleLeft, BubbleCenterY, TailSize, TailSize);
		if (BubbleThanks != mBubbleThanks) {
			mBubbleThanks = BubbleThanks;
			mBubbleText->SetText(Core::FString{BubbleThanks ? "감사합니다!" : "살려주세요..!"});
		}

		mBubbleText->SetFontSize(BubbleFontSize * Scale);
		PlaceCentered(mBubbleText, BubbleLeft + Width * 0.5f, BubbleCenterY, Width, Height);
	}
}
