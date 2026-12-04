#include "Engine/Week15/UOptionsOverlayWidget.h"

#include "Asset/FAssetManager.h"
#include "Asset/UTexture2D.h"
#include "Core/FilePath.h"
#include "Core/Input.h"
#include "Core/Log/Log.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/AHUD.h"
#include "Engine/Audio/UAudioSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/UI/UBackgroundBlur.h"
#include "Engine/UI/UButton.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UI/USlider.h"
#include "Engine/UI/UTextBlock.h"
#include "Engine/UI/UUISettingsSubsystem.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/MenuButtonSounds.h"
#include "Engine/Week15/UWeek15SettingsSubsystem.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <utility>

namespace Engine {
	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogOptions, Log, All);

		// 흐림·어둡기는 레벨 선택 오버레이와 같은 값을 쓴다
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
		constexpr float PanelHeight{490.0f};
		constexpr float PanelCornerRadius{24.0f};
		const FVector4 PanelColor{0.06f, 0.09f, 0.13f, 0.8f};

		// 제목
		constexpr float TitleY{-175.0f};
		constexpr float TitleFontSize{50.0f};
		constexpr float TitleWidth{600.0f};

		// 볼륨 줄: 글자 · 슬라이더 · 숫자 · 음소거 아이콘(각 항목의 가운데 x)
		// UI 크기 줄은 같은 x 배치에 음소거 아이콘만 없다
		constexpr float RowY{-45.0f};
		constexpr float ScaleRowY{45.0f};
		constexpr float RowFontSize{32.0f};
		constexpr float LabelCenterX{-250.0f};
		constexpr float LabelWidth{160.0f};
		constexpr float SliderCenterX{10.0f};
		constexpr float SliderWidth{340.0f};
		constexpr float SliderHeight{40.0f};
		constexpr float SliderTrackThickness{6.0f};
		constexpr float SliderHandleSize{22.0f};
		constexpr float NumberCenterX{220.0f};
		constexpr float NumberWidth{80.0f};
		constexpr float MuteCenterX{305.0f};
		constexpr float MuteIconSize{48.0f};
		// 음소거 중에는 슬라이더와 숫자를 흐리게 보인다
		constexpr float MutedRowOpacity{0.4f};

		// Back 버튼. 글자와 호버는 메뉴 버튼과 같은 방식을 쓴다
		constexpr float BackY{175.0f};
		constexpr float BackFontSize{40.0f};
		constexpr float BackWidth{240.0f};
		constexpr float BackHeight{60.0f};
		constexpr float HoverIdleOpacity{0.7f};
		constexpr float HoverScale{1.2f};
		constexpr float HoverDuration{0.1f};

		const FVector4 TextColor{1.0f, 1.0f, 1.0f, 1.0f};
		const FVector4 TransparentColor{0.0f, 0.0f, 0.0f, 0.0f};

		constexpr Int32 BlurZOrder{0};
		constexpr Int32 DimZOrder{1};
		constexpr Int32 ContentZOrder{2};
		constexpr Int32 PanelZOrder{0};
		constexpr Int32 PanelItemZOrder{1};

		// UI 크기 단계. 슬라이더 값 0~1을 같은 간격으로 나눠 대응시킨다
		constexpr float UIScaleSteps[]{0.75f, 1.0f, 1.25f};
		constexpr Int32 UIScaleStepCount{static_cast<Int32>(std::size(UIScaleSteps))};

		Int32 SliderValueToScaleStep(float Value) {
			return std::clamp(static_cast<Int32>(std::lround(Value * static_cast<float>(UIScaleStepCount - 1))), 0, UIScaleStepCount - 1);
		}

		float ScaleStepToSliderValue(Int32 Step) {
			return static_cast<float>(Step) / static_cast<float>(UIScaleStepCount - 1);
		}

		Int32 NearestScaleStep(float Scale) {
			Int32 Best{};

			for (Int32 Step{1}; Step < UIScaleStepCount; ++Step) {
				if (std::fabs(UIScaleSteps[Step] - Scale) < std::fabs(UIScaleSteps[Best] - Scale)) {
					Best = Step;
				}
			}

			return Best;
		}

		// 아이콘 경로(Content 기준)
		constexpr const char* SpeakerIconPath{"UI/Icons/Speaker.png"};
		constexpr const char* SpeakerMutedIconPath{"UI/Icons/SpeakerMuted.png"};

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

		std::unique_ptr<Engine::UTextBlock> MakeText(const char* Name, const Core::FString& Text, Engine::EWidgetHorizontalAlignment Alignment) {
			std::unique_ptr<Engine::UTextBlock> Block{CoreUObject::NewObject<Engine::UTextBlock>()};
			Block->SetName(Name);
			Block->SetText(Text);
			Block->SetColorAndOpacity(TextColor);
			Block->SetHorizontalAlignment(Alignment);
			Block->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
			Block->SetZOrder(PanelItemZOrder);

			return Block;
		}

		std::unique_ptr<Engine::UButton> MakeTransparentButton(const char* Name) {
			std::unique_ptr<Engine::UButton> Button{CoreUObject::NewObject<Engine::UButton>()};
			Button->SetName(Name);
			Button->SetNormalColor(TransparentColor);
			Button->SetHoveredColor(TransparentColor);
			Button->SetPressedColor(TransparentColor);
			Button->SetZOrder(PanelItemZOrder);

			return Button;
		}

		void FillParent(Engine::UWidget& Widget) {
			Widget.SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
			Widget.SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		}
	}

	UOptionsOverlayWidget::UOptionsOverlayWidget() = default;

	UOptionsOverlayWidget::~UOptionsOverlayWidget() = default;

	void UOptionsOverlayWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
			LoadIcons();
		}

		if (mState == EState::Closed) {
			SetVisibility(Engine::ESlateVisibility::Collapsed);
		}
	}

	void UOptionsOverlayWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		UpdateAnimation(DeltaTime);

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

	bool UOptionsOverlayWidget::HandlePointerDown(const Engine::FWidgetRect& AllocatedRect, const FVector2& PointerPosition) {
		const bool Handled{Engine::UUserWidget::HandlePointerDown(AllocatedRect, PointerPosition)};

		return Handled || IsOpen();
	}

	void UOptionsOverlayWidget::Open() {
		if (mState != EState::Closed || mRootCanvas == nullptr) {
			return;
		}

		mState = EState::Opening;
		mElapsed = 0.0f;
		mInputReady = false;
		mBackHoverTarget = false;
		mBackHoverProgress = 0.0f;
		mMuteHoverTarget = false;
		mMuteHoverProgress = 0.0f;

		SyncFromAudio();
		SyncFromUISettings();
		ApplyLayout();
		UpdateHover(0.0f);
		UpdateHitTest();
		SetVisibility(Engine::ESlateVisibility::Visible);
	}

	bool UOptionsOverlayWidget::IsOpen() const {
		return mState != EState::Closed;
	}

	void UOptionsOverlayWidget::BuildWidgetTree() {
		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("OptionsCanvas");
		FillParent(*Canvas);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		std::unique_ptr<Engine::UBackgroundBlur> Blur{CoreUObject::NewObject<Engine::UBackgroundBlur>()};
		Blur->SetName("OptionsBlur");
		Blur->SetBlurStrength(BlurStrength);
		Blur->SetZOrder(BlurZOrder);
		FillParent(*Blur);
		mBlur = Blur.get();
		mRootCanvas->AddChild(std::move(Blur));

		std::unique_ptr<Engine::UImage> Dim{CoreUObject::NewObject<Engine::UImage>()};
		Dim->SetName("OptionsDim");
		Dim->SetColorAndOpacity(DimColor);
		Dim->SetZOrder(DimZOrder);
		FillParent(*Dim);
		mDim = Dim.get();
		mRootCanvas->AddChild(std::move(Dim));

		// 패널과 그 안의 항목은 한 캔버스에 모아 불투명도를 한 번에 정한다
		std::unique_ptr<Engine::UCanvasPanel> Content{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Content->SetName("OptionsContent");
		Content->SetZOrder(ContentZOrder);
		FillParent(*Content);
		mContent = Content.get();
		Engine::UCanvasPanel* ContentCanvas{mContent};
		mRootCanvas->AddChild(std::move(Content));

		std::unique_ptr<Engine::UImage> Panel{CoreUObject::NewObject<Engine::UImage>()};
		Panel->SetName("OptionsPanel");
		Panel->SetColorAndOpacity(PanelColor);
		Panel->SetZOrder(PanelZOrder);
		mPanel = Panel.get();
		ContentCanvas->AddChild(std::move(Panel));

		std::unique_ptr<Engine::UTextBlock> Title{MakeText("OptionsTitle", "Options", Engine::EWidgetHorizontalAlignment::Center)};
		mTitle = Title.get();
		ContentCanvas->AddChild(std::move(Title));

		std::unique_ptr<Engine::UTextBlock> VolumeLabel{MakeText("OptionsVolumeLabel", "Volume", Engine::EWidgetHorizontalAlignment::Left)};
		mVolumeLabel = VolumeLabel.get();
		ContentCanvas->AddChild(std::move(VolumeLabel));

		std::unique_ptr<Engine::USlider> Slider{CoreUObject::NewObject<Engine::USlider>()};
		Slider->SetName("OptionsVolumeSlider");
		Slider->SetZOrder(PanelItemZOrder);
		// 슬라이더는 이 위젯 트리가 소유하므로 구독이 위젯보다 오래 남지 않는다
		Slider->GetOnValueChanged().Add([this](float Value) {
			HandleVolumeChanged(Value);
		});
		BindMenuSliderSounds(*Slider, *this);
		mVolumeSlider = Slider.get();
		ContentCanvas->AddChild(std::move(Slider));

		std::unique_ptr<Engine::UTextBlock> VolumeNumber{MakeText("OptionsVolumeNumber", "100", Engine::EWidgetHorizontalAlignment::Center)};
		mVolumeNumber = VolumeNumber.get();
		ContentCanvas->AddChild(std::move(VolumeNumber));

		std::unique_ptr<Engine::UImage> MuteIcon{CoreUObject::NewObject<Engine::UImage>()};
		MuteIcon->SetName("OptionsMuteIcon");
		FillParent(*MuteIcon);

		std::unique_ptr<Engine::UButton> MuteButton{MakeTransparentButton("OptionsMuteButton")};
		mMuteIcon = static_cast<Engine::UImage*>(MuteButton->SetContent(std::move(MuteIcon)));
		MuteButton->GetOnHovered().Add([this]() {
			mMuteHoverTarget = true;
		});
		MuteButton->GetOnUnhovered().Add([this]() {
			mMuteHoverTarget = false;
		});
		MuteButton->GetOnClicked().AddDynamic(this, &UOptionsOverlayWidget::HandleMuteClicked);
		BindMenuButtonSounds(*MuteButton, *this);
		mMuteButton = MuteButton.get();
		ContentCanvas->AddChild(std::move(MuteButton));

		std::unique_ptr<Engine::UTextBlock> ScaleLabel{MakeText("OptionsScaleLabel", "UI Scale", Engine::EWidgetHorizontalAlignment::Left)};
		mScaleLabel = ScaleLabel.get();
		ContentCanvas->AddChild(std::move(ScaleLabel));

		std::unique_ptr<Engine::USlider> ScaleSlider{CoreUObject::NewObject<Engine::USlider>()};
		ScaleSlider->SetName("OptionsScaleSlider");
		ScaleSlider->SetZOrder(PanelItemZOrder);
		ScaleSlider->GetOnValueChanged().Add([this](float Value) {
			HandleScaleChanged(Value);
		});
		ScaleSlider->GetOnDragEnded().Add([this]() {
			HandleScaleDragEnded();
		});
		BindMenuSliderSounds(*ScaleSlider, *this);
		mScaleSlider = ScaleSlider.get();
		ContentCanvas->AddChild(std::move(ScaleSlider));

		std::unique_ptr<Engine::UTextBlock> ScaleNumber{MakeText("OptionsScaleNumber", "100%", Engine::EWidgetHorizontalAlignment::Center)};
		mScaleNumber = ScaleNumber.get();
		ContentCanvas->AddChild(std::move(ScaleNumber));

		std::unique_ptr<Engine::UTextBlock> BackLabel{MakeText("OptionsBackLabel", "Back", Engine::EWidgetHorizontalAlignment::Center)};
		FillParent(*BackLabel);

		std::unique_ptr<Engine::UButton> BackButton{MakeTransparentButton("OptionsBackButton")};
		mBackLabel = static_cast<Engine::UTextBlock*>(BackButton->SetContent(std::move(BackLabel)));
		BackButton->GetOnHovered().Add([this]() {
			mBackHoverTarget = true;
		});
		BackButton->GetOnUnhovered().Add([this]() {
			mBackHoverTarget = false;
		});
		BackButton->GetOnClicked().AddDynamic(this, &UOptionsOverlayWidget::HandleBackClicked);
		BindMenuButtonSounds(*BackButton, *this);
		mBackButton = BackButton.get();
		ContentCanvas->AddChild(std::move(BackButton));
	}

	void UOptionsOverlayWidget::LoadIcons() {
		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};

		if (Assets == nullptr) {
			MACAW_LOG(LogOptions, Warning, "[Options] No asset manager: mute icons will not be shown");
			return;
		}

		const auto Load = [Assets](const char* Path) -> Asset::UTexture2D* {
			Core::FString Error{};
			Asset::UTexture2D* Texture{Assets->LoadTexture(Core::FilePath::FromUtf8(Path), Error)};

			if (Texture == nullptr) {
				MACAW_LOG(LogOptions, Warning, "[Options] Cannot load icon '{}': {}", Path, Error);
			}

			return Texture;
		};

		mSpeakerTexture = CoreUObject::MakeObjectRef(Load(SpeakerIconPath));
		mSpeakerMutedTexture = CoreUObject::MakeObjectRef(Load(SpeakerMutedIconPath));
	}

	void UOptionsOverlayWidget::UpdateAnimation(float DeltaTime) {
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

	void UOptionsOverlayWidget::ApplyLayout() {
		const float BackgroundAlpha{EaseOutCubic(RangeProgress(mElapsed, 0.0f, AnimationSeconds * BackgroundEndRatio))};
		const float ContentAlpha{EaseOutCubic(RangeProgress(mElapsed, AnimationSeconds * ContentStartRatio, AnimationSeconds))};
		const float Scale{ContentStartScale + (1.0f - ContentStartScale) * ContentAlpha};

		if (mBlur != nullptr) {
			mBlur->SetRenderOpacity(BackgroundAlpha);
		}

		if (mDim != nullptr) {
			mDim->SetRenderOpacity(BackgroundAlpha);
		}

		if (mContent != nullptr) {
			mContent->SetRenderOpacity(ContentAlpha);
		}

		if (mPanel != nullptr) {
			PlaceCentered(mPanel, 0.0f, 0.0f, PanelWidth, PanelHeight, Scale);
			mPanel->SetCornerRadius(PanelCornerRadius * Scale);
		}

		PlaceCentered(mTitle, 0.0f, TitleY, TitleWidth, TitleFontSize * 1.5f, Scale);
		PlaceCentered(mVolumeLabel, LabelCenterX, RowY, LabelWidth, RowFontSize * 1.5f, Scale);
		PlaceCentered(mVolumeSlider, SliderCenterX, RowY, SliderWidth, SliderHeight, Scale);
		PlaceCentered(mVolumeNumber, NumberCenterX, RowY, NumberWidth, RowFontSize * 1.5f, Scale);
		PlaceCentered(mMuteButton, MuteCenterX, RowY, MuteIconSize, MuteIconSize, Scale);
		PlaceCentered(mScaleLabel, LabelCenterX, ScaleRowY, LabelWidth, RowFontSize * 1.5f, Scale);
		PlaceCentered(mScaleSlider, SliderCenterX, ScaleRowY, SliderWidth, SliderHeight, Scale);
		PlaceCentered(mScaleNumber, NumberCenterX, ScaleRowY, NumberWidth, RowFontSize * 1.5f, Scale);
		PlaceCentered(mBackButton, 0.0f, BackY, BackWidth, BackHeight, Scale);

		if (mTitle != nullptr) {
			mTitle->SetFontSize(TitleFontSize * Scale);
		}

		if (mVolumeLabel != nullptr) {
			mVolumeLabel->SetFontSize(RowFontSize * Scale);
		}

		if (mVolumeNumber != nullptr) {
			mVolumeNumber->SetFontSize(RowFontSize * Scale);
		}

		if (mVolumeSlider != nullptr) {
			mVolumeSlider->SetTrackThickness(SliderTrackThickness * Scale);
			mVolumeSlider->SetHandleSize(SliderHandleSize * Scale);
		}

		if (mScaleLabel != nullptr) {
			mScaleLabel->SetFontSize(RowFontSize * Scale);
		}

		if (mScaleNumber != nullptr) {
			mScaleNumber->SetFontSize(RowFontSize * Scale);
		}

		if (mScaleSlider != nullptr) {
			mScaleSlider->SetTrackThickness(SliderTrackThickness * Scale);
			mScaleSlider->SetHandleSize(SliderHandleSize * Scale);
		}
	}

	void UOptionsOverlayWidget::UpdateHover(float DeltaTime) {
		const float Step{std::isfinite(DeltaTime) ? std::max(DeltaTime, 0.0f) / HoverDuration : 1.0f};
		const auto Advance = [Step](float& Progress, bool Target) {
			Progress = Target ? std::min(Progress + Step, 1.0f) : std::max(Progress - Step, 0.0f);
		};

		Advance(mBackHoverProgress, mBackHoverTarget);
		Advance(mMuteHoverProgress, mMuteHoverTarget);

		const float ContentAlpha{EaseOutCubic(RangeProgress(mElapsed, AnimationSeconds * ContentStartRatio, AnimationSeconds))};
		const float Scale{ContentStartScale + (1.0f - ContentStartScale) * ContentAlpha};

		if (mBackLabel != nullptr) {
			FVector4 Color{TextColor};
			Color.w = HoverIdleOpacity + (1.0f - HoverIdleOpacity) * mBackHoverProgress;
			mBackLabel->SetColorAndOpacity(Color);
			mBackLabel->SetFontSize(BackFontSize * Scale * (1.0f + (HoverScale - 1.0f) * mBackHoverProgress));
		}

		if (mMuteIcon != nullptr) {
			mMuteIcon->SetRenderOpacity(HoverIdleOpacity + (1.0f - HoverIdleOpacity) * mMuteHoverProgress);
		}
	}

	void UOptionsOverlayWidget::UpdateHitTest() {
		// 다 열린 뒤에만 누를 수 있다. 여는 중·닫는 중에는 클릭과 호버를 받지 않는다
		const Engine::ESlateVisibility Visibility{mState == EState::Open ? Engine::ESlateVisibility::Visible : Engine::ESlateVisibility::HitTestInvisible};

		if (mVolumeSlider != nullptr) {
			mVolumeSlider->SetVisibility(Visibility);
		}

		if (mMuteButton != nullptr) {
			mMuteButton->SetVisibility(Visibility);
		}

		if (mScaleSlider != nullptr) {
			mScaleSlider->SetVisibility(Visibility);
		}

		if (mBackButton != nullptr) {
			mBackButton->SetVisibility(Visibility);
		}
	}

	void UOptionsOverlayWidget::HandleInput() {
		if (mState != EState::Opening && mState != EState::Open) {
			return;
		}

		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

		if (Input != nullptr && Input->WasPressed(Core::EKey::Escape, Core::EInputRoute::Game)) {
			BeginClose();
		}
	}

	void UOptionsOverlayWidget::BeginClose() {
		if (mState != EState::Opening && mState != EState::Open) {
			return;
		}

		// 들어오던 중이면 지금 위치에서 거꾸로 되돌아간다
		mState = EState::Closing;

		// 히트 테스트가 꺼지면 언호버가 오지 않으므로 호버 목표를 직접 내린다
		mBackHoverTarget = false;
		mMuteHoverTarget = false;

		SaveSettings();
	}

	void UOptionsOverlayWidget::SaveSettings() const {
		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};

		if (GameInstance == nullptr) {
			return;
		}

		if (Engine::UWeek15SettingsSubsystem* Settings{GameInstance->GetSubsystem<Engine::UWeek15SettingsSubsystem>()}) {
			// 쓰지 못하면 설정 저장소가 경고를 남긴다. 값은 이번 실행 동안 그대로 쓴다
			Settings->SaveSettings();
		}
	}

	void UOptionsOverlayWidget::FinishClose() {
		mState = EState::Closed;
		mElapsed = 0.0f;
		// HUD가 위젯 목록을 도는 중이라 스스로 빠질 수 없으므로 숨기기만 한다
		SetVisibility(Engine::ESlateVisibility::Collapsed);
	}

	void UOptionsOverlayWidget::SyncFromAudio() {
		const Engine::UAudioSubsystem* Audio{GetAudio()};

		if (mVolumeSlider != nullptr) {
			mVolumeSlider->SetValue(Audio != nullptr ? Audio->GetMasterVolume() : 1.0f);
		}

		RefreshVolumeDisplay();
	}

	void UOptionsOverlayWidget::RefreshVolumeDisplay() {
		const Engine::UAudioSubsystem* Audio{GetAudio()};
		const bool Muted{Audio != nullptr && Audio->IsMuted()};
		const float Volume{mVolumeSlider != nullptr ? mVolumeSlider->GetValue() : 1.0f};
		const float RowOpacity{Muted ? MutedRowOpacity : 1.0f};

		if (mVolumeNumber != nullptr) {
			mVolumeNumber->SetText(std::to_string(static_cast<Int32>(std::lround(Volume * 100.0f))));
			mVolumeNumber->SetRenderOpacity(RowOpacity);
		}

		if (mVolumeSlider != nullptr) {
			mVolumeSlider->SetRenderOpacity(RowOpacity);
		}

		if (mMuteIcon != nullptr) {
			Asset::UTexture2D* Texture{Muted ? mSpeakerMutedTexture.Get() : mSpeakerTexture.Get()};
			mMuteIcon->SetTexture(Texture);
			// 아이콘을 못 읽었으면 흰 사각형이 보이지 않게 숨긴다
			mMuteIcon->SetColorAndOpacity(Texture != nullptr ? TextColor : TransparentColor);
		}
	}

	Engine::UAudioSubsystem* UOptionsOverlayWidget::GetAudio() const {
		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};

		return GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UAudioSubsystem>() : nullptr;
	}

	void UOptionsOverlayWidget::HandleVolumeChanged(float Value) {
		if (Engine::UAudioSubsystem* Audio{GetAudio()}) {
			// 음소거 중에 볼륨을 움직이면 음소거를 푼다
			Audio->SetMuted(false);
			Audio->SetMasterVolume(Value);
		}

		RefreshVolumeDisplay();
	}

	void UOptionsOverlayWidget::HandleMuteClicked() {
		if (mState != EState::Open) {
			return;
		}

		if (Engine::UAudioSubsystem* Audio{GetAudio()}) {
			Audio->SetMuted(!Audio->IsMuted());
		}

		RefreshVolumeDisplay();
	}

	void UOptionsOverlayWidget::SyncFromUISettings() {
		const Engine::UUISettingsSubsystem* Settings{GetUISettings()};

		if (mScaleSlider != nullptr) {
			mScaleSlider->SetValue(ScaleStepToSliderValue(NearestScaleStep(Settings != nullptr ? Settings->GetUserUIScale() : 1.0f)));
		}

		SnapScaleSlider();
	}

	void UOptionsOverlayWidget::SnapScaleSlider() {
		const Int32 Step{SliderValueToScaleStep(mScaleSlider != nullptr ? mScaleSlider->GetValue() : 0.5f)};

		if (mScaleSlider != nullptr) {
			mScaleSlider->SetValue(ScaleStepToSliderValue(Step));
		}

		if (mScaleNumber != nullptr) {
			mScaleNumber->SetText(std::to_string(static_cast<Int32>(std::lround(UIScaleSteps[Step] * 100.0f))) + "%");
		}
	}

	Engine::UUISettingsSubsystem* UOptionsOverlayWidget::GetUISettings() const {
		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};

		return GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UUISettingsSubsystem>() : nullptr;
	}

	void UOptionsOverlayWidget::HandleScaleChanged(float Value) {
		(void)Value;
		// 끄는 동안에는 손잡이만 단계에 맞추고, 실제 UI 크기는 손을 뗄 때 바꾼다
		SnapScaleSlider();
	}

	void UOptionsOverlayWidget::HandleScaleDragEnded() {
		if (mScaleSlider == nullptr) {
			return;
		}

		if (Engine::UUISettingsSubsystem* Settings{GetUISettings()}) {
			Settings->SetUserUIScale(UIScaleSteps[SliderValueToScaleStep(mScaleSlider->GetValue())]);
		}
	}

	void UOptionsOverlayWidget::HandleBackClicked() {
		BeginClose();
	}
}
