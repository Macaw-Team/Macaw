#include "Engine/Week15/UCommandSelectorWidget.h"

#include "Asset/FAssetManager.h"
#include "Asset/UTexture2D.h"
#include "Core/FilePath.h"
#include "Core/Log/Log.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/AHUD.h"
#include "Engine/APlayerController.h"
#include "Engine/GameLogic/AEscapeCharacter.h"
#include "Engine/Subsystem/UScreenTransitionSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UI/UTextBlock.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Engine {
	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogCommandSelector, Log, All);

		// 크기 값은 모두 세로 1440 기준 논리 px
		// 선택된/선택되지 않은 아이콘 크기(px)
		constexpr float SelectedIconSize{100.0f};
		constexpr float UnselectedIconSize{70.0f};
		// 선택되지 않은 아이콘·이름 불투명도
		constexpr float UnselectedOpacity{0.45f};
		// 선택 전환 시간(초)
		constexpr float TransitionSeconds{0.2f};
		// 보유 명령이 바뀔 때 항목이 비켜서고 나타나는 시간(초)
		constexpr float RosterSeconds{0.3f};
		// 이웃한 항목 중심 사이 간격(px)
		constexpr float SlotSpacing{150.0f};
		// 화면 위 끝에서 선택된 아이콘 위 끝까지의 간격(px)
		constexpr float TopMargin{40.0f};
		// 아이콘 칸 아래 끝과 이름 사이 간격(px)
		constexpr float LabelGap{4.0f};
		// 이름 글자 크기와 칸 크기(px)
		constexpr float LabelFontSize{22.0f};
		constexpr float LabelWidth{170.0f};
		constexpr float LabelHeight{33.0f};

		// 목록이 내려오는/올라가는 시간(초)
		constexpr float SlideInSeconds{0.5f};
		constexpr float SlideOutSeconds{0.35f};
		// 첫 프레임처럼 긴 프레임이 연출을 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float MaxStepSeconds{1.0f / 30.0f};
		// 내려올 때 제자리를 지나쳤다 돌아오는 정도(ease-out back 계수, 약 10% 지나친다)
		constexpr float Overshoot{1.70158f};
		// 다 숨었을 때 위로 밀어 올리는 거리(px): 화면 위 끝에서 이름 아래 끝까지
		constexpr float HideDistance{TopMargin + SelectedIconSize + LabelGap + LabelHeight};

		const FVector4 IconColor{1.0f, 1.0f, 1.0f, 1.0f};
		const FVector4 LabelColor{1.0f, 1.0f, 1.0f, 1.0f};

		struct FCommandEntryDesc {
			Engine::EEscapeCommand mCommand;
			const char* mLabel;
			// 콘텐츠 루트 기준. 칸에 띄우는 파티클과 같은 그림을 쓴다
			const char* mIconPath;
		};

		// 왼쪽부터 E 로 순환하는 순서
		constexpr FCommandEntryDesc Entries[]{
			{Engine::EEscapeCommand::Turn, "TURN", "Particles/Arrow/T_Arrow.png"},
			{Engine::EEscapeCommand::Jump, "JUMP", "Particles/Arrow/T_Jump.png"},
			{Engine::EEscapeCommand::HighJump, "LONG JUMP", "Particles/Arrow/T_HighJump.png"},
		};

		float EaseOutCubic(float Alpha) {
			const float Inverse{1.0f - std::clamp(Alpha, 0.0f, 1.0f)};

			return 1.0f - Inverse * Inverse * Inverse;
		}

		float EaseOutBack(float Alpha) {
			const float Shifted{std::clamp(Alpha, 0.0f, 1.0f) - 1.0f};

			return 1.0f + (Overshoot + 1.0f) * Shifted * Shifted * Shifted + Overshoot * Shifted * Shifted;
		}
	}

	UCommandSelectorWidget::UCommandSelectorWidget() = default;

	UCommandSelectorWidget::~UCommandSelectorWidget() = default;

	void UCommandSelectorWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}

		UpdateRoster(0.0f);
		UpdateSelection(FindSelectedCommand(), 0.0f);
		ApplyLayout();
	}

	void UCommandSelectorWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		UpdateRoster(DeltaTime);
		UpdateSelection(FindSelectedCommand(), DeltaTime);
		UpdateSlide(DeltaTime);
		ApplyLayout();
	}

	void UCommandSelectorWidget::SetShouldShow(bool ShouldShow) {
		mShouldShow = ShouldShow;
	}

	void UCommandSelectorWidget::SetTransitionHeld(bool Held) {
		mTransitionHeld = Held;
	}

	void UCommandSelectorWidget::SetIntroDelay(float Seconds) {
		mIntroDelay = std::isfinite(Seconds) ? std::max(Seconds, 0.0f) : 0.0f;
	}

	void UCommandSelectorWidget::UpdateSlide(float DeltaTime) {
		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxStepSeconds) : 0.0f};

		if (mIntroPending) {
			if (!IsScreenTransitioning()) {
				mIntroWaited += Step;
				mIntroPending = mIntroWaited < mIntroDelay;
			}

			return;
		}

		if (mShowTarget != mShouldShow) {
			mShowTarget = mShouldShow;
			mStartAmount = mShownAmount;
			mSlideElapsed = 0.0f;
		}

		mSlideElapsed += Step;

		const float Duration{mShowTarget ? SlideInSeconds : SlideOutSeconds};
		const float Alpha{std::clamp(mSlideElapsed / Duration, 0.0f, 1.0f)};
		// 내려올 때는 ease-out back, 올라갈 때는 ease-in cubic
		const float Eased{mShowTarget ? EaseOutBack(Alpha) : Alpha * Alpha * Alpha};

		mShownAmount = std::lerp(mStartAmount, mShowTarget ? 1.0f : 0.0f, Eased);
	}

	bool UCommandSelectorWidget::IsScreenTransitioning() const {
		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		const Engine::UScreenTransitionSubsystem* ScreenTransition{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UScreenTransitionSubsystem>() : nullptr};

		return ScreenTransition != nullptr && ScreenTransition->IsTransitioning();
	}

	void UCommandSelectorWidget::BuildWidgetTree() {
		static_assert(std::size(Entries) == EntryCount);

		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("CommandSelectorCanvas");
		Canvas->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Canvas->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};

		if (Assets == nullptr) {
			MACAW_LOG(LogCommandSelector, Warning, "[CommandSelector] No asset manager: icons will not be shown");
		}

		for (Int32 Index{}; Index < EntryCount; ++Index) {
			const FCommandEntryDesc& Desc{Entries[Index]};

			std::unique_ptr<Engine::UImage> Icon{CoreUObject::NewObject<Engine::UImage>()};
			Icon->SetName("CommandSelectorIcon");
			Icon->SetColorAndOpacity(IconColor);

			Asset::UTexture2D* Texture{};
			Core::FString Error{};

			if (Assets != nullptr) {
				Texture = Assets->LoadTexture(Core::FilePath::FromUtf8(Desc.mIconPath), Error);
			}

			if (Texture != nullptr) {
				Icon->SetTexture(Texture);
			} else {
				// 텍스처가 없으면 흰 사각형이 보이지 않게 숨긴다
				Icon->SetColorAndOpacity({0.0f, 0.0f, 0.0f, 0.0f});
				MACAW_LOG(LogCommandSelector, Warning, "[CommandSelector] Cannot load icon '{}': {}", Desc.mIconPath, Error);
			}

			mIcons[Index] = Icon.get();
			mRootCanvas->AddChild(std::move(Icon));

			std::unique_ptr<Engine::UTextBlock> Label{CoreUObject::NewObject<Engine::UTextBlock>()};
			Label->SetName("CommandSelectorLabel");
			Label->SetText(Desc.mLabel);
			Label->SetFontSize(LabelFontSize);
			Label->SetColorAndOpacity(LabelColor);
			Label->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Center);
			Label->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
			mLabels[Index] = Label.get();
			mRootCanvas->AddChild(std::move(Label));
		}
	}

	const Engine::AEscapeCharacter* UCommandSelectorWidget::FindCharacter() const {
		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		const Engine::APlayerController* Controller{World != nullptr ? World->GetFirstPlayerController() : nullptr};

		return Controller != nullptr ? CoreUObject::Cast<Engine::AEscapeCharacter>(Controller->GetPawn()) : nullptr;
	}

	Engine::EEscapeCommand UCommandSelectorWidget::FindSelectedCommand() const {
		const Engine::AEscapeCharacter* Character{FindCharacter()};

		return Character != nullptr ? Character->GetSelectedCommand() : Engine::EEscapeCommand::None;
	}

	void UCommandSelectorWidget::UpdateRoster(float DeltaTime) {
		const Engine::AEscapeCharacter* Character{FindCharacter()};

		if (Character == nullptr) {
			return;
		}

		bool Owned[EntryCount]{};
		Int32 OwnedCount{};
		bool Changed{!mRosterInitialized};

		for (Int32 Index{}; Index < EntryCount; ++Index) {
			Owned[Index] = Character->HasCommand(Entries[Index].mCommand);
			OwnedCount += Owned[Index] ? 1 : 0;
			Changed = Changed || Owned[Index] != mOwned[Index];
		}

		if (Changed) {
			Int32 Slot{};

			for (Int32 Index{}; Index < EntryCount; ++Index) {
				// 가진 항목만 왼쪽부터 채워 화면 가운데에 모은다. 사라지는 항목은 제자리에서 사라진다
				mTargetCenterX[Index] = Owned[Index] ? (static_cast<float>(Slot++) - static_cast<float>(OwnedCount - 1) * 0.5f) * SlotSpacing : mCenterX[Index];
				mOwned[Index] = Owned[Index];
				mStartPresence[Index] = mRosterInitialized ? mPresence[Index] : (Owned[Index] ? 1.0f : 0.0f);
				// 새로 나타나는 항목은 밀려 오지 않고 자기 자리에서 커진다
				mStartCenterX[Index] = mRosterInitialized && mPresence[Index] > 0.0f ? mCenterX[Index] : mTargetCenterX[Index];
			}

			mRosterElapsed = mRosterInitialized ? 0.0f : RosterSeconds;
			mRosterInitialized = true;
		} else if (!mTransitionHeld && std::isfinite(DeltaTime) && DeltaTime > 0.0f) {
			mRosterElapsed = std::min(mRosterElapsed + std::min(DeltaTime, MaxStepSeconds), RosterSeconds);
		}

		const float Alpha{EaseOutCubic(mRosterElapsed / RosterSeconds)};

		for (Int32 Index{}; Index < EntryCount; ++Index) {
			mPresence[Index] = std::lerp(mStartPresence[Index], mOwned[Index] ? 1.0f : 0.0f, Alpha);
			mCenterX[Index] = std::lerp(mStartCenterX[Index], mTargetCenterX[Index], Alpha);
		}
	}

	void UCommandSelectorWidget::UpdateSelection(Engine::EEscapeCommand Selected, float DeltaTime) {
		if (Selected != mSelected) {
			// 처음 고른 명령이 정해질 때는 전환 없이 바로 그 모습으로 보인다
			const bool Snap{mSelected == Engine::EEscapeCommand::None};
			mSelected = Selected;
			mElapsed = 0.0f;

			for (Int32 Index{}; Index < EntryCount; ++Index) {
				if (Snap) {
					mAmounts[Index] = Entries[Index].mCommand == mSelected ? 1.0f : 0.0f;
				}

				mStartAmounts[Index] = mAmounts[Index];
			}
		} else if (!mTransitionHeld && std::isfinite(DeltaTime) && DeltaTime > 0.0f) {
			mElapsed += DeltaTime;
		}

		const float Alpha{EaseOutCubic(mElapsed / TransitionSeconds)};

		for (Int32 Index{}; Index < EntryCount; ++Index) {
			const float Target{Entries[Index].mCommand == mSelected ? 1.0f : 0.0f};
			mAmounts[Index] = std::lerp(mStartAmounts[Index], Target, Alpha);
		}
	}

	void UCommandSelectorWidget::ApplyLayout() {
		if (mRootCanvas == nullptr) {
			return;
		}

		mRootCanvas->SetVisibility(mSelected != Engine::EEscapeCommand::None ? Engine::ESlateVisibility::HitTestInvisible : Engine::ESlateVisibility::Collapsed);

		// 다 올라가면 화면 밖에 있다
		const float SlideOffset{(mShownAmount - 1.0f) * HideDistance};
		// 모든 아이콘은 크기가 변해도 같은 가로선을 중심으로 한다
		const float IconCenterY{TopMargin + SelectedIconSize * 0.5f + SlideOffset};
		const float LabelTop{TopMargin + SelectedIconSize + LabelGap + SlideOffset};

		for (Int32 Index{}; Index < EntryCount; ++Index) {
			// 위치는 화면 위 가운데를 원점으로 한 px 값
			const float CenterX{mCenterX[Index]};
			const float Presence{mPresence[Index]};
			const float Size{std::lerp(UnselectedIconSize, SelectedIconSize, mAmounts[Index]) * Presence};
			const float Opacity{std::lerp(UnselectedOpacity, 1.0f, mAmounts[Index]) * Presence};
			const Engine::ESlateVisibility Visibility{Presence > 0.0f ? Engine::ESlateVisibility::HitTestInvisible : Engine::ESlateVisibility::Collapsed};

			if (Engine::UImage* Icon{mIcons[Index]}) {
				Icon->SetAnchors({0.5f, 0.0f}, {0.5f, 0.0f});
				Icon->SetAlignment({0.5f, 0.5f});
				Icon->SetOffsets(CenterX, IconCenterY, Size, Size);
				Icon->SetRenderOpacity(Opacity);
				Icon->SetVisibility(Visibility);
			}

			if (Engine::UTextBlock* Label{mLabels[Index]}) {
				Label->SetAnchors({0.5f, 0.0f}, {0.5f, 0.0f});
				Label->SetAlignment({0.5f, 0.0f});
				Label->SetOffsets(CenterX, LabelTop, LabelWidth, LabelHeight);
				Label->SetRenderOpacity(Opacity);
				Label->SetVisibility(Visibility);
			}
		}
	}
}
