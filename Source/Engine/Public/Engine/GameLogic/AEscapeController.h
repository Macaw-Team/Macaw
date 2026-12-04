#pragma once

#include "Core/Math/FTransform.h"
#include "Core/ReflectionMacros.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/APlayerController.h"
#include "AEscapeController.generated.h"

namespace Engine {

	class AEscapeCheckpoint;

	// 군중 탈출 게임의 플레이어 컨트롤러. 빙의한 폰이 맵 밖으로 떨어지면 시작 위치로 되돌림
	UCLASS()
	class AEscapeController : public Engine::APlayerController {
		GENERATED_BODY()

	public:
		AEscapeController();
		~AEscapeController() override;

	public:
		void BeginPlay() override;
		void Tick(float DeltaTime) override;
		void Input(const Core::FInput& Input, float DeltaTime) override;
		void EndPlay() override;

		// 현재 폰을 마지막 체크포인트(없으면 시작 위치)로 되돌리고 이동 속도를 초기화
		bool RespawnPawn();

		// 체크포인트를 부활 지점으로 지정. 이미 더 큰 순서의 체크포인트를 밟았다면 무시
		bool ActivateCheckpoint(Engine::AEscapeCheckpoint* Checkpoint);
		Engine::AEscapeCheckpoint* GetActiveCheckpoint() const;

		float GetRespawnZ() const;
		bool SetRespawnZ(float Z);

	private:
		void CaptureSpawnIfPawnChanged();
		FTransform ResolveRespawnTransform() const;

	private:
		// 폰 위치가 이 높이(m)보다 낮아지면 부활
		UPROPERTY(Edit, Serialize, Category = "Escape", Getter = GetRespawnZ, Setter = SetRespawnZ)
		float mRespawnZ{-10.0f};

		CoreUObject::TObjectRef<Engine::APawn> mSpawnedPawn{};
		FTransform mSpawnTransform{};
		CoreUObject::TObjectRef<Engine::AEscapeCheckpoint> mActiveCheckpoint{};
	};

}
