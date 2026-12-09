#include "Engine/GameLogic/AEscapeConveyor.h"
#include "Core/Math/FMatrix.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FTransform.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/Component/UMeshComponent.h"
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
		// 맵에 배치해 둔 컨베이어와 같게: 화살표 무늬 머티리얼, 두께 0.04 m, 넓이는 칸보다 0.06 m 작게(이웃 칸 판과 겹쳐 깜빡이지 않게)
		std::unique_ptr<Engine::UStaticMeshComponent> Surface{CoreUObject::NewObject<Engine::UStaticMeshComponent>()};
		Surface->SetName("Surface");
		Surface->SetPrimitiveType(Engine::EPrimitiveType::Cube);
		Surface->SetCollisionEnabled(false);
		Surface->SetMaterialPath("Materials/Material_1.masset");

		FTransform Transform{Surface->GetTransform()};
		Transform.mScale = FVector{3.94f, 3.94f, 0.04f};
		Surface->SetTransform(Transform);

		return AddComponent(std::move(Surface));
	}

	void AEscapeConveyor::BeginPlay() {
		Engine::AActor::BeginPlay();

		ApplySurfaceUV();
	}

	void AEscapeConveyor::Tick(float DeltaTime) {
		Engine::AActor::Tick(DeltaTime);

		if (!mEnabled || mScrollSpeed == 0.0f || !std::isfinite(DeltaTime) || DeltaTime <= 0.0f) {
			return;
		}

		// UV = 기본 UV * 배율 + 오프셋 이므로, 무늬를 +U(앞)로 보내려면 오프셋을 줄임. 무늬 한 장 길이로 나눠 UV 단위로 바꿈
		mScrollOffset -= mScrollSpeed * DeltaTime / mPatternSize;
		mScrollOffset -= std::floor(mScrollOffset);

		ApplySurfaceUV();
	}

	void AEscapeConveyor::OnActorTransformChanged(const FTransform& PreviousTransform) {
		(void)PreviousTransform;

		ApplySurfaceUV();
	}

	void AEscapeConveyor::OnWorldChanged(Engine::UWorld* PreviousWorld) {
		(void)PreviousWorld;

		ApplySurfaceUV();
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

	float AEscapeConveyor::GetPatternSize() const {
		return mPatternSize;
	}

	bool AEscapeConveyor::SetPatternSize(float Size) {
		if (!std::isfinite(Size) || Size <= 0.01f) {
			return false;
		}

		mPatternSize = Size;
		ApplySurfaceUV();

		return true;
	}

	float AEscapeConveyor::GetScrollSpeed() const {
		return mScrollSpeed;
	}

	bool AEscapeConveyor::SetScrollSpeed(float Speed) {
		if (!std::isfinite(Speed)) {
			return false;
		}

		mScrollSpeed = Speed;

		return true;
	}

	void AEscapeConveyor::ApplySurfaceUV() {
		Engine::UStaticMeshComponent* Surface{GetSurface()};

		if (Surface == nullptr) {
			return;
		}

		// 큐브 윗면의 UV 는 U = 로컬 +X(흐름 방향), V = 로컬 +Y 이고 판 크기와 상관없이 0~1 이므로 판의 월드 크기로 나눠 맞춤
		const FVector& Scale{Surface->GetTransform().mScale};
		const FVector2 UVScale{std::fabs(Scale.x) / mPatternSize, std::fabs(Scale.y) / mPatternSize};

		Surface->SetUVTransform(UVScale, FVector2{mScrollOffset, 0.0f}, this);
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
