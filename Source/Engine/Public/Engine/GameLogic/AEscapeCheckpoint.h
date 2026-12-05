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

	// 더 이상 쓰지 않음: 부활은 AEscapeController 가 마지막으로 밟은 안전한 칸으로 함.
	// 이미 이 액터가 저장된 맵(Escape, Escape02, FlowTest0, FlowTest1)이 열리도록 클래스만 남겨 둠.
	// 맵에서 모두 지운 뒤 클래스를 삭제해도 됨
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

	};

}
