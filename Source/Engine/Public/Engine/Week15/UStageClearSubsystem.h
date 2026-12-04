#pragma once

#include "Core/Math/FVector.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/Subsystem/UWorldSubsystem.h"

#include "UStageClearSubsystem.generated.h"

namespace Engine {

	class ACameraActor;

	// 스테이지 클리어 연출을 진행하는 월드 서브시스템
	// 카메라가 맵 전체를 비추는 궤도로 블렌드한 뒤 맵 중심을 보며 공전하고,
	// 좌클릭·스페이스·엔터를 누르면 WorldSettings의 DefaultTargetMap으로 넘어간다
	UCLASS()
	class UStageClearSubsystem final : public Engine::UWorldSubsystem {
		GENERATED_BODY()

	public:
		UStageClearSubsystem();
		~UStageClearSubsystem() override;

	public:
		void Deinitialize() override;
		void Tick(float DeltaTime) override;

		// 클리어 연출을 시작한다. 실제 시작은 다음 서브시스템 Tick에서 이뤄지므로 오버랩 콜백에서 불러도 된다
		// 이미 연출 중이거나 실행 중인 게임 월드가 아니면 false
		bool StartStageClear();

		// 클리어 연출이 시작됐는지 여부
		bool IsStageClearActive() const;

	private:
		enum class EPhase : Uint8 {
			Idle,
			// 요청을 받았고 다음 Tick에 카메라를 준비한다
			Requested,
			// 궤도 카메라로 블렌드하는 중
			Blending,
			// 공전하며 입력을 기다리는 중
			WaitingForInput,
			// 다음 스테이지로 전환을 요청했다
			Leaving
		};

		// 조작을 막고 궤도 카메라를 만들어 블렌드를 시작한다
		bool BeginOrbit();
		// 스태틱 메시 바운드를 합쳐 공전 중심과 반지름을 구한다
		bool ComputeMapBounds(FVector& OutCenter, float& OutRadius) const;
		// 현재 공전 각도로 궤도 카메라를 옮긴다
		void UpdateOrbitCamera();
		// 이번 프레임에 계속 진행 입력이 들어왔는지 여부
		bool WasContinuePressed() const;
		// 다음 스테이지로 전환을 요청한다
		void LeaveStage();
		// 만든 궤도 카메라를 지우고 상태를 초기화한다
		void Reset();

	private:
		EPhase mPhase{EPhase::Idle};
		CoreUObject::TObjectRef<Engine::ACameraActor> mOrbitCamera{};
		FVector mOrbitCenter{};
		// 바운딩 구가 시야에 들어오는 카메라 거리(여유 배율 적용 전)
		float mFitDistance{};
		// 현재 공전 방위각(도)
		float mOrbitYawDegrees{};
	};

}
