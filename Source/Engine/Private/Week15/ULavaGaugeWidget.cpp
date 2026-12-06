#include "Engine/Week15/ULavaGaugeWidget.h"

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
		DEFINE_LOG_CATEGORY_STATIC(LogLavaGaugeWidget, Log, All);

		// 아래 크기는 세로 1440 기준 논리 px. HUD가 실제 화면 높이에 맞춰 키운다
		// 화면 오른쪽 끝에서 바까지의 간격
		constexpr float BarRightMargin{48.0f};
		constexpr float BarWidth{24.0f};
		constexpr float BarHeight{360.0f};
		// 용암 표면이 플레이어의 사망 높이 아래 이 거리(m) 안으로 들어오면 경고한다
		constexpr float WarningDistance{1.0f};

		// 배경이 용암 바깥으로 두르는 두께
		constexpr float BorderThickness{3.0f};
		// 도착지 깃발은 바 오른쪽에 두므로 BarRightMargin 안에 들어가는 크기로 둔다
		constexpr float GoalIconSize{36.0f};
		constexpr float GoalIconGap{4.0f};
		constexpr float GoalLineThickness{3.0f};
		constexpr float PlayerIconSize{36.0f};
		constexpr float PlayerIconGap{6.0f};
		constexpr float PlayerLineThickness{4.0f};
		// 플레이어 표시선이 바 좌우로 튀어나오는 길이
		constexpr float PlayerLineOverhang{4.0f};
		// 경고 깜빡임 한 번의 시간(초)
		constexpr float BlinkPeriodSeconds{0.5f};
		// 첫 프레임처럼 긴 프레임이 연출을 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float MaxStepSeconds{1.0f / 30.0f};

		// 바와 용암 몸통의 모서리 반지름. 물결 이미지는 사각형이라 크게 두면 바 끝에서 모서리가 삐져나온다
		constexpr float BarCornerRadius{6.0f};
		// 물결 띠의 높이와, 띠 위 끝에서 평균 수면까지의 거리
		constexpr float WaveStripHeight{32.0f};
		constexpr float WaveSurfaceOffset{8.0f};
		// 띠 위 끝에서 용암 몸통이 시작되는 곳까지의 거리. 파도의 골과 밝은 띠보다 아래이고,
		// 몸통의 둥근 위 모서리가 띠에 가려지도록 띠 아래 끝보다 BarCornerRadius 이상 위에 둔다
		constexpr float WaveBodyOffset{24.0f};
		// 물결 텍스처 해상도. 세로는 띠 높이의 1 px가 한 텍셀이다
		constexpr Int32 WaveTextureWidth{128};
		constexpr Int32 WaveTextureHeight{32};
		// 텍스처에 담는 파장 수. 바에 보이는 파장 수에 한 파장을 더한 만큼이 이 안에 들어가야 한다
		constexpr float TextureWaveCount{4.0f};
		// 바 폭에 보일 수 있는 가장 많은 파장 수
		constexpr float MaxVisibleWaveCount{TextureWaveCount - 1.0f};

		// 앞뒤 파도 두 겹의 파장(px)
		constexpr float FrontWaveLength{79.0f};
		constexpr float BackWaveLength{57.0f};

		// 앞뒤 파도의 진폭(px)과 속도(rad/s)
		constexpr float FrontWaveAmplitude{5.0f};
		constexpr float FrontWaveSpeed{3.2f};
		constexpr float BackWaveAmplitude{4.0f};
		constexpr float BackWaveSpeed{-4.7f};
		// 용암 몸통이 이 길이(px) 이상이면 아래 끝이 가장 짙은 색이 된다. 짧을수록 위쪽 색에 가깝게 두어 색이 급하게 변하지 않는다
		constexpr float FullGradientLength{120.0f};
		// 표면의 밝은 띠 두께(px)
		constexpr float SurfaceBandPixels{7.0f};
		constexpr float TwoPi{6.28318530718f};

		constexpr const char* GoalIconPath{"UI/Icons/T_GoalFlag.png"};
		constexpr const char* PlayerIconPath{"UI/Icons/T_Player.png"};

		const FVector4 BackgroundColor{0.06f, 0.09f, 0.13f, 0.8f};
		const FVector4 GoalColor{0.45f, 1.0f, 0.55f, 1.0f};
		const FVector4 PlayerColor{1.0f, 1.0f, 1.0f, 1.0f};
		const FVector4 WarningColor{1.0f, 0.15f, 0.1f, 1.0f};
		const FVector4 DeepLavaColor{0.55f, 0.06f, 0.02f, 1.0f};
		const FVector4 MidLavaColor{1.0f, 0.38f, 0.03f, 1.0f};
		const FVector4 HotLavaColor{1.0f, 0.82f, 0.25f, 1.0f};
		const FVector4 SurfaceColor{1.0f, 0.94f, 0.55f, 1.0f};

		FVector4 Mix(const FVector4& From, const FVector4& To, float Alpha) {
			const float Clamped{std::clamp(Alpha, 0.0f, 1.0f)};

			return {std::lerp(From.x, To.x, Clamped), std::lerp(From.y, To.y, Clamped), std::lerp(From.z, To.z, Clamped), std::lerp(From.w, To.w, Clamped)};
		}

		Uint8 ToByte(float Value) {
			return static_cast<Uint8>(std::clamp(Value, 0.0f, 1.0f) * 255.0f + 0.5f);
		}

		// 사인파 수면 아래를 채운 물결 텍스처. 수면의 RimColor가 SurfaceBandPixels에 걸쳐 FillColor로 바뀐다
		std::unique_ptr<Asset::UTexture2D> MakeWaveTexture(float Amplitude, const FVector4& RimColor, const FVector4& FillColor) {
			Core::TArray<Uint8> Pixels(static_cast<std::size_t>(WaveTextureWidth) * WaveTextureHeight * 4u, Uint8{});

			for (Int32 X{}; X < WaveTextureWidth; ++X) {
				const float U{(static_cast<float>(X) + 0.5f) / static_cast<float>(WaveTextureWidth)};
				const float Surface{WaveSurfaceOffset + Amplitude * std::sin(U * TextureWaveCount * TwoPi)};

				for (Int32 Y{}; Y < WaveTextureHeight; ++Y) {
					const float Depth{static_cast<float>(Y) + 0.5f - Surface};
					// 수면 바깥 텍셀에도 색을 채워 가장자리를 보간할 때 어두운 테두리가 생기지 않게 한다
					const FVector4 Color{Mix(RimColor, FillColor, Depth / SurfaceBandPixels)};
					const std::size_t Offset{(static_cast<std::size_t>(Y) * WaveTextureWidth + X) * 4u};
					Pixels[Offset] = ToByte(Color.x);
					Pixels[Offset + 1u] = ToByte(Color.y);
					Pixels[Offset + 2u] = ToByte(Color.z);
					Pixels[Offset + 3u] = ToByte(Depth + 0.5f);
				}
			}

			std::unique_ptr<Asset::UTexture2D> Texture{CoreUObject::NewObject<Asset::UTexture2D>()};

			if (Texture == nullptr || !Texture->Configure(WaveTextureWidth, WaveTextureHeight, Asset::ETextureFormat::RGBA8, Asset::ETextureUsage::ShaderResource) ||
				!Texture->SetPixels(WaveTextureWidth, WaveTextureHeight, Asset::ETextureFormat::RGBA8, std::move(Pixels))) {
				MACAW_LOG(LogLavaGaugeWidget, Warning, "[LavaGauge] Cannot create a wave texture");

				return nullptr;
			}

			return Texture;
		}

		// 화면 오른쪽 가운데를 기준으로 (CenterX, CenterY)에 중심을 둔 Width×Height 상자를 놓는다
		// CenterX는 화면 오른쪽 끝에서 왼쪽으로의 거리를 음수로 준다
		void PlaceFromRightCenter(Engine::UWidget& Widget, float CenterX, float CenterY, float Width, float Height) {
			Widget.SetAnchors({1.0f, 0.5f}, {1.0f, 0.5f});
			Widget.SetAlignment({0.5f, 0.5f});
			Widget.SetOffsets(CenterX, CenterY, Width, Height);
		}
	}

	ULavaGaugeWidget::ULavaGaugeWidget() = default;

	ULavaGaugeWidget::~ULavaGaugeWidget() = default;

	void ULavaGaugeWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}

		ApplyLayout();
	}

	void ULavaGaugeWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxStepSeconds) : 0.0f};

		mWaveSeconds += Step;
		mBlinkSeconds = std::fmod(mBlinkSeconds + Step, BlinkPeriodSeconds);

		ApplyLayout();
	}

	void ULavaGaugeWidget::SetHeights(float BottomZ, float TopZ, float GoalZ, float LavaZ) {
		if (!std::isfinite(BottomZ) || !std::isfinite(TopZ) || !std::isfinite(GoalZ) || !std::isfinite(LavaZ) || TopZ <= BottomZ) {
			return;
		}

		mBottomZ = BottomZ;
		mTopZ = TopZ;
		mGoalZ = GoalZ;
		mLavaZ = LavaZ;
	}

	void ULavaGaugeWidget::SetPlayerDeathZ(float Z) {
		if (!std::isfinite(Z)) {
			return;
		}

		mPlayerDeathZ = Z;
		mHasPlayer = true;
	}

	void ULavaGaugeWidget::ClearPlayer() {
		mHasPlayer = false;
	}

	void ULavaGaugeWidget::BuildWidgetTree() {
		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("LavaGaugeCanvas");
		Canvas->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Canvas->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		std::unique_ptr<Engine::UImage> Background{MakeImage("LavaGaugeBackground", BackgroundColor, 0)};
		mBackground = Background.get();
		mRootCanvas->AddChild(std::move(Background));

		std::unique_ptr<Engine::UImage> Body{MakeImage("LavaGaugeBody", MidLavaColor, 1)};
		Body->SetCornerRadius(BarCornerRadius);
		mBody = Body.get();
		mRootCanvas->AddChild(std::move(Body));

		mBackWaveTexture = MakeWaveTexture(BackWaveAmplitude, HotLavaColor, HotLavaColor);
		std::unique_ptr<Engine::UImage> BackWave{MakeImage("LavaGaugeBackWave", {1.0f, 1.0f, 1.0f, 1.0f}, 2)};
		BackWave->SetTexture(mBackWaveTexture.get());
		mBackWave = BackWave.get();
		mRootCanvas->AddChild(std::move(BackWave));

		mFrontWaveTexture = MakeWaveTexture(FrontWaveAmplitude, SurfaceColor, MidLavaColor);
		std::unique_ptr<Engine::UImage> FrontWave{MakeImage("LavaGaugeFrontWave", {1.0f, 1.0f, 1.0f, 1.0f}, 3)};
		FrontWave->SetTexture(mFrontWaveTexture.get());
		mFrontWave = FrontWave.get();
		mRootCanvas->AddChild(std::move(FrontWave));

		std::unique_ptr<Engine::UImage> GoalLine{MakeImage("LavaGaugeGoalLine", GoalColor, 4)};
		mGoalLine = GoalLine.get();
		mRootCanvas->AddChild(std::move(GoalLine));

		std::unique_ptr<Engine::UImage> GoalIcon{MakeIcon("LavaGaugeGoal", GoalIconPath, 4)};
		GoalIcon->SetColorAndOpacity(GoalColor);
		mGoalIcon = GoalIcon.get();
		mRootCanvas->AddChild(std::move(GoalIcon));

		std::unique_ptr<Engine::UImage> PlayerLine{MakeImage("LavaGaugePlayerLine", PlayerColor, 5)};
		PlayerLine->SetCornerRadius(PlayerLineThickness * 0.5f);
		mPlayerLine = PlayerLine.get();
		mRootCanvas->AddChild(std::move(PlayerLine));

		std::unique_ptr<Engine::UImage> PlayerIcon{MakeIcon("LavaGaugePlayer", PlayerIconPath, 5)};
		mPlayerIcon = PlayerIcon.get();
		mRootCanvas->AddChild(std::move(PlayerIcon));
	}

	std::unique_ptr<Engine::UImage> ULavaGaugeWidget::MakeImage(const char* Name, const FVector4& Color, Int32 ZOrder) const {
		std::unique_ptr<Engine::UImage> Image{CoreUObject::NewObject<Engine::UImage>()};
		Image->SetName(Name);
		Image->SetColorAndOpacity(Color);
		Image->SetZOrder(ZOrder);

		return Image;
	}

	std::unique_ptr<Engine::UImage> ULavaGaugeWidget::MakeIcon(const char* Name, const char* Path, Int32 ZOrder) const {
		std::unique_ptr<Engine::UImage> Icon{MakeImage(Name, {1.0f, 1.0f, 1.0f, 1.0f}, ZOrder)};

		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};
		Core::FString Error{};

		if (Assets == nullptr) {
			MACAW_LOG(LogLavaGaugeWidget, Warning, "[LavaGauge] No asset manager: icon '{}' will not be shown", Path);
		} else if (Asset::UTexture2D* Texture{Assets->LoadTexture(Core::FilePath::FromUtf8(Path), Error)}) {
			Icon->SetTexture(Texture);
		} else {
			MACAW_LOG(LogLavaGaugeWidget, Warning, "[LavaGauge] Cannot load icon '{}': {}", Path, Error);
		}

		return Icon;
	}

	void ULavaGaugeWidget::ApplyLayout() {
		if (mBackground == nullptr || mBody == nullptr || mBackWave == nullptr || mFrontWave == nullptr || mGoalLine == nullptr || mGoalIcon == nullptr || mPlayerLine == nullptr || mPlayerIcon == nullptr) {
			return;
		}

		const float Width{BarWidth};
		const float Height{BarHeight};
		const float CenterX{-(BarRightMargin + Width * 0.5f)};

		PlaceFromRightCenter(*mBackground, CenterX, 0.0f, Width + BorderThickness * 2.0f, Height + BorderThickness * 2.0f);
		mBackground->SetCornerRadius(BarCornerRadius + BorderThickness);
		ApplyLavaLayout(CenterX, Width, Height);
		// 도착지는 실제 높이에 바를 가로지르는 선을 긋고 오른쪽에 깃발을 둔다
		const float GoalRatio{std::clamp((mGoalZ - mBottomZ) / (mTopZ - mBottomZ), 0.0f, 1.0f)};
		const float GoalY{Height * (0.5f - GoalRatio)};
		const float BarOuterHalfWidth{Width * 0.5f + BorderThickness};
		PlaceFromRightCenter(*mGoalLine, CenterX + GoalIconGap * 0.5f, GoalY, BarOuterHalfWidth * 2.0f + GoalIconGap, GoalLineThickness);
		PlaceFromRightCenter(*mGoalIcon, CenterX + BarOuterHalfWidth + GoalIconGap + GoalIconSize * 0.5f, GoalY, GoalIconSize, GoalIconSize);

		const Engine::ESlateVisibility PlayerVisibility{mHasPlayer ? Engine::ESlateVisibility::HitTestInvisible : Engine::ESlateVisibility::Collapsed};
		mPlayerLine->SetVisibility(PlayerVisibility);
		mPlayerIcon->SetVisibility(PlayerVisibility);

		const float PlayerRatio{std::clamp((mPlayerDeathZ - mBottomZ) / (mTopZ - mBottomZ), 0.0f, 1.0f)};
		const float PlayerY{Height * (0.5f - PlayerRatio)};
		const float LineWidth{Width + (BorderThickness + PlayerLineOverhang) * 2.0f};
		PlaceFromRightCenter(*mPlayerLine, CenterX, PlayerY, LineWidth, PlayerLineThickness);
		PlaceFromRightCenter(*mPlayerIcon, CenterX - LineWidth * 0.5f - PlayerIconGap - PlayerIconSize * 0.5f, PlayerY, PlayerIconSize, PlayerIconSize);

		const bool Warning{mPlayerDeathZ - mLavaZ <= WarningDistance};
		const bool Red{Warning && mBlinkSeconds < BlinkPeriodSeconds * 0.5f};
		const FVector4& Color{Red ? WarningColor : PlayerColor};
		mPlayerLine->SetColorAndOpacity(Color);
		mPlayerIcon->SetColorAndOpacity(Color);
	}

	void ULavaGaugeWidget::ApplyLavaLayout(float CenterX, float Width, float Height) {
		const float Level{std::clamp((mLavaZ - mBottomZ) / (mTopZ - mBottomZ), 0.0f, 1.0f)};
		const float BarTop{-Height * 0.5f};
		const float BarBottom{Height * 0.5f};
		const float StripTop{BarBottom - Height * Level - WaveSurfaceOffset};

		const float BodyTop{std::max(StripTop + WaveBodyOffset, BarTop)};
		const bool HasBody{Level > 0.0f && BodyTop < BarBottom};
		mBody->SetVisibility(HasBody ? Engine::ESlateVisibility::HitTestInvisible : Engine::ESlateVisibility::Collapsed);

		if (HasBody) {
			const float BodyLength{BarBottom - BodyTop};
			// 물결 띠는 몸통 위쪽을 MidLavaColor로 덮으므로, 띠가 끝나는 곳까지는 몸통도 같은 색이어야 경계가 보이지 않는다
			const float HoldRatio{std::clamp((StripTop + WaveStripHeight - BodyTop) / BodyLength, 0.0f, 0.999f)};
			mBody->SetGradient(Engine::EWidgetGradientType::Linear, Mix(MidLavaColor, DeepLavaColor, BodyLength / FullGradientLength), HoldRatio);
			PlaceFromRightCenter(*mBody, CenterX, (BodyTop + BarBottom) * 0.5f, Width, BodyLength);
		}

		// 물결 띠는 바 밖으로 나가는 부분을 UV와 함께 잘라낸다
		const float VisibleTop{std::max(StripTop, BarTop)};
		const float VisibleBottom{std::min(StripTop + WaveStripHeight, BarBottom)};
		const bool HasWave{Level > 0.0f && VisibleTop < VisibleBottom};
		const float TopV{(VisibleTop - StripTop) / WaveStripHeight};
		const float BottomV{(VisibleBottom - StripTop) / WaveStripHeight};

		const auto ApplyWave{[&](Engine::UImage& Wave, const Asset::UTexture2D* Texture, float WaveLength, float Speed) {
			const bool Visible{HasWave && Texture != nullptr};
			Wave.SetVisibility(Visible ? Engine::ESlateVisibility::HitTestInvisible : Engine::ESlateVisibility::Collapsed);

			if (!Visible) {
				return;
			}

			// 파장 하나만큼 옮기면 같은 모양이므로 시간에 따른 위상을 한 파장 안에서 반복한다
			float Cycle{std::fmod(mWaveSeconds * Speed / TwoPi, 1.0f)};

			if (Cycle < 0.0f) {
				Cycle += 1.0f;
			}

			const float LeftU{Cycle / TextureWaveCount};
			const float Window{std::min(Width / WaveLength, MaxVisibleWaveCount) / TextureWaveCount};
			Wave.SetUVRect({LeftU, TopV, LeftU + Window, BottomV});
			PlaceFromRightCenter(Wave, CenterX, (VisibleTop + VisibleBottom) * 0.5f, Width, VisibleBottom - VisibleTop);
		}};

		ApplyWave(*mBackWave, mBackWaveTexture.get(), BackWaveLength, BackWaveSpeed);
		ApplyWave(*mFrontWave, mFrontWaveTexture.get(), FrontWaveLength, FrontWaveSpeed);
	}
}
