#include "Engine/Week15/FStageOrbitCamera.h"

#include "Core/Log/Log.h"
#include "Core/Math/FBox.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "Core/Math/FTransform.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/ACameraActor.h"
#include "Engine/APlayerCameraManager.h"
#include "Engine/Component/UCameraComponent.h"
#include "Engine/Component/UStaticMeshComponent.h"
#include "Engine/ULevel.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/AStageClearCameraArea.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Engine {

	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogStageOrbit, Log, All);

		// 공전 속도(도/초). 스테이지 클리어 연출과 같다
		constexpr float OrbitDegreesPerSecond{30.0f};
		// 수평면에서 내려다보는 각도(도)
		constexpr float ElevationDegrees{35.0f};
		// 맵 바운딩 구가 화면에 딱 맞는 거리에 곱하는 배율
		constexpr float DistanceScale{0.5f};

		constexpr float RadiansPerDegree{3.14159265358979f / 180.0f};
		// 플레이어 카메라를 얻지 못했을 때 쓰는 수직 시야각(도)
		constexpr float FallbackFieldOfViewDegrees{60.0f};
		// 너무 작은 맵에서도 카메라가 중심에 붙지 않도록 하는 최소 반지름
		constexpr float MinimumRadius{1.0f};
	}

	FStageOrbitCamera::FStageOrbitCamera() = default;

	FStageOrbitCamera::~FStageOrbitCamera() = default;

	bool FStageOrbitCamera::Begin(Engine::UWorld& World, const Engine::APlayerCameraManager& CameraManager, float StartYawDegrees) {
		float Radius{};
		Engine::AStageClearCameraArea* Area{Engine::AStageClearCameraArea::FindInWorld(&World)};
		mArea = CoreUObject::MakeObjectRef(Area);

		// 영역을 지정한 맵은 그 안에서 돌므로 맵 전체 크기를 구하지 않는다
		if (Area == nullptr && !ComputeMapBounds(World, mCenter, Radius)) {
			MACAW_LOG(LogStageOrbit, Warning, "[StageOrbit] No visible static mesh found; cannot frame the map");
			return false;
		}

		Engine::ACameraActor* Camera{CoreUObject::Cast<Engine::ACameraActor>(World.SpawnActor(Engine::ACameraActor::StaticClass()))};
		Engine::UCameraComponent* CameraComponent{Camera != nullptr ? Camera->GetCameraComponent() : nullptr};

		if (CameraComponent == nullptr) {
			MACAW_LOG(LogStageOrbit, Warning, "[StageOrbit] Could not spawn the orbit camera");
			return false;
		}

		mCamera = CoreUObject::MakeObjectRef(Camera);

		// 블렌드 중 시야각이 바뀌지 않도록 플레이어 카메라의 시야각을 그대로 쓴다
		float FieldOfViewDegrees{FallbackFieldOfViewDegrees};

		if (CameraManager.HasCameraCache()) {
			FieldOfViewDegrees = Core::Math::ToDegrees(CameraManager.GetFieldOfView());
			CameraComponent->SetFieldOfView(CameraManager.GetFieldOfView());
		}

		// 바운딩 구가 수직 시야각 안에 들어오는 거리. 가로 시야각은 보통 더 넓으므로 세로 기준으로 맞춘다
		const float HalfFieldOfView{std::clamp(FieldOfViewDegrees, 1.0f, 179.0f) * 0.5f * RadiansPerDegree};
		mFitDistance = std::max(Radius, MinimumRadius) / std::sin(HalfFieldOfView);

		mYawDegrees = std::fmod(StartYawDegrees, 360.0f);
		UpdateCamera();

		return true;
	}

	void FStageOrbitCamera::Advance(float Seconds) {
		mYawDegrees = std::fmod(mYawDegrees + OrbitDegreesPerSecond * Seconds, 360.0f);
		UpdateCamera();
	}

	void FStageOrbitCamera::Destroy() {
		if (Engine::ACameraActor* Camera{mCamera.Get()}) {
			Camera->Destroy();
		}

		Forget();
	}

	void FStageOrbitCamera::Forget() {
		mCamera = {};
		mArea = {};
	}

	Engine::ACameraActor* FStageOrbitCamera::GetCamera() const {
		return mCamera.Get();
	}

	bool FStageOrbitCamera::ComputeMapBounds(const Engine::UWorld& World, FVector& OutCenter, float& OutRadius) {
		constexpr float Infinity{std::numeric_limits<float>::infinity()};
		FVector Minimum{Infinity, Infinity, Infinity};
		FVector Maximum{-Infinity, -Infinity, -Infinity};
		bool Found{};

		for (const Engine::ULevel* Level : World.GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				if (Actor == nullptr || Actor->IsPendingDestroy()) {
					continue;
				}

				for (const auto& Component : Actor->GetComponents()) {
					const Engine::UStaticMeshComponent* Mesh{CoreUObject::Cast<Engine::UStaticMeshComponent>(Component.get())};

					if (Mesh == nullptr || Mesh->IsHiddenInGame()) {
						continue;
					}

					const FBox Bounds{Mesh->GetWorldBounds()};

					if (!std::isfinite(Bounds.mMinimum.x) || !std::isfinite(Bounds.mMinimum.y) || !std::isfinite(Bounds.mMinimum.z) ||
						!std::isfinite(Bounds.mMaximum.x) || !std::isfinite(Bounds.mMaximum.y) || !std::isfinite(Bounds.mMaximum.z)) {
						continue;
					}

					Minimum = {std::min(Minimum.x, Bounds.mMinimum.x), std::min(Minimum.y, Bounds.mMinimum.y), std::min(Minimum.z, Bounds.mMinimum.z)};
					Maximum = {std::max(Maximum.x, Bounds.mMaximum.x), std::max(Maximum.y, Bounds.mMaximum.y), std::max(Maximum.z, Bounds.mMaximum.z)};
					Found = true;
				}
			}
		}

		if (!Found) {
			return false;
		}

		OutCenter = {(Minimum.x + Maximum.x) * 0.5f, (Minimum.y + Maximum.y) * 0.5f, (Minimum.z + Maximum.z) * 0.5f};

		const float HalfX{(Maximum.x - Minimum.x) * 0.5f};
		const float HalfY{(Maximum.y - Minimum.y) * 0.5f};
		const float HalfZ{(Maximum.z - Minimum.z) * 0.5f};
		OutRadius = std::sqrt(HalfX * HalfX + HalfY * HalfY + HalfZ * HalfZ);

		return true;
	}

	void FStageOrbitCamera::UpdateCamera() {
		Engine::ACameraActor* Camera{mCamera.Get()};

		if (Camera == nullptr || Camera->IsPendingDestroy()) {
			return;
		}

		if (const Engine::AStageClearCameraArea* Area{mArea.Get()}) {
			FVector Location{};
			FRotator Rotation{};

			if (Area->GetCameraPose(mYawDegrees, Location, Rotation)) {
				FTransform AreaPose{};
				AreaPose.mLocation = Location;
				AreaPose.mRotation = Rotation.Quaternion();
				Camera->SetActorTransform(AreaPose);
			}

			return;
		}

		const float Distance{mFitDistance * DistanceScale};
		const float Elevation{ElevationDegrees * RadiansPerDegree};
		const float Yaw{mYawDegrees * RadiansPerDegree};

		// 중심에서 공전 방위각 방향으로 물러나 Elevation만큼 올라간 위치
		const FVector Offset{
			Distance * std::cos(Elevation) * std::cos(Yaw),
			Distance * std::cos(Elevation) * std::sin(Yaw),
			Distance * std::sin(Elevation)
		};

		FTransform Transform{};
		Transform.mLocation = {mCenter.x + Offset.x, mCenter.y + Offset.y, mCenter.z + Offset.z};
		// 전방이 +X인 회전에서 중심을 향하도록 방위는 반대쪽, 피치는 아래로 둔다
		Transform.mRotation = FRotator{-ElevationDegrees, mYawDegrees + 180.0f, 0.0f}.Quaternion();

		Camera->SetActorTransform(Transform);
	}

}
