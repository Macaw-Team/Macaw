#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/AActor.h"
#include "Engine/Component/UPrimitiveComponent.h"
#include "AEscapeGoalVolume.generated.h"

namespace Engine {

	class UBoxComponent;

	// 레벨의 골(탈출구) 칸을 덮는 트리거 볼륨. 무엇이 들어왔을 때 승리·종료·다음 레벨 처리를 할지는 아직 정하지 않아 비워 둠
	UCLASS()
	class AEscapeGoalVolume : public Engine::AActor {
		GENERATED_BODY()

	public:
		AEscapeGoalVolume();
		~AEscapeGoalVolume() override;

	public:
		bool InitializeDefaultComponents() override;
		void BeginPlay() override;
		void EndPlay() override;

		bool IsGoalEnabled() const;
		bool SetGoalEnabled(bool Enabled);

		Engine::UBoxComponent* GetTriggerBox() const;

	private:
		void HandleBeginOverlap(Engine::UPrimitiveComponent* OverlappedComponent, Engine::AActor* OtherActor, Engine::UPrimitiveComponent* OtherComponent);

	private:
		UPROPERTY(Edit, Serialize, Category = "Goal", Getter = IsGoalEnabled, Setter = SetGoalEnabled)
		bool mEnabled{true};

		CoreUObject::FDelegateHandle mOverlapHandle{};
	};

}
