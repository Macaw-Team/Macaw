#include "Engine/Subsystem/UScreenTransitionSubsystem.h"

#include "Core/Log/Log.h"
#include "Engine/UGameInstance.h"
#include "Engine/UI/FWidgetDrawList.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>

namespace Engine {

	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogScreenTransition, Log, All);

		// 화면을 다 덮는 데 걸리는 시간(초)
		constexpr float CoverDuration{0.3f};
		// 화면을 다 드러내는 데 걸리는 시간(초)
		constexpr float RevealDuration{0.3f};
		// 그래디언트 가장자리 폭(화면 너비 비율)
		constexpr float EdgeWidthRatio{0.25f};

		// 로딩창(10000)보다 위에 그린다
		constexpr Int32 TransitionTopZOrder{20000};
		// 그래디언트를 이루는 띠 하나의 목표 폭(px)
		constexpr float EdgeStripWidth{4.0f};
		constexpr Int32 MaxEdgeStrips{256};
		// 로딩으로 길어진 프레임 하나가 연출을 건너뛰지 않도록 한 틱에 반영할 최대 시간(초)
		constexpr float MaxStepSeconds{1.0f / 30.0f};
		// 전환 요청 뒤 이 틱 수 안에 새 월드가 오지 않으면 전환이 실패한 것으로 보고 화면을 되돌린다
		constexpr Uint32 MaxWaitTicks{10u};
		const FVector4 WipeColor{0.0f, 0.0f, 0.0f, 1.0f};

		// [Left, Right) 가로 구간을 화면 높이 전체로 채우되 화면 밖 부분은 잘라낸다
		void AddClippedRect(Engine::FWidgetDrawList& OutDrawList, float Left, float Right, float Alpha, const FVector2& ViewportSize) {
			const float ClippedLeft{std::max(Left, 0.0f)};
			const float ClippedRight{std::min(Right, ViewportSize.x)};

			if (ClippedRight <= ClippedLeft) {
				return;
			}

			FVector4 Color{WipeColor};
			Color.w = Alpha;
			OutDrawList.AddSolidRect({ClippedLeft, 0.0f, ClippedRight - ClippedLeft, ViewportSize.y}, Color, TransitionTopZOrder);
		}

		// [Left, Right) 구간에 왼쪽 불투명도 LeftAlpha에서 오른쪽 RightAlpha로 변하는 그래디언트를 띠로 나눠 그린다
		void AddGradient(Engine::FWidgetDrawList& OutDrawList, float Left, float Right, float LeftAlpha, float RightAlpha, const FVector2& ViewportSize) {
			const float Width{Right - Left};

			if (Width <= 0.0f) {
				return;
			}

			const Int32 StripCount{std::clamp(static_cast<Int32>(std::ceil(Width / EdgeStripWidth)), 1, MaxEdgeStrips)};
			const float StripWidth{Width / static_cast<float>(StripCount)};

			for (Int32 Index{}; Index < StripCount; ++Index) {
				// 띠 중심 위치의 불투명도를 띠 전체에 사용
				const float T{(static_cast<float>(Index) + 0.5f) / static_cast<float>(StripCount)};
				const float StripLeft{Left + StripWidth * static_cast<float>(Index)};
				AddClippedRect(OutDrawList, StripLeft, StripLeft + StripWidth, LeftAlpha + (RightAlpha - LeftAlpha) * T, ViewportSize);
			}
		}
	}

	UScreenTransitionSubsystem::UScreenTransitionSubsystem() = default;

	UScreenTransitionSubsystem::~UScreenTransitionSubsystem() = default;

	void UScreenTransitionSubsystem::Deinitialize() {
		BeginPhase(EPhase::Idle);
		mPendingRequest = {};

		Engine::UGameInstanceSubsystem::Deinitialize();
	}

	void UScreenTransitionSubsystem::Tick(float DeltaTime) {
		Engine::UGameInstanceSubsystem::Tick(DeltaTime);

		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxStepSeconds) : 0.0f};

		switch (mPhase) {
			case EPhase::Idle:
				break;

			case EPhase::Covering:
				mProgress = std::min(mProgress + Step / CoverDuration, 1.0f);

				if (mProgress >= 1.0f) {
					RequestPendingTransition();
				}
				break;

			case EPhase::WaitingForWorld:
				if (++mWaitTicks > MaxWaitTicks) {
					MACAW_LOG(LogScreenTransition, Warning, "[ScreenTransition] No new world after requesting '{}'; revealing the current one", mPendingRequest.mTargetScenePath);
					BeginPhase(EPhase::Revealing);
				}
				break;

			case EPhase::Revealing:
				mProgress = std::min(mProgress + Step / RevealDuration, 1.0f);

				if (mProgress >= 1.0f) {
					BeginPhase(EPhase::Idle);
				}
				break;
		}
	}

	void UScreenTransitionSubsystem::OnWorldChanged(Engine::UWorld* PreviousWorld, Engine::UWorld* NextWorld) {
		Engine::UGameInstanceSubsystem::OnWorldChanged(PreviousWorld, NextWorld);

		if (mPhase == EPhase::WaitingForWorld && NextWorld != nullptr) {
			BeginPhase(EPhase::Revealing);
		}
	}

	bool UScreenTransitionSubsystem::StartWipeTransition(const Engine::FLevelTransitionRequest& Request) {
		const Engine::UGameInstance* GameInstance{GetGameInstance()};

		if (IsTransitioning() || GameInstance == nullptr || GameInstance->GetWorld() == nullptr) {
			return false;
		}

		mPendingRequest = Request;
		BeginPhase(EPhase::Covering);

		return true;
	}

	bool UScreenTransitionSubsystem::IsTransitioning() const {
		return mPhase != EPhase::Idle;
	}

	void UScreenTransitionSubsystem::CollectTransitionDrawCommands(Engine::FWidgetDrawList& OutDrawList, const FVector2& ViewportSize) const {
		if (mPhase == EPhase::Idle || ViewportSize.x <= 0.0f || ViewportSize.y <= 0.0f) {
			return;
		}

		const float Width{ViewportSize.x};
		const float EdgeWidth{Width * EdgeWidthRatio};
		// 가장자리 그래디언트까지 화면 밖으로 빠져야 완전히 덮이거나 드러난다
		const float Travel{Width + EdgeWidth};

		switch (mPhase) {
			case EPhase::Idle:
				break;

			case EPhase::Covering: {
				// 앞쪽 가장자리가 왼쪽에서 오른쪽으로 이동하며 뒤쪽은 불투명
				const float Lead{Travel * mProgress};
				AddClippedRect(OutDrawList, 0.0f, Lead - EdgeWidth, 1.0f, ViewportSize);
				AddGradient(OutDrawList, Lead - EdgeWidth, Lead, 1.0f, 0.0f, ViewportSize);
				break;
			}

			case EPhase::WaitingForWorld:
				AddClippedRect(OutDrawList, 0.0f, Width, 1.0f, ViewportSize);
				break;

			case EPhase::Revealing: {
				// 뒤쪽 가장자리가 왼쪽에서 오른쪽으로 이동하며 앞쪽은 불투명
				const float Trail{Travel * mProgress};
				AddGradient(OutDrawList, Trail - EdgeWidth, Trail, 0.0f, 1.0f, ViewportSize);
				AddClippedRect(OutDrawList, Trail, Width, 1.0f, ViewportSize);
				break;
			}
		}
	}

	void UScreenTransitionSubsystem::BeginPhase(EPhase Phase) {
		mPhase = Phase;
		mProgress = 0.0f;
		mWaitTicks = 0u;
	}

	void UScreenTransitionSubsystem::RequestPendingTransition() {
		const Engine::UGameInstance* GameInstance{GetGameInstance()};
		Engine::UWorld* World{GameInstance != nullptr ? GameInstance->GetWorld() : nullptr};

		if (World == nullptr || !World->RequestLevelTransitionWithConfig(mPendingRequest)) {
			MACAW_LOG(LogScreenTransition, Warning, "[ScreenTransition] Level transition to '{}' was rejected", mPendingRequest.mTargetScenePath);
			BeginPhase(EPhase::Revealing);
			return;
		}

		BeginPhase(EPhase::WaitingForWorld);
	}

}
