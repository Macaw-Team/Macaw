#pragma once

#include "Core/Math/FTransform.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/AActor.h"
#include "Engine/Component/UPrimitiveComponent.h"
#include "AEscapeCheckpoint.generated.h"

namespace Engine {

	class UBoxComponent;
	class UArrowComponent;

	// 플레이어가 지나가면 활성화되어, 맵 밖으로 떨어졌을 때 부활할 위치와 방향이 되는 트리거 액터
	UCLASS()
	class AEscapeCheckpoint : public Engine::AActor {
		GENERATED_BODY()

	public:
		AEscapeCheckpoint();
		~AEscapeCheckpoint() override;

	public:
		bool InitializeDefaultComponents() override;
		void BeginPlay() override;
		void EndPlay() override;

		// 부활 위치: 액터 위치에 높이 보정을 더하고 액터의 방향을 그대로 사용
		FTransform GetRespawnTransform() const;

		Int32 GetOrder() const;
		bool SetOrder(Int32 Order);

		float GetSpawnZOffset() const;
		bool SetSpawnZOffset(float Offset);

		bool IsCheckpointEnabled() const;
		bool SetCheckpointEnabled(bool Enabled);

		Engine::UBoxComponent* GetTriggerBox() const;
		Engine::UArrowComponent* GetArrowComponent() const;

	private:
		void HandleBeginOverlap(Engine::UPrimitiveComponent* OverlappedComponent, Engine::AActor* OtherActor, Engine::UPrimitiveComponent* OtherComponent);

	private:
		// 진행 순서. 이미 더 큰 순서의 체크포인트를 밟았다면 작은 순서의 체크포인트로는 되돌아가지 않음
		UPROPERTY(Edit, Serialize, Category = "Checkpoint", Getter = GetOrder, Setter = SetOrder)
		Int32 mOrder{};

		// 부활할 때 바닥에 끼지 않도록 액터 위치에서 위로 띄우는 높이(m)
		UPROPERTY(Edit, Serialize, Category = "Checkpoint", Getter = GetSpawnZOffset, Setter = SetSpawnZOffset)
		float mSpawnZOffset{0.5f};

		UPROPERTY(Edit, Serialize, Category = "Checkpoint", Getter = IsCheckpointEnabled, Setter = SetCheckpointEnabled)
		bool mEnabled{true};

		UPROPERTY(ReadOnly, Serialize, Category = "Components")
		CoreUObject::TObjectRef<Engine::UArrowComponent> mArrowComponent{};

		CoreUObject::FDelegateHandle mOverlapHandle{};
	};

}
