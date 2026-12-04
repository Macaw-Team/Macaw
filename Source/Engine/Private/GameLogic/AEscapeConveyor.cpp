#include "Engine/GameLogic/AEscapeConveyor.h"
#include "Core/Math/FMatrix.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FTransform.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/Component/UStaticMeshComponent.h"
#include "Engine/EPrimitiveType.h"

#include <cmath>
#include <utility>

namespace Engine {

	AEscapeConveyor::AEscapeConveyor() = default;

	AEscapeConveyor::~AEscapeConveyor() = default;

	bool AEscapeConveyor::InitializeDefaultComponents() {
		if (!GetComponents().empty()) {
			return false;
		}

		// 한 칸(4 m) 크기의 얇은 판. 지형 위에 살짝 띄워 흐르는 무늬만 보여 줌
		std::unique_ptr<Engine::UStaticMeshComponent> Surface{CoreUObject::NewObject<Engine::UStaticMeshComponent>()};
		Surface->SetName("Surface");
		Surface->SetPrimitiveType(Engine::EPrimitiveType::Cube);
		Surface->SetCollisionEnabled(false);

		FTransform Transform{Surface->GetTransform()};
		Transform.mScale = FVector{4.0f, 4.0f, 0.04f};
		Surface->SetTransform(Transform);

		return AddComponent(std::move(Surface));
	}

	FVector AEscapeConveyor::GetFlowVelocity() const {
		if (!mEnabled) {
			return {};
		}

		FVector Forward{GetActorTransform().mRotation.RotateVector(FVector{1.0f, 0.0f, 0.0f})};
		Forward.z = 0.0f;
		const float Length{Forward.Length()};

		return Length > 0.0001f ? Forward * (mFlowSpeed / Length) : FVector{};
	}

	bool AEscapeConveyor::ContainsPoint(const FVector& Location) const {
		const Engine::UStaticMeshComponent* Surface{GetSurface()};

		if (Surface == nullptr) {
			return false;
		}

		// 판의 월드 행렬로 단위 정육면체 공간에 옮겨 XY 가 ±0.5 안인지 확인
		FMatrix Inverse{};

		if (!Surface->GetWorldMatrix().TryInverse(Inverse)) {
			return false;
		}

		const FVector Local{Inverse.TransformPosition(FVector{Location.x, Location.y, Surface->GetTransform().mLocation.z})};

		return std::fabs(Local.x) <= 0.5f && std::fabs(Local.y) <= 0.5f;
	}

	float AEscapeConveyor::GetFlowSpeed() const {
		return mFlowSpeed;
	}

	bool AEscapeConveyor::SetFlowSpeed(float Speed) {
		if (!std::isfinite(Speed)) {
			return false;
		}

		mFlowSpeed = Speed;

		return true;
	}

	bool AEscapeConveyor::IsConveyorEnabled() const {
		return mEnabled;
	}

	bool AEscapeConveyor::SetConveyorEnabled(bool Enabled) {
		mEnabled = Enabled;

		return true;
	}

	Engine::UStaticMeshComponent* AEscapeConveyor::GetSurface() const {
		for (const auto& Component : GetComponents()) {
			if (Engine::UStaticMeshComponent* Mesh{CoreUObject::Cast<Engine::UStaticMeshComponent>(Component.get())}) {
				return Mesh;
			}
		}

		return nullptr;
	}

}
