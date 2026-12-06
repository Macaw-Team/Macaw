#pragma once

#include "Core/Math/FVector.h"
#include "CoreUObject/TObjectRef.h"

namespace Engine {

	class ACameraActor;
	class APlayerCameraManager;
	class AStageClearCameraArea;
	class UWorld;

	// 스테이지 전체를 돌면서 비추는 공전 카메라. 스테이지 시작 연출이 쓴다
	// AStageClearCameraArea가 있는 맵은 그 영역 안에서 돌고, 없으면 맵 전체 크기에 맞춰 돈다
	// 카메라 액터만 만들고 움직이며, 뷰 타깃 전환(블렌드)은 쓰는 쪽이 맡는다
	class FStageOrbitCamera final {
	public:
		FStageOrbitCamera();
		~FStageOrbitCamera();

	public:
		// 공전 카메라를 만들어 StartYawDegrees 방위에 놓는다. 플레이어 카메라의 시야각을 그대로 쓴다. 실패하면 false
		bool Begin(Engine::UWorld& World, const Engine::APlayerCameraManager& CameraManager, float StartYawDegrees);

		// Seconds만큼 공전하고 카메라를 옮긴다
		void Advance(float Seconds);

		// 만든 카메라를 지운다
		void Destroy();

		// 월드가 종료되며 액터를 정리하므로 참조만 비운다
		void Forget();

		Engine::ACameraActor* GetCamera() const;

	private:
		// 스태틱 메시 바운드를 합쳐 공전 중심과 반지름을 구한다
		static bool ComputeMapBounds(const Engine::UWorld& World, FVector& OutCenter, float& OutRadius);

		// 현재 공전 각도로 카메라를 옮긴다
		void UpdateCamera();

	private:
		CoreUObject::TObjectRef<Engine::ACameraActor> mCamera{};
		// 맵에 지정한 공전 영역(레벨이 소유). 없으면 맵 전체 크기에 맞춰 돈다
		CoreUObject::TObjectRef<Engine::AStageClearCameraArea> mArea{};
		FVector mCenter{};
		// 바운딩 구가 시야에 들어오는 카메라 거리(여유 배율 적용 전)
		float mFitDistance{};
		// 현재 공전 방위각(도)
		float mYawDegrees{};
	};

}
