#include "Engine/Week15/UBurnSoundSubsystem.h"

#include "Core/Math/FVector4.h"
#include "Engine/APlayerCameraManager.h"
#include "Engine/APlayerController.h"
#include "Engine/Audio/UAudioSubsystem.h"
#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Engine/FMinimalViewInfo.h"
#include "Engine/FSceneView.h"
#include "Engine/UGameInstance.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>

namespace Engine {

	namespace {
		// 용암에 빠질 때 재생할 소리
		const Core::FString BurnSoundPath{"Audio/Week15/Lava/hurt_fire.wav"};
		// 겹 하나의 기본 볼륨(0~1). 한 번에 여러 겹이면 겹 수의 제곱근으로 나눠 합이 너무 커지지 않게 한다
		constexpr float BaseVolume{0.25f};
		// 한 번에 겹칠 수 있는 최대 겹 수
		constexpr Uint32 MaxLayers{4};
		// 겹마다 어긋나는 시작 시간의 최댓값(초)
		constexpr float StaggerSeconds{0.08f};
		// 겹마다 달라지는 음높이 폭(±). 0.15면 0.85~1.15배
		constexpr float PitchRange{0.15f};
		// 대기열에 쌓아 둘 수 있는 겹의 최대 개수. 연속으로 빠져도 이보다 많이 밀리지 않는다
		constexpr size_t MaxPendingLayers{8};
		// 가장 작은 겹의 볼륨 비율(가장 큰 겹 대비)
		constexpr float MinLayerVolumeRatio{0.6f};
		// 이보다 작게 들리는 겹은 재생하지 않는다
		constexpr float MinAudibleVolume{0.005f};
		// 화면 맨 끝에서 빠졌을 때의 좌우 쏠림(0~1). 1이면 한쪽 스피커로만 들린다
		constexpr float MaxPan{0.8f};
		// 화면 좌우 위치를 계산할 때 쓰는 가상 화면 크기. 가로세로 비율만 쓰인다
		const FVector2 PanViewportSize{1920.0f, 1080.0f};
		// 이 거리(월드 단위, 수평)부터 소리가 작아지기 시작한다. 이 안쪽에서는 최대 볼륨이다
		constexpr float NearDistance{5.0f};
		// 이 거리(월드 단위, 수평) 밖에서는 소리가 나지 않는다
		constexpr float MaxDistance{100.0f};
	}

	UBurnSoundSubsystem::UBurnSoundSubsystem() = default;

	UBurnSoundSubsystem::~UBurnSoundSubsystem() = default;

	void UBurnSoundSubsystem::Tick(float DeltaTime) {
		Engine::UWorldSubsystem::Tick(DeltaTime);

		const Engine::UWorld* World{GetWorld()};
		const Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};

		if (World == nullptr || Crowd == nullptr || World->GetPlayState() != Engine::EWorldPlayState::Playing) {
			return;
		}

		const Uint32 Serial{Crowd->GetBurnEventSerial()};

		// 군중이 새로 만들어져 번호가 줄었으면 다시 맞춘다
		if (!mSynced || Serial < mSeenBurnSerial) {
			mSeenBurnSerial = Serial;
			mSynced = true;
			mPending.clear();
		}

		if (Serial != mSeenBurnSerial) {
			mSeenBurnSerial = Serial;
			QueueLayers(*Crowd);
		}

		PlayDueLayers(DeltaTime);
	}

	void UBurnSoundSubsystem::QueueLayers(const Engine::UCrowdSubsystem& Crowd) {
		const Engine::UWorld* World{GetWorld()};
		const Engine::APlayerController* Controller{World != nullptr ? World->GetFirstPlayerController() : nullptr};
		const Engine::APlayerCameraManager* CameraManager{Controller != nullptr ? Controller->GetPlayerCameraManager() : nullptr};

		if (CameraManager == nullptr) {
			return;
		}

		const auto& Locations{Crowd.GetRecentBurnLocations()};
		const Uint32 Burned{static_cast<Uint32>(Locations.size())};

		if (Burned == 0) {
			return;
		}

		const FVector CameraLocation{CameraManager->GetCameraLocation()};
		Engine::FSceneView View{};
		const bool HasView{CameraManager->GetCameraCacheView().CalcSceneView(PanViewportSize, View)};

		const Uint32 Layers{std::min(Burned, MaxLayers)};
		const float LayerScale{1.0f / std::sqrt(static_cast<float>(Layers))};
		const float Near{NearDistance};
		const float Far{MaxDistance};

		for (Uint32 Index{}; Index < Layers && mPending.size() < MaxPendingLayers; ++Index) {
			// 빠진 사람이 겹보다 많으면 고르게 건너뛰며 고른다
			const FVector& Location{Locations[static_cast<size_t>(Index) * Burned / Layers]};

			// 수평 거리로 볼륨을 줄인다. 가까우면 1, 멀수록 제곱 곡선으로 줄어 Far에서 0이 된다
			const float DistanceX{Location.x - CameraLocation.x};
			const float DistanceY{Location.y - CameraLocation.y};
			const float Distance{std::sqrt(DistanceX * DistanceX + DistanceY * DistanceY)};
			const float Fade{std::clamp((Far - Distance) / (Far - Near), 0.0f, 1.0f)};
			const float Gain{Fade * Fade};

			FPendingLayer Layer{};

			Layer.mVolume = BaseVolume * LayerScale * RandomRange(MinLayerVolumeRatio, 1.0f) * Gain;

			if (Layer.mVolume < MinAudibleVolume) {
				continue;
			}

			// 화면 좌우 위치(-1~1)를 좌우 쏠림으로 쓴다. 카메라 뒤쪽이라도 x의 부호가 좌우를 가리킨다
			if (HasView) {
				const FVector4 Clip{FVector4{Location, 1.0f} * View.mViewProjection};
				const float Width{std::max(std::abs(Clip.w), 0.0001f)};
				Layer.mPan = std::clamp(Clip.x / Width, -1.0f, 1.0f) * MaxPan;
			}

			// 첫 겹은 바로, 나머지는 조금씩 어긋나게 시작한다
			Layer.mDelay = mPending.empty() ? 0.0f : RandomRange(0.0f, StaggerSeconds);
			Layer.mPitch = 1.0f + RandomRange(-PitchRange, PitchRange);

			mPending.push_back(Layer);
		}
	}

	void UBurnSoundSubsystem::PlayDueLayers(float DeltaTime) {
		if (mPending.empty()) {
			return;
		}

		const Engine::UWorld* World{GetWorld()};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		Engine::UAudioSubsystem* Audio{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UAudioSubsystem>() : nullptr};

		std::erase_if(mPending, [&](FPendingLayer& Layer) {
			Layer.mDelay -= DeltaTime;

			if (Layer.mDelay > 0.0f) {
				return false;
			}

			if (Audio != nullptr) {
				Audio->PlaySound2D(BurnSoundPath, Layer.mVolume, Layer.mPitch, Layer.mPan);
			}

			return true;
		});
	}

	float UBurnSoundSubsystem::RandomRange(float Minimum, float Maximum) {
		if (Maximum <= Minimum) {
			return Minimum;
		}

		return std::uniform_real_distribution<float>{Minimum, Maximum}(mRandom);
	}

}
