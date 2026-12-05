#pragma once

#include "Core/Math/FRotator.h"
#include "Core/Math/FVector.h"
#include "Core/ReflectionMacros.h"
#include "Engine/AActor.h"

#include "AStageClearCameraArea.generated.h"

namespace Engine {
	class UBoxComponent;
	class UWorld;

	// 스테이지 클리어 카메라가 벗어나지 않고 공전할 영역. 맵 벽 안쪽에 맞춰 상자를 놓는다
	// 카메라는 상자 윗면 높이에서 상자의 짧은 쪽에 맞춘 원을 따라 돌며, 상자 바닥 가운데 위의 점을 바라본다
	// 상자의 회전은 무시한다. 상자는 충돌하지 않고 게임 중에는 보이지 않는다
	// 이 액터가 없는 맵의 클리어 카메라는 맵 전체 크기에 맞춰 돈다
	UCLASS()
	class AStageClearCameraArea final : public Engine::AActor {
		GENERATED_BODY()

	public:
		AStageClearCameraArea();
		~AStageClearCameraArea() override;

	public:
		bool InitializeDefaultComponents() override;

		// 월드의 첫 영역. 없으면 nullptr
		static Engine::AStageClearCameraArea* FindInWorld(const Engine::UWorld* World);

		Engine::UBoxComponent* GetAreaBox() const;

		// 영역 가운데에서 본 방위(도, 월드 기준)에 해당하는 카메라 위치와 회전. 상자가 없으면 false
		bool GetCameraPose(float YawDegrees, FVector& OutLocation, FRotator& OutRotation) const;

	private:
		// 카메라가 상자의 옆면과 윗면에서 안쪽으로 떨어지는 거리(m)
		UPROPERTY(Edit, Serialize, Category = "Stage Clear Camera")
		float mInset{0.5f};

		// 카메라가 바라보는 점의 상자 바닥에서의 높이(m)
		UPROPERTY(Edit, Serialize, Category = "Stage Clear Camera")
		float mLookAtHeight{0.0f};
	};
}
