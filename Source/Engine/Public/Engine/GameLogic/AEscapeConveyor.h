#pragma once

#include "Core/Math/FVector.h"
#include "Core/ReflectionMacros.h"
#include "Engine/AActor.h"
#include "AEscapeConveyor.generated.h"

namespace Engine {

	class UStaticMeshComponent;

	// 컨베이어 바닥. 덮고 있는 격자 칸 위의 사람(플레이어·군중)을 액터의 앞(+X)방향으로 FlowSpeed 만큼 밀어 줌
	// 바닥 충돌은 아래의 지형이 맡고, 이 액터의 판(Surface)은 흐르는 무늬를 보여 주는 얇은 판(충돌 없음)
	// 덮는 범위는 판의 월드 크기(XY), 방향은 액터의 Yaw 로 정함. 격자(AEscapeGrid)가 게임 시작 시 칸마다 흐름을 기록
	UCLASS()
	class AEscapeConveyor : public Engine::AActor {
		GENERATED_BODY()

	public:
		AEscapeConveyor();
		~AEscapeConveyor() override;

	public:
		bool InitializeDefaultComponents() override;
		void BeginPlay() override;
		void Tick(float DeltaTime) override;

		// 흐름 속도 벡터(m/s, 수평). 꺼져 있으면 영벡터
		FVector GetFlowVelocity() const;

		// 월드 위치(XY)가 판 위에 있는지. 높이는 보지 않음
		bool ContainsPoint(const FVector& Location) const;

		float GetFlowSpeed() const;
		bool SetFlowSpeed(float Speed);

		bool IsConveyorEnabled() const;
		bool SetConveyorEnabled(bool Enabled);

		Engine::UStaticMeshComponent* GetSurface() const;

		float GetPatternSize() const;
		bool SetPatternSize(float Size);

		float GetScrollSpeed() const;
		bool SetScrollSpeed(float Speed);

	private:
		// 맵을 불러와 월드에 들어왔을 때(에디터 포함)와 판 크기를 바꿨을 때 무늬 비율을 다시 맞춤
		void OnWorldChanged(Engine::UWorld* PreviousWorld) override;
		void OnActorTransformChanged(const FTransform& PreviousTransform) override;

		// 판 크기와 무늬 크기로 UV 배율을 정해, 판이 길쭉해도 무늬가 찌그러지지 않고 같은 간격으로 반복되게 함
		void ApplySurfaceUV();

	private:
		// 앞(+X)방향으로 미는 속도(m/s). 음수면 뒤로 밂
		UPROPERTY(Edit, Serialize, Category = "Conveyor", Getter = GetFlowSpeed, Setter = SetFlowSpeed)
		float mFlowSpeed{3.0f};

		UPROPERTY(Edit, Serialize, Category = "Conveyor", Getter = IsConveyorEnabled, Setter = SetConveyorEnabled)
		bool mEnabled{true};

		// 무늬(텍스처 한 장)가 바닥에서 차지하는 한 변 길이(m). 판의 UV 를 (가로 / 이 값, 세로 / 이 값)배로 늘림
		UPROPERTY(Edit, Serialize, Category = "Conveyor", Getter = GetPatternSize, Setter = SetPatternSize)
		float mPatternSize{2.0f};

		// 무늬가 앞(+X)방향으로 흐르는 속도(m/s). 음수면 뒤로 흐름. 0 이면 UV 를 움직이지 않음(머티리얼의 Time 노드 흐름만 보임)
		// 이 값을 쓸 때는 머티리얼에서 Time 으로 UV 를 미는 부분을 빼야 두 흐름이 겹치지 않음
		UPROPERTY(Edit, Serialize, Category = "Conveyor", Getter = GetScrollSpeed, Setter = SetScrollSpeed)
		float mScrollSpeed{0.0f};

		// 지금까지 흐른 UV 오프셋(무늬 한 장 = 1). 0~1 로 감아 둠
		float mScrollOffset{};
	};

}
