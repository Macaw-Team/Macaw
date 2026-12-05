#include "Engine/Week15/UFallDirectionWidget.h"

#include "Core/Math/FVector4.h"
#include "Engine/AHUD.h"
#include "Engine/APlayerCameraManager.h"
#include "Engine/APlayerController.h"
#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Engine/FMinimalViewInfo.h"
#include "Engine/FSceneView.h"
#include "Engine/UI/FWidgetDrawList.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace Engine {
	namespace {
		// 크기 값은 모두 세로 1440 기준 논리 px(디자인 시안 1074 높이를 약 1.34배)
		// 표시가 떠 있는 시간과 그중 끝에서 흐려지는 시간(초)
		constexpr float ShowSeconds{1.6f};
		constexpr float FadeOutSeconds{0.5f};
		// 처음 나타날 때 커졌다 돌아오는 시간(초)과 배율
		constexpr float PopSeconds{0.15f};
		constexpr float PopScale{1.25f};
		// 첫 프레임처럼 긴 프레임이 표시를 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float MaxStepSeconds{1.0f / 30.0f};

		// 이 정도 화면 안쪽(NDC)까지는 화면 밖으로 본다. 가장자리에 걸친 사람은 잘 보이지 않는다
		constexpr float OnScreenLimit{0.95f};
		// 카메라를 돌려 화면 안에 들어오거나 다시 벗어날 때 흐려지고 진해지는 시간(초)
		constexpr float OnScreenFadeSeconds{0.2f};
		// 이 거리(m) 안에서 떨어지면 같은 표시로 묶는다
		constexpr float MergeDistance{4.0f};

		// 인원에 따른 세기: 1명이 Base, 한 명 늘 때마다 Step씩 진해지고 1에서 멈춘다
		constexpr float IntensityBase{0.6f};
		constexpr float IntensityStep{0.1f};

		// 빛 번짐: 가장자리 점을 중심으로 한 방사형 그라데이션 타원. 반지름은 화면 크기 비율이다(시안의 55% x 60% 타원이 75% 지점에서 사라지는 크기)
		constexpr float GlowRadiusXRatio{0.42f};
		constexpr float GlowRadiusYRatio{0.45f};
		// 중심 불투명도(세기 1일 때)와 중심에서 진한 색을 유지하는 구간
		constexpr float GlowCenterAlpha{0.62f};
		constexpr float GlowSolidStart{0.05f};
		const FVector4 GlowColor{0.86f, 0.12f, 0.08f, 1.0f};

		// 화살표: 가장자리에서 Inset만큼 안쪽에 두고 바깥을 가리킨다
		constexpr float ChevronInset{80.0f};
		// 바깥 갈매기 꺾쇠의 앞뒤 절반 길이, 좌우 절반 폭, 선 두께
		constexpr float ChevronHalfLength{20.0f};
		constexpr float ChevronHalfWidth{40.0f};
		constexpr float ChevronStroke{12.0f};
		// 안쪽 꺾쇠: 바깥 꼭짓점에서 뒤로 물러난 거리, 좌우 절반 폭, 선 두께
		constexpr float InnerChevronBack{19.0f};
		constexpr float InnerChevronHalfWidth{24.0f};
		constexpr float InnerChevronStroke{8.0f};
		// 화살표 불투명도 하한(세기가 약해도 보이게). 안쪽 꺾쇠는 바깥 꺾쇠보다 옅게 그린다
		constexpr float ChevronMinOpacity{0.35f};
		constexpr float InnerChevronOpacity{0.55f};
		const FVector4 ChevronColor{1.0f, 0.302f, 0.239f, 1.0f};

		// 화살표와 숫자는 화면 아래 조작법 띠(높이 100)에 가리지 않게 아래 가장자리를 이만큼 올려 잡는다
		constexpr float BottomSafeInset{100.0f};

		// "-N" 숫자: 가장자리에서 Inset만큼 안쪽 가운데
		constexpr float LabelInset{170.0f};
		constexpr float LabelFontSize{40.0f};
		constexpr float LabelWidth{160.0f};
		constexpr float LabelHeight{56.0f};
		constexpr float LabelShadowOffset{3.0f};
		const FVector4 LabelColor{1.0f, 1.0f, 1.0f, 1.0f};
		const FVector4 LabelShadowColor{0.55f, 0.04f, 0.02f, 0.85f};

		// 화면 가운데에서 Direction 쪽으로 뻗은 선이 화면 가장자리와 만나는 점
		FVector2 EdgePoint(const Engine::FWidgetRect& Rect, const FVector2& Direction) {
			const float HalfWidth{Rect.mWidth * 0.5f};
			const float HalfHeight{Rect.mHeight * 0.5f};
			const float ScaleX{std::abs(Direction.x) > 0.0001f ? HalfWidth / std::abs(Direction.x) : 1.0e9f};
			const float ScaleY{std::abs(Direction.y) > 0.0001f ? HalfHeight / std::abs(Direction.y) : 1.0e9f};
			const float Scale{std::min(ScaleX, ScaleY)};

			return {Rect.mX + HalfWidth + Direction.x * Scale, Rect.mY + HalfHeight + Direction.y * Scale};
		}

		// From에서 To까지 둥근 끝 선. 끝이 둥근 사각형(캡슐)을 선 방향으로 돌려 그린다
		void AddStroke(Engine::FWidgetDrawList& OutDrawList, const FVector2& From, const FVector2& To, float Thickness, const FVector4& Color, Int32 ZOrder) {
			const float DeltaX{To.x - From.x};
			const float DeltaY{To.y - From.y};
			const float Length{std::sqrt(DeltaX * DeltaX + DeltaY * DeltaY) + Thickness};
			const FVector2 Center{(From.x + To.x) * 0.5f, (From.y + To.y) * 0.5f};

			Engine::FWidgetRectStyle Style{};
			Style.mCornerRadius = Thickness * 0.5f;
			Style.mRotation = std::atan2(DeltaY, DeltaX);
			OutDrawList.AddSolidRect({Center.x - Length * 0.5f, Center.y - Thickness * 0.5f, Length, Thickness}, Color, ZOrder, Style);
		}

		// Tip을 꼭짓점으로 Forward 반대쪽으로 벌어지는 꺾쇠(∧를 Forward로 돌린 모양)
		void AddChevron(Engine::FWidgetDrawList& OutDrawList, const FVector2& Tip, const FVector2& Forward, float BackLength, float HalfWidth, float Thickness, const FVector4& Color, Int32 ZOrder) {
			const FVector2 Side{-Forward.y, Forward.x};
			const FVector2 Back{Tip.x - Forward.x * BackLength, Tip.y - Forward.y * BackLength};

			AddStroke(OutDrawList, Tip, {Back.x + Side.x * HalfWidth, Back.y + Side.y * HalfWidth}, Thickness, Color, ZOrder);
			AddStroke(OutDrawList, Tip, {Back.x - Side.x * HalfWidth, Back.y - Side.y * HalfWidth}, Thickness, Color, ZOrder);
		}

		FVector4 WithAlpha(const FVector4& Color, float Alpha) {
			return {Color.x, Color.y, Color.z, Color.w * Alpha};
		}
	}

	UFallDirectionWidget::UFallDirectionWidget() = default;

	UFallDirectionWidget::~UFallDirectionWidget() = default;

	void UFallDirectionWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxStepSeconds) : 0.0f};

		for (FIndicator& Indicator : mIndicators) {
			if (Indicator.mCount == 0) {
				continue;
			}

			Indicator.mElapsed += Step;

			if (Indicator.mElapsed >= ShowSeconds) {
				Indicator = {};
			}
		}

		ConsumeFalls();
		UpdateDirections(Step);
	}

	void UFallDirectionWidget::SetShouldShow(bool ShouldShow) {
		if (mShouldShow == ShouldShow) {
			return;
		}

		mShouldShow = ShouldShow;

		if (!ShouldShow) {
			mIndicators = {};
		}
	}

	void UFallDirectionWidget::ConsumeFalls() {
		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		const Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};

		if (Crowd == nullptr) {
			return;
		}

		const Uint32 Serial{Crowd->GetFallEventSerial()};

		// 위젯이 늦게 생겼으면 그 전에 떨어진 사람은 보이지 않는다
		if (!mFallSerialInitialized) {
			mFallSerialInitialized = true;
			mLastFallSerial = Serial;

			return;
		}

		if (Serial == mLastFallSerial) {
			return;
		}

		mLastFallSerial = Serial;

		if (!mShouldShow) {
			return;
		}

		for (const FVector& Location : Crowd->GetRecentFallLocations()) {
			FVector2 Direction{0.0f, 1.0f};

			if (!ProjectDirection(Location, Direction)) {
				continue;
			}

			// 가장 가까운 표시를 찾고, 묶을 거리 밖이면 빈 칸에 새로 띄운다. 빈 칸이 없으면 가장 가까운 표시에 묶는다
			FIndicator* Nearest{};
			FIndicator* Empty{};
			float NearestDistanceSquared{};

			for (FIndicator& Indicator : mIndicators) {
				if (Indicator.mCount == 0) {
					Empty = Empty != nullptr ? Empty : &Indicator;
					continue;
				}

				const float DeltaX{Indicator.mLocation.x - Location.x};
				const float DeltaY{Indicator.mLocation.y - Location.y};
				const float DeltaZ{Indicator.mLocation.z - Location.z};
				const float DistanceSquared{DeltaX * DeltaX + DeltaY * DeltaY + DeltaZ * DeltaZ};

				if (Nearest == nullptr || DistanceSquared < NearestDistanceSquared) {
					Nearest = &Indicator;
					NearestDistanceSquared = DistanceSquared;
				}
			}

			const bool Merge{Nearest != nullptr && (NearestDistanceSquared <= MergeDistance * MergeDistance || Empty == nullptr)};

			if (Merge) {
				// 묶인 인원의 평균 위치로 옮긴다
				const float Weight{1.0f / static_cast<float>(Nearest->mCount + 1)};
				Nearest->mLocation = FVector{
					Nearest->mLocation.x + (Location.x - Nearest->mLocation.x) * Weight,
					Nearest->mLocation.y + (Location.y - Nearest->mLocation.y) * Weight,
					Nearest->mLocation.z + (Location.z - Nearest->mLocation.z) * Weight};
				++Nearest->mCount;
				Nearest->mElapsed = 0.0f;
			} else if (Empty != nullptr) {
				*Empty = {};
				Empty->mLocation = Location;
				Empty->mCount = 1;
				Empty->mDirection = Direction;
			}
		}
	}

	void UFallDirectionWidget::UpdateDirections(float DeltaTime) {
		const float FadeStep{OnScreenFadeSeconds > 0.0f ? DeltaTime / OnScreenFadeSeconds : 1.0f};

		for (FIndicator& Indicator : mIndicators) {
			if (Indicator.mCount == 0) {
				continue;
			}

			const bool Offscreen{ProjectDirection(Indicator.mLocation, Indicator.mDirection)};
			Indicator.mOffscreen = Offscreen ? std::min(Indicator.mOffscreen + FadeStep, 1.0f) : std::max(Indicator.mOffscreen - FadeStep, 0.0f);
		}
	}

	bool UFallDirectionWidget::ProjectDirection(const FVector& WorldLocation, FVector2& OutDirection) const {
		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		const Engine::APlayerController* Controller{World != nullptr ? World->GetFirstPlayerController() : nullptr};
		const Engine::APlayerCameraManager* CameraManager{Controller != nullptr ? Controller->GetPlayerCameraManager() : nullptr};
		Engine::FSceneView View{};

		if (CameraManager == nullptr || !CameraManager->GetCameraCacheView().CalcSceneView(mViewportSize, View)) {
			return false;
		}

		const FVector4 Clip{FVector4{WorldLocation, 1.0f} * View.mViewProjection};

		// 화면 방향(아래가 +Y). 카메라 뒤(w < 0)라도 w로 나누지 않은 x, y의 부호가 실제 좌우·위아래를 가리킨다
		const float ScreenX{Clip.x * mViewportSize.x};
		const float ScreenY{-Clip.y * mViewportSize.y};
		const float Length{std::sqrt(ScreenX * ScreenX + ScreenY * ScreenY)};

		// 화면 한가운데나 카메라 바로 뒤처럼 방향을 정할 수 없으면 지난 방향을 그대로 둔다
		if (Length > 0.0001f) {
			OutDirection = {ScreenX / Length, ScreenY / Length};
		}

		if (Clip.w > 0.0001f) {
			const float NdcX{Clip.x / Clip.w};
			const float NdcY{Clip.y / Clip.w};

			if (std::abs(NdcX) <= OnScreenLimit && std::abs(NdcY) <= OnScreenLimit) {
				return false;
			}
		}

		return true;
	}

	void UFallDirectionWidget::CollectDrawCommands(const Engine::FWidgetRect& AllocatedRect, float EffectiveOpacity, Int32 BaseZOrder, Engine::FWidgetDrawList& OutDrawList) const {
		if (AllocatedRect.mWidth > 0.0f && AllocatedRect.mHeight > 0.0f) {
			mViewportSize = {AllocatedRect.mWidth, AllocatedRect.mHeight};
		}

		if (!IsRendered()) {
			return;
		}

		const float Opacity{EffectiveOpacity * GetRenderOpacity()};

		if (Opacity <= 0.0001f) {
			return;
		}

		const Int32 ZOrder{BaseZOrder + GetZOrder()};

		for (const FIndicator& Indicator : mIndicators) {
			if (Indicator.mCount != 0 && Indicator.mOffscreen > 0.0001f) {
				DrawIndicator(Indicator, AllocatedRect, Opacity, ZOrder, OutDrawList);
			}
		}
	}

	void UFallDirectionWidget::DrawIndicator(const FIndicator& Indicator, const Engine::FWidgetRect& Rect, float Opacity, Int32 ZOrder, Engine::FWidgetDrawList& OutDrawList) const {
		const float FadeStart{ShowSeconds - FadeOutSeconds};
		const float Fade{Indicator.mElapsed <= FadeStart ? 1.0f : std::clamp(1.0f - (Indicator.mElapsed - FadeStart) / FadeOutSeconds, 0.0f, 1.0f)};
		const float Intensity{std::min(1.0f, IntensityBase + IntensityStep * static_cast<float>(Indicator.mCount - 1))};
		const float Alpha{Opacity * Fade * Indicator.mOffscreen};

		// 막 떨어졌을 때 화살표와 숫자가 살짝 커졌다 돌아온다
		const float PopAlpha{std::clamp(Indicator.mElapsed / PopSeconds, 0.0f, 1.0f)};
		const float Pop{PopScale + (1.0f - PopScale) * PopAlpha};

		const FVector2 Forward{Indicator.mDirection};
		const FVector2 Edge{EdgePoint(Rect, Forward)};
		// 화살표와 숫자는 아래 조작법 띠를 피한 영역의 가장자리에 둔다
		const Engine::FWidgetRect SafeRect{Rect.mX, Rect.mY, Rect.mWidth, std::max(Rect.mHeight - BottomSafeInset, 1.0f)};
		const FVector2 SafeEdge{EdgePoint(SafeRect, Forward)};

		// 빛 번짐. 사각형 가장자리에서 투명해지는 방사형 그라데이션이라 타원으로 보인다(모서리 쪽은 이미 투명)
		const float GlowRadiusX{Rect.mWidth * GlowRadiusXRatio};
		const float GlowRadiusY{Rect.mHeight * GlowRadiusYRatio};
		Engine::FWidgetRectStyle GlowStyle{};
		GlowStyle.mGradientType = Engine::EWidgetGradientType::Radial;
		GlowStyle.mGradientColor = WithAlpha(GlowColor, 0.0f);
		GlowStyle.mGradientStart = GlowSolidStart;
		OutDrawList.AddSolidRect({Edge.x - GlowRadiusX, Edge.y - GlowRadiusY, GlowRadiusX * 2.0f, GlowRadiusY * 2.0f}, WithAlpha(GlowColor, GlowCenterAlpha * Intensity * Alpha), ZOrder, GlowStyle);

		// 화살표. 바깥 꺾쇠 꼭짓점이 가장자리 쪽을 향한다
		const float ChevronAlpha{std::max(ChevronMinOpacity, Intensity) * Alpha};
		const FVector2 Center{SafeEdge.x - Forward.x * ChevronInset, SafeEdge.y - Forward.y * ChevronInset};
		const FVector2 Tip{Center.x + Forward.x * ChevronHalfLength * Pop, Center.y + Forward.y * ChevronHalfLength * Pop};
		const FVector2 InnerTip{Tip.x - Forward.x * InnerChevronBack * Pop, Tip.y - Forward.y * InnerChevronBack * Pop};

		AddChevron(OutDrawList, InnerTip, Forward, ChevronHalfLength * Pop, InnerChevronHalfWidth * Pop, InnerChevronStroke * Pop, WithAlpha(ChevronColor, ChevronAlpha * InnerChevronOpacity), ZOrder + 1);
		AddChevron(OutDrawList, Tip, Forward, ChevronHalfLength * 2.0f * Pop, ChevronHalfWidth * Pop, ChevronStroke * Pop, WithAlpha(ChevronColor, ChevronAlpha), ZOrder + 1);

		// "-N" 숫자. 붉은 그림자를 아래에 한 번 더 그린다
		const Core::FString Text{"-" + std::to_string(Indicator.mCount)};
		const float FontSize{LabelFontSize * Pop};
		const FVector2 LabelCenter{SafeEdge.x - Forward.x * LabelInset, SafeEdge.y - Forward.y * LabelInset};
		const Engine::FWidgetRect LabelRect{LabelCenter.x - LabelWidth * 0.5f, LabelCenter.y - LabelHeight * 0.5f, LabelWidth, LabelHeight};
		const Engine::FWidgetRect ShadowRect{LabelRect.mX, LabelRect.mY + LabelShadowOffset, LabelRect.mWidth, LabelRect.mHeight};

		OutDrawList.AddText(ShadowRect, Text, FontSize, WithAlpha(LabelShadowColor, Alpha), Engine::EWidgetHorizontalAlignment::Center, Engine::EWidgetVerticalAlignment::Center, ZOrder + 2);
		OutDrawList.AddText(LabelRect, Text, FontSize, WithAlpha(LabelColor, Alpha), Engine::EWidgetHorizontalAlignment::Center, Engine::EWidgetVerticalAlignment::Center, ZOrder + 3);
	}
}
