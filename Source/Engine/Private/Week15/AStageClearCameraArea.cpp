#include "Engine/Week15/AStageClearCameraArea.h"

#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/Component/UBoxComponent.h"
#include "Engine/ULevel.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Engine {
	namespace {
		constexpr float RadiansPerDegree{3.14159265358979f / 180.0f};
		// 상자가 안쪽 여백보다 작아도 카메라가 가운데에 붙지 않도록 하는 최소 공전 반지름(m)
		constexpr float MinimumOrbitRadius{0.5f};
	}

	AStageClearCameraArea::AStageClearCameraArea() = default;

	AStageClearCameraArea::~AStageClearCameraArea() = default;

	bool AStageClearCameraArea::InitializeDefaultComponents() {
		if (!GetComponents().empty()) {
			return false;
		}

		std::unique_ptr<Engine::UBoxComponent> Box{CoreUObject::NewObject<Engine::UBoxComponent>()};
		Box->SetName("CameraAreaBox");
		Box->SetBoxExtent({10.0f, 10.0f, 5.0f});
		// 영역 표시용이므로 플레이어와 카메라 검사에 걸리지 않게 한다
		Box->SetCollisionPreset(PhysicsRuntime::ECollisionPreset::NoCollision);
		Box->SetGenerateOverlapEvents(false);
		Box->SetHiddenInGame(true);
		Box->SetDrawOnlyIfSelected(false);
		Box->SetShapeColor({0.3f, 0.7f, 1.0f, 1.0f});

		return AddComponent(std::move(Box));
	}

	Engine::AStageClearCameraArea* AStageClearCameraArea::FindInWorld(const Engine::UWorld* World) {
		if (World == nullptr) {
			return nullptr;
		}

		for (const Engine::ULevel* Level : World->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				if (Actor == nullptr || Actor->IsPendingDestroy()) {
					continue;
				}

				if (auto* Area{CoreUObject::Cast<Engine::AStageClearCameraArea>(Actor.get())}) {
					return Area;
				}
			}
		}

		return nullptr;
	}

	Engine::UBoxComponent* AStageClearCameraArea::GetAreaBox() const {
		for (const auto& Component : GetComponents()) {
			if (auto* Box{CoreUObject::Cast<Engine::UBoxComponent>(Component.get())}) {
				return Box;
			}
		}

		return nullptr;
	}

	bool AStageClearCameraArea::GetCameraPose(float YawDegrees, FVector& OutLocation, FRotator& OutRotation) const {
		const Engine::UBoxComponent* Box{GetAreaBox()};

		if (Box == nullptr) {
			return false;
		}

		const FTransform Transform{Box->GetTransform()};
		const FVector Center{Transform.mLocation};
		const FVector Extent{Box->GetScaledBoxExtent()};
		const float HalfX{std::max(std::abs(Extent.x) - mInset, MinimumOrbitRadius)};
		const float HalfY{std::max(std::abs(Extent.y) - mInset, MinimumOrbitRadius)};
		// 어느 방위에서도 상자를 벗어나지 않도록 짧은 쪽에 맞춘 원을 돈다
		const float Radius{std::min(HalfX, HalfY)};
		const float Yaw{YawDegrees * RadiansPerDegree};
		const float CameraHeight{Center.z + std::max(std::abs(Extent.z) - mInset, 0.0f)};
		const float LookHeight{Center.z - std::abs(Extent.z) + mLookAtHeight};

		OutLocation = {Center.x + Radius * std::cos(Yaw), Center.y + Radius * std::sin(Yaw), CameraHeight};
		OutRotation = FRotator{-std::atan2(CameraHeight - LookHeight, Radius) / RadiansPerDegree, YawDegrees + 180.0f, 0.0f};

		return true;
	}
}
