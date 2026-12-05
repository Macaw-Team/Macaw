#include "Engine/Week15/UFastForwardIndicatorWidget.h"

#include "Asset/FAssetManager.h"
#include "Asset/UTexture2D.h"
#include "Core/FilePath.h"
#include "Core/Log/Log.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/AHUD.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Engine {
	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogFastForwardIndicator, Log, All);

		// 아래 크기는 세로 1440 기준 논리 px. HUD가 실제 화면 높이에 맞춰 키운다
		// 아이콘 크기(px)
		constexpr float IconSize{200.0f};
		// 화면 아래 끝에서 아이콘 아래 끝까지의 거리(px). 조작법 띠 높이는 100
		constexpr float BottomOffset{300.0f};

		// 나타나고 사라지는 시간(초)
		constexpr float FadeSeconds{0.12f};
		// 사라진 상태에서의 크기 배율. 나타날 때 이 크기에서 제 크기로 커진다
		constexpr float HiddenScale{0.8f};
		// 첫 프레임처럼 긴 프레임이 연출을 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float MaxStepSeconds{1.0f / 30.0f};

		// 명령 아이콘과 같은 모양(고리 + 흰 도형)의 빨리감기 아이콘
		constexpr const char* IconPath{"UI/Icons/T_FastForward.png"};
	}

	UFastForwardIndicatorWidget::UFastForwardIndicatorWidget() = default;

	UFastForwardIndicatorWidget::~UFastForwardIndicatorWidget() = default;

	void UFastForwardIndicatorWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}

		ApplyLayout();
	}

	void UFastForwardIndicatorWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxStepSeconds) : 0.0f};
		const float Target{mActive ? 1.0f : 0.0f};
		const float Change{Step / FadeSeconds};

		mShownAmount = mShownAmount < Target ? std::min(mShownAmount + Change, Target) : std::max(mShownAmount - Change, Target);

		ApplyLayout();
	}

	void UFastForwardIndicatorWidget::SetActive(bool Active) {
		mActive = Active;
	}

	void UFastForwardIndicatorWidget::BuildWidgetTree() {
		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("FastForwardIndicatorCanvas");
		Canvas->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Canvas->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		std::unique_ptr<Engine::UImage> Icon{CoreUObject::NewObject<Engine::UImage>()};
		Icon->SetName("FastForwardIcon");

		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};
		Core::FString Error{};

		if (Assets == nullptr) {
			MACAW_LOG(LogFastForwardIndicator, Warning, "[FastForward] No asset manager: the fast forward icon will not be shown");
		} else if (Asset::UTexture2D* Texture{Assets->LoadTexture(Core::FilePath::FromUtf8(IconPath), Error)}) {
			Icon->SetTexture(Texture);
		} else {
			MACAW_LOG(LogFastForwardIndicator, Warning, "[FastForward] Cannot load icon '{}': {}", IconPath, Error);
		}

		mIcon = Icon.get();
		mRootCanvas->AddChild(std::move(Icon));
	}

	void UFastForwardIndicatorWidget::ApplyLayout() {
		if (mIcon == nullptr) {
			return;
		}

		mIcon->SetVisibility(mShownAmount > 0.0f ? Engine::ESlateVisibility::HitTestInvisible : Engine::ESlateVisibility::Collapsed);

		const float Size{IconSize * std::lerp(HiddenScale, 1.0f, mShownAmount)};
		// 크기가 변해도 같은 중심에서 커지고 작아진다
		const float CenterY{-(BottomOffset + IconSize * 0.5f)};

		mIcon->SetAnchors({0.5f, 1.0f}, {0.5f, 1.0f});
		mIcon->SetAlignment({0.5f, 0.5f});
		mIcon->SetOffsets(0.0f, CenterY, Size, Size);
		mIcon->SetRenderOpacity(mShownAmount);
	}
}
