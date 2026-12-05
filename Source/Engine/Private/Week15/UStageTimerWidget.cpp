#include "Engine/Week15/UStageTimerWidget.h"

#include "Asset/FAssetManager.h"
#include "Asset/UTexture2D.h"
#include "Core/FilePath.h"
#include "Core/Log/Log.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/AHUD.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UI/UTextBlock.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace Engine {
	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogStageTimerWidget, Log, All);

		// 빨간 경고와 펄스를 시작하는 남은 시간(초)
		constexpr float WarningSeconds{10.0f};
		// 펄스가 가장 클 때의 아이콘·글자 크기 배율
		constexpr float PulseScale{1.25f};

		// 아래 크기는 세로 1440 기준 논리 px. HUD가 실제 화면 높이에 맞춰 키운다
		// 화면 오른쪽·위 끝에서 패널까지의 간격
		constexpr float RightMargin{48.0f};
		constexpr float TopMargin{40.0f};
		// 패널 크기와 모서리
		constexpr float PanelWidth{230.0f};
		constexpr float PanelHeight{84.0f};
		constexpr float PanelCornerRadius{16.0f};
		// 패널 안쪽 좌우 여백
		constexpr float PanelPadding{18.0f};
		// 아이콘 크기와 아이콘·글자 사이 간격
		constexpr float IconSize{52.0f};
		constexpr float IconTextGap{12.0f};
		constexpr float FontSize{52.0f};
		// 펄스가 커졌다 돌아오는 시간(초)
		constexpr float PulseSeconds{0.4f};
		// 첫 프레임처럼 긴 프레임이 연출을 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float MaxStepSeconds{1.0f / 30.0f};

		constexpr const char* IconPath{"UI/Icons/T_Stopwatch.png"};

		const FVector4 PanelColor{0.06f, 0.09f, 0.13f, 0.8f};
		const FVector4 NormalColor{1.0f, 1.0f, 1.0f, 1.0f};
		const FVector4 WarningColor{1.0f, 0.25f, 0.2f, 1.0f};

		float EaseOutCubic(float Alpha) {
			const float Inverse{1.0f - std::clamp(Alpha, 0.0f, 1.0f)};

			return 1.0f - Inverse * Inverse * Inverse;
		}

		// 남은 시간을 올림해 표시한다. 0.2초가 남았을 때 0:00이 아니라 0:01로 보인다
		Int32 ToShownSeconds(float Remaining) {
			return static_cast<Int32>(std::ceil(std::max(Remaining, 0.0f)));
		}

		// 화면 우측 상단 모서리를 기준으로 (CenterX, CenterY)에 중심을 둔 Width×Height 상자를 놓는다
		// CenterX는 화면 오른쪽 끝에서 왼쪽으로의 거리를 음수로 준다
		void PlaceFromTopRight(Engine::UWidget& Widget, float CenterX, float CenterY, float Width, float Height) {
			Widget.SetAnchors({1.0f, 0.0f}, {1.0f, 0.0f});
			Widget.SetAlignment({0.5f, 0.5f});
			Widget.SetOffsets(CenterX, CenterY, Width, Height);
		}
	}

	UStageTimerWidget::UStageTimerWidget() = default;

	UStageTimerWidget::~UStageTimerWidget() = default;

	void UStageTimerWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}

		ApplyLayout();
	}

	void UStageTimerWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxStepSeconds) : 0.0f};

		if (mPulseElapsed >= 0.0f) {
			mPulseElapsed += Step;

			if (mPulseElapsed >= PulseSeconds) {
				mPulseElapsed = -1.0f;
			}
		}

		ApplyLayout();
	}

	void UStageTimerWidget::SetRemainingSeconds(float Seconds) {
		if (!std::isfinite(Seconds)) {
			return;
		}

		mRemainingSeconds = std::max(Seconds, 0.0f);

		const Int32 Shown{ToShownSeconds(mRemainingSeconds)};

		if (Shown == mShownSeconds) {
			return;
		}

		// 경고 구간 안에서 초가 바뀌면 펄스. 처음 표시할 때는 펄스하지 않는다
		if (mShownSeconds >= 0 && Shown > 0 && static_cast<float>(Shown) <= WarningSeconds) {
			mPulseElapsed = 0.0f;
		}

		mShownSeconds = Shown;
	}

	void UStageTimerWidget::BuildWidgetTree() {
		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("StageTimerCanvas");
		Canvas->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Canvas->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		std::unique_ptr<Engine::UImage> Panel{CoreUObject::NewObject<Engine::UImage>()};
		Panel->SetName("StageTimerPanel");
		Panel->SetColorAndOpacity(PanelColor);
		Panel->SetCornerRadius(PanelCornerRadius);
		Panel->SetZOrder(0);
		mPanel = Panel.get();
		mRootCanvas->AddChild(std::move(Panel));

		// 흰색 아이콘에 색을 곱해 평소에는 흰색, 경고 때는 빨간색으로 보인다
		std::unique_ptr<Engine::UImage> Icon{CoreUObject::NewObject<Engine::UImage>()};
		Icon->SetName("StageTimerIcon");
		Icon->SetZOrder(1);

		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};
		Core::FString Error{};

		if (Assets == nullptr) {
			MACAW_LOG(LogStageTimerWidget, Warning, "[StageTimer] No asset manager: the stopwatch icon will not be shown");
		} else if (Asset::UTexture2D* Texture{Assets->LoadTexture(Core::FilePath::FromUtf8(IconPath), Error)}) {
			Icon->SetTexture(Texture);
		} else {
			MACAW_LOG(LogStageTimerWidget, Warning, "[StageTimer] Cannot load icon '{}': {}", IconPath, Error);
		}

		mIcon = Icon.get();
		mRootCanvas->AddChild(std::move(Icon));

		// 가운데 정렬이라 펄스가 글자 상자 중심에서 커진다
		std::unique_ptr<Engine::UTextBlock> Text{CoreUObject::NewObject<Engine::UTextBlock>()};
		Text->SetName("StageTimerText");
		Text->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Center);
		Text->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
		Text->SetZOrder(1);
		mText = Text.get();
		mRootCanvas->AddChild(std::move(Text));
	}

	void UStageTimerWidget::ApplyLayout() {
		if (mPanel == nullptr || mIcon == nullptr || mText == nullptr) {
			return;
		}

		const Int32 Shown{std::max(mShownSeconds, 0)};
		char Buffer[16]{};
		std::snprintf(Buffer, sizeof(Buffer), "%d:%02d", Shown / 60, Shown % 60);
		mText->SetText(Buffer);

		const bool Warning{static_cast<float>(Shown) <= WarningSeconds};
		const FVector4& Color{Warning ? WarningColor : NormalColor};
		mText->SetColorAndOpacity(Color);
		mIcon->SetColorAndOpacity(Color);

		float Scale{1.0f};

		if (mPulseElapsed >= 0.0f) {
			// 초가 바뀌는 순간 가장 크고 PulseSeconds 동안 제 크기로 돌아온다
			const float Alpha{EaseOutCubic(mPulseElapsed / PulseSeconds)};
			Scale = PulseScale + (1.0f - PulseScale) * Alpha;
		}

		// 패널 왼쪽 끝과 세로 중심(화면 우측 상단 기준)
		const float PanelLeft{-(RightMargin + PanelWidth)};
		const float CenterY{TopMargin + PanelHeight * 0.5f};

		PlaceFromTopRight(*mPanel, PanelLeft + PanelWidth * 0.5f, CenterY, PanelWidth, PanelHeight);

		const float IconCenterX{PanelLeft + PanelPadding + IconSize * 0.5f};
		const float ScaledIcon{IconSize * Scale};
		PlaceFromTopRight(*mIcon, IconCenterX, CenterY, ScaledIcon, ScaledIcon);

		// 글자 상자는 아이콘 오른쪽부터 패널 오른쪽 여백까지. 펄스로 커져도 잘리지 않도록 높이는 패널보다 크게 둔다
		const float TextLeft{PanelLeft + PanelPadding + IconSize + IconTextGap};
		const float TextRight{-(RightMargin + PanelPadding)};
		PlaceFromTopRight(*mText, (TextLeft + TextRight) * 0.5f, CenterY, TextRight - TextLeft, PanelHeight * 2.0f);
		mText->SetFontSize(FontSize * Scale);
	}
}
