#include "Engine/Week15/UPlayerLivesWidget.h"

#include "Asset/FAssetManager.h"
#include "Asset/UTexture2D.h"
#include "Core/FilePath.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/AHUD.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/UStageFailSubsystem.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Engine {
	namespace {
		// 크기 값은 UCrowdCounterWidget 과 같은 세로 1440 기준 논리 px. 패널은 구출/추락 카운터 바로 오른쪽에 같은 높이로 둔다
		constexpr float ScreenMargin{32.0f};
		constexpr float CounterPanelWidth{188.0f};
		constexpr float PanelGap{12.0f};
		constexpr float PanelPaddingX{16.0f};
		constexpr float PanelCornerRadius{16.0f};

		// 개 얼굴 아이콘 한 칸의 크기와 칸 사이 간격
		constexpr float IconSize{44.0f};
		constexpr float IconGap{2.0f};
		constexpr float PanelPaddingY{12.0f};
		constexpr float PanelHeight{IconSize + PanelPaddingY * 2.0f};
		// 숨기고 나타나는 시간(초)
		constexpr float FadeSeconds{0.2f};
		// 첫 프레임처럼 긴 프레임이 연출을 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float MaxStepSeconds{1.0f / 30.0f};

		const FVector4 PanelColor{0.071f, 0.082f, 0.11f, 0.78f};
		// 텍스처를 못 불러왔을 때 대신 쓰는 색
		const FVector4 FallbackColor{0.89f, 0.72f, 0.46f, 1.0f};
		// SK_Pup 얼굴을 Blender 에서 투명 배경으로 렌더한 아이콘. 잃은 목숨은 같은 이미지를 흑백으로 만든 것
		constexpr const char* LifeIconPath{"UI/Icons/T_PupLife.png"};
		constexpr const char* LostIconPath{"UI/Icons/T_PupLifeLost.png"};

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
	}

	UPlayerLivesWidget::UPlayerLivesWidget() = default;

	UPlayerLivesWidget::~UPlayerLivesWidget() = default;

	void UPlayerLivesWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}

		UpdateLives();
	}

	void UPlayerLivesWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		UpdateLives();
		UpdateFade(DeltaTime);
	}

	void UPlayerLivesWidget::SetShouldShow(bool ShouldShow) {
		mShouldShow = ShouldShow;
	}

	void UPlayerLivesWidget::BuildWidgetTree() {
		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("PlayerLivesCanvas");
		Canvas->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Canvas->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		const Int32 Count{Engine::UStageFailSubsystem::StartingLives};
		const float PanelWidth{PanelPaddingX * 2.0f + IconSize * static_cast<float>(Count) + IconGap * static_cast<float>(std::max(Count - 1, 0))};

		std::unique_ptr<Engine::UImage> Panel{MakeShape("PlayerLivesPanel", PanelColor, PanelCornerRadius)};
		PlaceAt(*Panel, ScreenMargin + CounterPanelWidth + PanelGap, ScreenMargin, PanelWidth, PanelHeight);
		mRootCanvas->AddChild(std::move(Panel));

		mIcons.clear();

		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};
		Core::FString Error{};

		if (Assets != nullptr) {
			mLifeTexture = CoreUObject::MakeObjectRef(Assets->LoadTexture(Core::FilePath::FromUtf8(LifeIconPath), Error));
			mLostTexture = CoreUObject::MakeObjectRef(Assets->LoadTexture(Core::FilePath::FromUtf8(LostIconPath), Error));
		}

		if (mLifeTexture.Get() == nullptr || mLostTexture.Get() == nullptr) {
			mLifeTexture = {};
			mLostTexture = {};
		}

		for (Int32 Index{}; Index < Count; ++Index) {
			BuildIcon(static_cast<Index_t>(Index));
		}
	}

	void UPlayerLivesWidget::BuildIcon(Index_t Index) {
		const float Left{ScreenMargin + CounterPanelWidth + PanelGap + PanelPaddingX + (IconSize + IconGap) * static_cast<float>(Index)};
		const float Top{ScreenMargin + (PanelHeight - IconSize) * 0.5f};

		std::unique_ptr<Engine::UImage> Icon{MakeShape("PlayerLifeIcon", {1.0f, 1.0f, 1.0f, 1.0f}, 0.0f)};
		PlaceAt(*Icon, Left, Top, IconSize, IconSize);

		// 텍스처가 없으면 단색 원으로 대신한다
		if (mLifeTexture.Get() == nullptr) {
			Icon->SetColorAndOpacity(FallbackColor);
			Icon->SetCornerRadius(IconSize * 0.5f);
		}

		mIcons.push_back(Icon.get());
		mRootCanvas->AddChild(std::move(Icon));
	}

	void UPlayerLivesWidget::UpdateLives() {
		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		const Engine::UStageFailSubsystem* StageFail{World != nullptr ? World->GetSubsystem<Engine::UStageFailSubsystem>() : nullptr};

		// 서브시스템이 없는 월드(메인 메뉴 등)에서는 목숨이 가득한 것으로 보인다
		const Int32 Lives{StageFail != nullptr ? StageFail->GetLives() : Engine::UStageFailSubsystem::StartingLives};

		if (Lives == mShownLives) {
			return;
		}

		mShownLives = Lives;

		for (Index_t Index{}; Index < mIcons.size(); ++Index) {
			// 앞에서부터 남은 목숨만큼 컬러, 나머지는 흑백
			SetIconGray(Index, static_cast<Int32>(Index) >= Lives);
		}
	}

	void UPlayerLivesWidget::SetIconGray(Index_t Index, bool Gray) {
		Engine::UImage* Icon{mIcons[Index]};

		if (Icon == nullptr) {
			return;
		}

		if (Asset::UTexture2D* Texture{Gray ? mLostTexture.Get() : mLifeTexture.Get()}) {
			Icon->SetTexture(Texture);
		} else {
			const float Luma{FallbackColor.x * 0.299f + FallbackColor.y * 0.587f + FallbackColor.z * 0.114f};
			Icon->SetColorAndOpacity(Gray ? FVector4{Luma, Luma, Luma, 1.0f} : FallbackColor);
		}
	}

	void UPlayerLivesWidget::UpdateFade(float DeltaTime) {
		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxStepSeconds) : 0.0f};
		const float Target{mShouldShow ? 1.0f : 0.0f};
		const float MaxDelta{FadeSeconds > 0.0f ? Step / FadeSeconds : 1.0f};

		mShownAmount = mShownAmount < Target ? std::min(mShownAmount + MaxDelta, Target) : std::max(mShownAmount - MaxDelta, Target);

		if (mRootCanvas != nullptr) {
			mRootCanvas->SetRenderOpacity(mShownAmount);
		}
	}
}
