#include "Engine/Week15/UPickupHelpOverlayWidget.h"

#include "Asset/FAnimatedTexture.h"
#include "Asset/FAssetManager.h"
#include "Asset/UTexture2D.h"
#include "Core/FilePath.h"
#include "Core/Input.h"
#include "Core/Log/Log.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/AHUD.h"
#include "Engine/APlayerController.h"
#include "Engine/UI/UBackgroundBlur.h"
#include "Engine/UI/UButton.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UI/UTextBlock.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/MenuButtonSounds.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Engine {
	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogPickupHelp, Log, All);

		// 흐림·어둡기, 등장 연출, 패널 모양, 제목, 버튼은 조작법 오버레이와 같은 값을 쓴다
		constexpr float BlurStrength{24.0f};
		const FVector4 DimColor{0.04f, 0.07f, 0.11f, 0.35f};

		// 등장 연출 전체 길이(초). 닫기는 이 연출을 거꾸로 되돌린다
		constexpr float AnimationSeconds{0.3f};
		// 흐림·어둡기는 처음부터 이 비율까지, 패널은 이 비율부터 끝까지 나타난다
		constexpr float BackgroundEndRatio{0.6f};
		constexpr float ContentStartRatio{0.3f};
		// 패널이 커지기 시작하는 배율
		constexpr float ContentStartScale{0.9f};
		// 띄운 첫 프레임처럼 긴 프레임이 연출을 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float MaxStepSeconds{1.0f / 30.0f};

		// 패널(화면 가운데 기준, px)
		constexpr float PanelWidth{760.0f};
		constexpr float PanelHeight{820.0f};
		constexpr float PanelCornerRadius{24.0f};
		const FVector4 PanelColor{0.06f, 0.09f, 0.13f, 0.8f};

		// 제목과 확인 버튼의 중심(각각 패널 위·아래 끝에서의 거리)
		constexpr float TitleInset{70.0f};
		constexpr float TitleFontSize{50.0f};
		constexpr float ConfirmInset{70.0f};
		constexpr float ConfirmFontSize{40.0f};
		constexpr float ConfirmWidth{240.0f};
		constexpr float ConfirmHeight{60.0f};
		constexpr float BodyFontSize{28.0f};
		constexpr float TextWidth{600.0f};
		// 설명 한 줄 폭. 볼륨 도움말의 긴 설명도 한 줄에 들어가게 패널 폭에 가깝게 둔다
		constexpr float BodyTextWidth{700.0f};
		constexpr float TextHeightPerFontSize{1.5f};
		constexpr float HoverIdleOpacity{0.7f};
		constexpr float HoverScale{1.2f};
		constexpr float HoverDuration{0.1f};

		// 점프 데모 GIF(콘텐츠 루트 기준)
		// 아이템 도움말 내용(명령별). 데모 GIF 경로는 콘텐츠 루트 기준이며 같은 경로는 한 번만 읽는다
		// 문구나 영상을 바꾸려면 아래 항목의 값만 고친다
		struct FHelpEntry {
			Engine::EEscapeCommand mCommand;
			const char* mTitle;
			const char* mBody;
			const char* mDemoPath;
		};

		constexpr FHelpEntry HelpEntries[]{
			{Engine::EEscapeCommand::Jump, "JUMP", "한 칸 점프합니다.", "UI/Demos/HumanityJumpItem.gif"},
			{Engine::EEscapeCommand::HighJump, "HIGH JUMP", "두 칸 점프합니다.", "UI/Demos/HumanityHighJumpItem.gif"},
		};

		const FHelpEntry* FindHelpEntry(Engine::EEscapeCommand Command) {
			for (const FHelpEntry& Entry : HelpEntries) {
				if (Entry.mCommand == Command) {
					return &Entry;
				}
			}

			return nullptr;
		}
		// 구출 발판 데모 GIF(콘텐츠 루트 기준). 크기·재생 방식은 점프 데모와 같다
		constexpr const char* SwitchDemoPath{"UI/Demos/demo_rescue_switch.gif"};
		// 데모를 넣는 칸(px). GIF의 가로세로 비율을 지키며 이 칸 안에 가장 크게 넣는다(점프 데모는 폭이 꽉 찬다)
		constexpr float DemoWidth{640.0f};
		constexpr float DemoMaxHeight{462.0f};
		// 긴 프레임에 재생이 크게 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float DemoMaxStepSeconds{0.1f};

		// 데모 칸과 그 아래 설명의 중심(화면 가운데 기준, px), 데모 모서리 반지름
		constexpr float DemoCenterY{-49.0f};
		constexpr float DemoBodyCenterY{246.0f};
		constexpr float DemoCornerRadius{12.0f};

		// 위 표에 없는 명령이 열릴 때의 기본 글자
		constexpr const char* TitleText{"JUMP"};
		constexpr const char* BodyText{"한 칸 점프합니다."};
		constexpr const char* ConfirmText{"확인"};

		// 구출 발판 안내
		constexpr const char* SwitchTitleText{"구출 발판"};
		constexpr const char* SwitchBodyText{"인원을 채우면 갇힌 사람들이 풀려납니다."};

		// 명령 배치 안내: 패널 높이, 아이콘과 설명 줄의 세로 중심(화면 가운데 기준, px)
		constexpr float PlacementPanelHeight{560.0f};
		constexpr float PlacementIconCenterY{-70.0f};
		constexpr float PlacementIconSize{150.0f};
		constexpr float PlacementFirstLineY{55.0f};
		constexpr float PlacementLineGap{44.0f};
		// 마지막 줄(지우는 방법) 앞에 더 두는 간격(px)
		constexpr float PlacementLastLineExtraGap{12.0f};
		constexpr float PlacementTextWidth{700.0f};
		constexpr const char* PlacementTitleText{"명령 배치"};
		constexpr const char* PlacementLineTexts[]{
			"좌클릭을 누른 채 WASD로 방향을 정하고,",
			"떼면 배치됩니다.",
		};

		const FVector4 TextColor{1.0f, 1.0f, 1.0f, 1.0f};
		const FVector4 TransparentColor{0.0f, 0.0f, 0.0f, 0.0f};

		constexpr Int32 BlurZOrder{0};
		constexpr Int32 DimZOrder{1};
		constexpr Int32 ContentZOrder{2};
		constexpr Int32 PanelZOrder{0};
		constexpr Int32 PanelItemZOrder{1};

		float EaseOutCubic(float Alpha) {
			const float Inverse{1.0f - std::clamp(Alpha, 0.0f, 1.0f)};

			return 1.0f - Inverse * Inverse * Inverse;
		}

		float RangeProgress(float Elapsed, float Start, float End) {
			return End > Start ? std::clamp((Elapsed - Start) / (End - Start), 0.0f, 1.0f) : (Elapsed >= End ? 1.0f : 0.0f);
		}

		// 화면 가운데를 기준으로 (CenterX, CenterY)에 가운데가 오도록 놓는다. 모든 값에 Scale을 곱한다
		void PlaceCentered(Engine::UWidget* Widget, float CenterX, float CenterY, float Width, float Height, float Scale) {
			if (Widget == nullptr) {
				return;
			}

			Widget->SetAnchors({0.5f, 0.5f}, {0.5f, 0.5f});
			Widget->SetAlignment({0.5f, 0.5f});
			Widget->SetOffsets(CenterX * Scale, CenterY * Scale, Width * Scale, Height * Scale);
		}

		std::unique_ptr<Engine::UTextBlock> MakeText(const char* Name, const Core::FString& Text) {
			std::unique_ptr<Engine::UTextBlock> Block{CoreUObject::NewObject<Engine::UTextBlock>()};
			Block->SetName(Name);
			Block->SetText(Text);
			Block->SetColorAndOpacity(TextColor);
			Block->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Center);
			Block->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
			Block->SetZOrder(PanelItemZOrder);

			return Block;
		}

		void FillParent(Engine::UWidget& Widget) {
			Widget.SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
			Widget.SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		}
	}

	UPickupHelpOverlayWidget::UPickupHelpOverlayWidget() = default;

	UPickupHelpOverlayWidget::~UPickupHelpOverlayWidget() = default;

	void UPickupHelpOverlayWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}

		if (mState == EState::Closed) {
			SetVisibility(Engine::ESlateVisibility::Collapsed);
		}
	}

	void UPickupHelpOverlayWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		UpdateAnimation(DeltaTime);
		PollDemoLoad();
		UpdateDemo(DeltaTime);

		if (mState == EState::Closed) {
			return;
		}

		ApplyLayout();
		UpdateHover(DeltaTime);
		UpdateHitTest();

		if (mInputReady) {
			HandleInput();
		} else {
			mInputReady = true;
		}
	}

	bool UPickupHelpOverlayWidget::HandlePointerDown(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) {
		const bool Handled{Engine::UUserWidget::HandlePointerDown(AllocatedRect, PointerPosition)};

		return Handled || IsOpen();
	}

	void UPickupHelpOverlayWidget::Open(Engine::EEscapeCommand Command) {
		if (mState != EState::Closed || mRootCanvas == nullptr) {
			return;
		}

		mPlacementHelp = false;
		mCustomHelp = false;
		ApplyContent(Command);
		BeginOpen();
	}

	bool UPickupHelpOverlayWidget::OpenCustomHelp(const Core::FString& Title, const Core::FString& Body, const Core::FString& DemoPath) {
		if (mState != EState::Closed || mRootCanvas == nullptr) {
			return false;
		}

		mPlacementHelp = false;
		mCustomHelp = true;

		// 처음 여는 GIF면 여기서 읽기 시작하고, 끝나기 전에는 데모 없이 열었다가 끝나는 대로 보인다
		mCustomDemo = nullptr;

		if (!DemoPath.empty()) {
			mCustomDemo = &mCustomDemos[DemoPath];
			BeginDemoLoad(*mCustomDemo, DemoPath);
		}

		ApplyContent(Engine::EEscapeCommand::None);

		if (mTitle != nullptr) {
			mTitle->SetText(Title);
		}

		if (mBody != nullptr) {
			mBody->SetText(Body);
		}

		return BeginOpen();
	}

	void UPickupHelpOverlayWidget::PreloadCustomDemo(const Core::FString& DemoPath) {
		if (DemoPath.empty()) {
			return;
		}

		BeginDemoLoad(mCustomDemos[DemoPath], DemoPath);
	}

	bool UPickupHelpOverlayWidget::OpenRescueSwitchHelp() {
		return OpenCustomHelp(SwitchTitleText, SwitchBodyText, SwitchDemoPath);
	}

	bool UPickupHelpOverlayWidget::OpenPlacementHelp() {
		if (mState != EState::Closed || mRootCanvas == nullptr) {
			return false;
		}

		mPlacementHelp = true;
		mCustomHelp = false;
		ApplyContent(Engine::EEscapeCommand::None);

		return BeginOpen();
	}

	bool UPickupHelpOverlayWidget::BeginOpen() {
		Engine::UWorld* World{GetOwningWorld()};

		if (World == nullptr || !World->SetPaused(true)) {
			MACAW_LOG(LogPickupHelp, Warning, "[PickupHelp] Cannot pause the world");
			return false;
		}

		TakeController();

		mState = EState::Opening;
		mElapsed = 0.0f;
		mInputReady = false;
		mConfirmHoverTarget = false;
		mConfirmHoverProgress = 0.0f;
		mDemoElapsed = 0.0f;

		UpdateDemo(0.0f);
		ApplyLayout();
		UpdateHover(0.0f);
		UpdateHitTest();
		SetVisibility(Engine::ESlateVisibility::Visible);

		return true;
	}

	void UPickupHelpOverlayWidget::ApplyContent(Engine::EEscapeCommand Command) {
		const FHelpEntry* Entry{mCustomHelp || mPlacementHelp ? nullptr : FindHelpEntry(Command)};

		if (mCustomHelp) {
			mActiveDemo = mCustomDemo;
		} else if (Entry != nullptr && Entry->mDemoPath != nullptr && Entry->mDemoPath[0] != '\0') {
			// 명령 도움말 데모도 경로별 데모 맵을 쓴다. 미리 읽기 시작했으면 그대로 두고 아니면 지금 읽기 시작한다
			mActiveDemo = &mCustomDemos[Entry->mDemoPath];
			BeginDemoLoad(*mActiveDemo, Entry->mDemoPath);
		} else {
			mActiveDemo = nullptr;
		}

		mDemoWanted = mActiveDemo != nullptr;
		mDemoShown = mDemoWanted && mActiveDemo->mAnimation != nullptr;

		const auto Show{[](Engine::UWidget* Widget, bool Shown) {
			if (Widget != nullptr) {
				Widget->SetVisibility(Shown ? Engine::ESlateVisibility::HitTestInvisible : Engine::ESlateVisibility::Collapsed);
			}
		}};

		if (mTitle != nullptr) {
			mTitle->SetText(mPlacementHelp ? PlacementTitleText : (Entry != nullptr ? Entry->mTitle : TitleText));
		}

		if (mBody != nullptr) {
			mBody->SetText(Entry != nullptr ? Entry->mBody : BodyText);
		}

		Show(mDemo, mDemoShown);
		Show(mBody, !mPlacementHelp);

		for (const Engine::FControlIconClusterWidgets& Cluster : mPlacementIcons.mClusters) {
			for (const Core::TArray<Engine::UImage*>& Row : Cluster.mRows) {
				for (Engine::UImage* Icon : Row) {
					Show(Icon, mPlacementHelp);
				}
			}
		}

		for (Engine::UTextBlock* Joiner : mPlacementIcons.mJoiners) {
			Show(Joiner, mPlacementHelp);
		}

		for (Engine::UTextBlock* Line : mPlacementLines) {
			Show(Line, mPlacementHelp);
		}
	}

	float UPickupHelpOverlayWidget::GetPanelHeight() const {
		return mPlacementHelp ? PlacementPanelHeight : PanelHeight;
	}

	bool UPickupHelpOverlayWidget::IsOpen() const {
		return mState != EState::Closed;
	}

	void UPickupHelpOverlayWidget::BuildWidgetTree() {
		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("PickupHelpCanvas");
		FillParent(*Canvas);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		std::unique_ptr<Engine::UBackgroundBlur> Blur{CoreUObject::NewObject<Engine::UBackgroundBlur>()};
		Blur->SetName("PickupHelpBlur");
		Blur->SetBlurStrength(BlurStrength);
		Blur->SetZOrder(BlurZOrder);
		FillParent(*Blur);
		mBlur = Blur.get();
		mRootCanvas->AddChild(std::move(Blur));

		std::unique_ptr<Engine::UImage> Dim{CoreUObject::NewObject<Engine::UImage>()};
		Dim->SetName("PickupHelpDim");
		Dim->SetColorAndOpacity(DimColor);
		Dim->SetZOrder(DimZOrder);
		FillParent(*Dim);
		mDim = Dim.get();
		mRootCanvas->AddChild(std::move(Dim));

		// 패널과 그 안의 항목은 한 캔버스에 모아 불투명도를 한 번에 정한다
		std::unique_ptr<Engine::UCanvasPanel> Content{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Content->SetName("PickupHelpContent");
		Content->SetZOrder(ContentZOrder);
		FillParent(*Content);
		mContent = Content.get();
		mRootCanvas->AddChild(std::move(Content));

		std::unique_ptr<Engine::UImage> Panel{CoreUObject::NewObject<Engine::UImage>()};
		Panel->SetName("PickupHelpPanel");
		Panel->SetColorAndOpacity(PanelColor);
		Panel->SetZOrder(PanelZOrder);
		mPanel = Panel.get();
		mContent->AddChild(std::move(Panel));

		std::unique_ptr<Engine::UTextBlock> Title{MakeText("PickupHelpTitle", TitleText)};
		mTitle = Title.get();
		mContent->AddChild(std::move(Title));

		std::unique_ptr<Engine::UImage> Demo{CoreUObject::NewObject<Engine::UImage>()};
		Demo->SetName("PickupHelpDemo");
		Demo->SetZOrder(PanelItemZOrder);
		Demo->SetVisibility(Engine::ESlateVisibility::Collapsed);

		// 레벨 시작을 막지 않게 워커 스레드에서 읽는다. 끝나기 전에 창을 열면 데모 없이 열고 끝나는 대로 보인다
		for (const FHelpEntry& Entry : HelpEntries) {
			PreloadCustomDemo(Entry.mDemoPath);
		}

		PreloadCustomDemo(SwitchDemoPath);

		mDemo = Demo.get();
		mContent->AddChild(std::move(Demo));

		std::unique_ptr<Engine::UTextBlock> Body{MakeText("PickupHelpBody", BodyText)};
		mBody = Body.get();
		mContent->AddChild(std::move(Body));

		std::unique_ptr<Engine::UTextBlock> ConfirmLabel{MakeText("PickupHelpConfirmLabel", ConfirmText)};
		FillParent(*ConfirmLabel);

		std::unique_ptr<Engine::UButton> ConfirmButton{CoreUObject::NewObject<Engine::UButton>()};
		ConfirmButton->SetName("PickupHelpConfirmButton");
		ConfirmButton->SetNormalColor(TransparentColor);
		ConfirmButton->SetHoveredColor(TransparentColor);
		ConfirmButton->SetPressedColor(TransparentColor);
		ConfirmButton->SetZOrder(PanelItemZOrder);
		mConfirmLabel = static_cast<Engine::UTextBlock*>(ConfirmButton->SetContent(std::move(ConfirmLabel)));
		ConfirmButton->GetOnHovered().Add([this]() {
			mConfirmHoverTarget = true;
		});
		ConfirmButton->GetOnUnhovered().Add([this]() {
			mConfirmHoverTarget = false;
		});
		ConfirmButton->GetOnClicked().AddDynamic(this, &UPickupHelpOverlayWidget::HandleConfirmClicked);
		BindMenuButtonSounds(*ConfirmButton, *this);
		mConfirmButton = ConfirmButton.get();
		mContent->AddChild(std::move(ConfirmButton));

		BuildPlacementItems();
	}

	void UPickupHelpOverlayWidget::BuildPlacementItems() {
		const Engine::UWorld* World{GetOwningWorld()};
		// 아이콘은 조작법 띠의 것을 쓴다. 설명은 아래 줄들로 따로 보이므로 항목의 설명 글자는 비운다
		const Engine::FControlPromptDesc Desc{"", {{{"mouse_left"}}, {{"keyboard_w"}, {"keyboard_a", "keyboard_s", "keyboard_d"}}}};
		mPlacementIcons = Engine::BuildControlPromptWidgets(*mContent, World != nullptr ? World->GetAssets() : nullptr, Desc, PanelItemZOrder);

		if (mPlacementIcons.mLabel != nullptr) {
			mPlacementIcons.mLabel->SetVisibility(Engine::ESlateVisibility::Collapsed);
		}

		for (const char* Text : PlacementLineTexts) {
			std::unique_ptr<Engine::UTextBlock> Line{MakeText("PickupHelpPlacementLine", Text)};
			mPlacementLines.push_back(Line.get());
			mContent->AddChild(std::move(Line));
		}
	}

	void UPickupHelpOverlayWidget::UpdateAnimation(float DeltaTime) {
		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxStepSeconds) : 0.0f};

		switch (mState) {
			case EState::Opening:
				mElapsed = std::min(mElapsed + Step, AnimationSeconds);

				if (mElapsed >= AnimationSeconds) {
					mState = EState::Open;
				}
				break;

			case EState::Closing:
				mElapsed = std::max(mElapsed - Step, 0.0f);

				if (mElapsed <= 0.0f) {
					FinishClose();
				}
				break;

			case EState::Open:
			case EState::Closed:
				break;
		}
	}

	void UPickupHelpOverlayWidget::BeginDemoLoad(FDemo& Demo, const Core::FString& Path) {
		if (Demo.mPath == Path && (Demo.mAnimation != nullptr || Demo.mLoad != nullptr)) {
			return;
		}

		Demo.mPath = Path;
		Demo.mAnimation.reset();
		Demo.mLoad.reset();

		const Engine::UWorld* World{GetOwningWorld()};
		Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};

		if (Assets == nullptr || Path.empty()) {
			return;
		}

		Core::FString Error{};
		Demo.mLoad = Assets->BeginLoadAnimatedTexture(Core::FilePath::FromUtf8(Path), Error);

		if (Demo.mLoad == nullptr) {
			MACAW_LOG(LogPickupHelp, Warning, "[PickupHelp] Cannot load demo '{}': {}", Path, Error);
		}
	}

	bool UPickupHelpOverlayWidget::PollDemo(FDemo& Demo) {
		if (Demo.mLoad == nullptr) {
			return false;
		}

		const Engine::UWorld* World{GetOwningWorld()};
		Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};
		Core::FString Error{};

		if (Assets == nullptr || !Assets->TryFinishLoadAnimatedTexture(*Demo.mLoad, Error)) {
			return false;
		}

		Demo.mAnimation = Demo.mLoad->GetResult();
		Demo.mLoad.reset();

		if (Demo.mAnimation == nullptr) {
			MACAW_LOG(LogPickupHelp, Warning, "[PickupHelp] Cannot load demo '{}': {}", Demo.mPath, Error);
			return false;
		}

		return true;
	}

	void UPickupHelpOverlayWidget::PollDemoLoad() {
		bool ActiveFinished{};

		for (auto& Entry : mCustomDemos) {
			if (PollDemo(Entry.second) && mActiveDemo == &Entry.second) {
				ActiveFinished = true;
			}
		}

		// 이미 열려 있는 창이면 지금부터 데모를 보인다
		if (ActiveFinished && mState != EState::Closed && mDemoWanted && !mDemoShown) {
			mDemoShown = true;
			mDemoElapsed = 0.0f;

			if (mDemo != nullptr) {
				mDemo->SetVisibility(Engine::ESlateVisibility::HitTestInvisible);
			}
		}
	}

	void UPickupHelpOverlayWidget::UpdateDemo(float DeltaTime) {
		const Asset::FAnimatedTexture* Animation{mActiveDemo != nullptr ? mActiveDemo->mAnimation.get() : nullptr};

		if (!mDemoShown || mDemo == nullptr || Animation == nullptr || mState == EState::Closed) {
			return;
		}

		if (std::isfinite(DeltaTime)) {
			mDemoElapsed = std::fmod(mDemoElapsed + std::clamp(DeltaTime, 0.0f, DemoMaxStepSeconds), Animation->GetDurationSeconds());
		}

		mDemo->SetTexture(Animation->GetFrameAt(mDemoElapsed));
	}

	float UPickupHelpOverlayWidget::GetContentScale() const {
		const float ContentAlpha{EaseOutCubic(RangeProgress(mElapsed, AnimationSeconds * ContentStartRatio, AnimationSeconds))};

		return ContentStartScale + (1.0f - ContentStartScale) * ContentAlpha;
	}

	void UPickupHelpOverlayWidget::ApplyLayout() {
		const float BackgroundAlpha{EaseOutCubic(RangeProgress(mElapsed, 0.0f, AnimationSeconds * BackgroundEndRatio))};
		const float ContentAlpha{EaseOutCubic(RangeProgress(mElapsed, AnimationSeconds * ContentStartRatio, AnimationSeconds))};
		const float Scale{GetContentScale()};

		if (mBlur != nullptr) {
			mBlur->SetRenderOpacity(BackgroundAlpha);
		}

		if (mDim != nullptr) {
			mDim->SetRenderOpacity(BackgroundAlpha);
		}

		if (mContent != nullptr) {
			mContent->SetRenderOpacity(ContentAlpha);
		}

		const float CurrentPanelHeight{GetPanelHeight()};

		if (mPanel != nullptr) {
			PlaceCentered(mPanel, 0.0f, 0.0f, PanelWidth, CurrentPanelHeight, Scale);
			mPanel->SetCornerRadius(PanelCornerRadius * Scale);
		}

		PlaceCentered(mTitle, 0.0f, -CurrentPanelHeight * 0.5f + TitleInset, TextWidth, TitleFontSize * TextHeightPerFontSize, Scale);
		PlaceCentered(mBody, 0.0f, mDemoShown ? DemoBodyCenterY : 0.0f, BodyTextWidth, BodyFontSize * TextHeightPerFontSize, Scale);

		if (mDemo != nullptr) {
			const Asset::UTexture2D* Frame{mDemo->GetTexture()};
			float FitWidth{};
			float FitHeight{};

			if (Frame != nullptr && Frame->GetSizeX() > 0 && Frame->GetSizeY() > 0) {
				const float Aspect{static_cast<float>(Frame->GetSizeY()) / static_cast<float>(Frame->GetSizeX())};
				FitWidth = std::min(DemoWidth, DemoMaxHeight / Aspect);
				FitHeight = FitWidth * Aspect;
			}

			PlaceCentered(mDemo, 0.0f, DemoCenterY, FitWidth, FitHeight, Scale);
			mDemo->SetCornerRadius(DemoCornerRadius * Scale);
		}
		PlaceCentered(mConfirmButton, 0.0f, CurrentPanelHeight * 0.5f - ConfirmInset, ConfirmWidth, ConfirmHeight, Scale);

		if (mTitle != nullptr) {
			mTitle->SetFontSize(TitleFontSize * Scale);
		}

		if (mBody != nullptr) {
			mBody->SetFontSize(BodyFontSize * Scale);
		}

		if (!mPlacementHelp) {
			return;
		}

		const Engine::FControlPromptMetrics Metrics{PlacementIconSize, BodyFontSize};
		const float IconsWidth{Engine::MeasureControlIconsWidth(mPlacementIcons, Metrics)};
		Engine::PlaceControlIcons(mPlacementIcons, {0.5f, 0.5f}, -IconsWidth * 0.5f, PlacementIconCenterY, Metrics, Scale);

		for (std::size_t Index{}; Index < mPlacementLines.size(); ++Index) {
			const float ExtraGap{Index + 1 == mPlacementLines.size() ? PlacementLastLineExtraGap : 0.0f};
			const float CenterY{PlacementFirstLineY + PlacementLineGap * static_cast<float>(Index) + ExtraGap};
			PlaceCentered(mPlacementLines[Index], 0.0f, CenterY, PlacementTextWidth, BodyFontSize * TextHeightPerFontSize, Scale);
			mPlacementLines[Index]->SetFontSize(BodyFontSize * Scale);
		}
	}

	void UPickupHelpOverlayWidget::UpdateHover(float DeltaTime) {
		const float Step{std::isfinite(DeltaTime) ? std::max(DeltaTime, 0.0f) / HoverDuration : 1.0f};
		mConfirmHoverProgress = mConfirmHoverTarget ? std::min(mConfirmHoverProgress + Step, 1.0f) : std::max(mConfirmHoverProgress - Step, 0.0f);

		if (mConfirmLabel != nullptr) {
			FVector4 Color{TextColor};
			Color.w = HoverIdleOpacity + (1.0f - HoverIdleOpacity) * mConfirmHoverProgress;
			mConfirmLabel->SetColorAndOpacity(Color);
			mConfirmLabel->SetFontSize(ConfirmFontSize * GetContentScale() * (1.0f + (HoverScale - 1.0f) * mConfirmHoverProgress));
		}
	}

	void UPickupHelpOverlayWidget::UpdateHitTest() {
		// 다 열린 뒤에만 누를 수 있다. 여는 중·닫는 중에는 클릭과 호버를 받지 않는다
		if (mConfirmButton != nullptr) {
			mConfirmButton->SetVisibility(mState == EState::Open ? Engine::ESlateVisibility::Visible : Engine::ESlateVisibility::HitTestInvisible);
		}
	}

	void UPickupHelpOverlayWidget::HandleInput() {
		if (mState != EState::Opening && mState != EState::Open) {
			return;
		}

		const Engine::UWorld* World{GetOwningWorld()};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

		if (Input != nullptr && Input->WasPressed(Core::EKey::Escape, Core::EInputRoute::Game)) {
			BeginClose();
		}
	}

	void UPickupHelpOverlayWidget::BeginClose() {
		if (mState != EState::Opening && mState != EState::Open) {
			return;
		}

		// 들어오던 중이면 지금 위치에서 거꾸로 되돌아간다
		mState = EState::Closing;

		// 히트 테스트가 꺼지면 언호버가 오지 않으므로 호버 목표를 직접 내린다
		mConfirmHoverTarget = false;
	}

	void UPickupHelpOverlayWidget::FinishClose() {
		mState = EState::Closed;
		mElapsed = 0.0f;
		// HUD가 위젯 목록을 도는 중이라 스스로 빠질 수 없으므로 숨기기만 한다
		SetVisibility(Engine::ESlateVisibility::Collapsed);
		RestoreController();

		if (Engine::UWorld* World{GetOwningWorld()}) {
			World->SetPaused(false);
		}
	}

	void UPickupHelpOverlayWidget::TakeController() {
		Engine::UWorld* World{GetOwningWorld()};
		Engine::APlayerController* Controller{World != nullptr ? World->GetFirstPlayerController() : nullptr};

		if (Controller == nullptr) {
			mControllerTaken = false;
			return;
		}

		mSavedShowCursor = Controller->ShouldShowMouseCursor();
		mSavedInputMode = Controller->GetInputMode();
		mControllerTaken = true;

		Controller->SetShowMouseCursor(true);
		Controller->SetInputMode(Engine::EPlayerInputMode::UIOnly);
	}

	void UPickupHelpOverlayWidget::RestoreController() {
		if (!mControllerTaken) {
			return;
		}

		mControllerTaken = false;

		Engine::UWorld* World{GetOwningWorld()};
		Engine::APlayerController* Controller{World != nullptr ? World->GetFirstPlayerController() : nullptr};

		if (Controller != nullptr) {
			Controller->SetShowMouseCursor(mSavedShowCursor);
			Controller->SetInputMode(mSavedInputMode);
		}
	}

	Engine::UWorld* UPickupHelpOverlayWidget::GetOwningWorld() const {
		const Engine::AHUD* Hud{GetOwningHUD()};

		return Hud != nullptr ? Hud->GetWorld() : nullptr;
	}

	void UPickupHelpOverlayWidget::HandleConfirmClicked() {
		BeginClose();
	}
}
