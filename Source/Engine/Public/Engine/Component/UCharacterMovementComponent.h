#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/Component/UPawnMovementComponent.h"
#include "Engine/EMovementMode.h"
#include "UCharacterMovementComponent.generated.h"

namespace Engine {

	// 지면 보행, 낙하, 점프, 비행을 처리하는 캐릭터 이동 컴포넌트
	UCLASS()
	class UCharacterMovementComponent : public Engine::UPawnMovementComponent {
		GENERATED_BODY()

	public:
		UCharacterMovementComponent();
		~UCharacterMovementComponent() override;

	public:
		void BeginPlay() override;
		void Tick(float DeltaTime) override;
		void EndPlay() override;
		void StopMovementImmediately() override;

		Engine::EMovementMode GetMovementMode() const;
		bool SetMovementMode(Engine::EMovementMode Mode);

		bool IsMovingOnGround() const;
		bool IsFalling() const;
		bool IsFlying() const;

		// 지면 상태에서 수직 점프 속도 적용
		bool DoJump();

		float GetMaxWalkSpeed() const;
		bool SetMaxWalkSpeed(float Speed);

		float GetMaxAcceleration() const;
		bool SetMaxAcceleration(float Acceleration);

		float GetBrakingDecelerationWalking() const;
		bool SetBrakingDecelerationWalking(float Deceleration);

		float GetJumpZVelocity() const;
		bool SetJumpZVelocity(float VelocityZ);

		float GetGravityScale() const;
		bool SetGravityScale(float Scale);

		float GetAirControl() const;
		bool SetAirControl(float Control);

		float GetAirSpeedScale() const;
		bool SetAirSpeedScale(float Scale);

		float GetFallGravityMultiplier() const;
		bool SetFallGravityMultiplier(float Multiplier);

		float GetWalkableFloorZ() const;
		bool SetWalkableFloorZ(float FloorZ);

		bool ShouldOrientRotationToMovement() const;
		bool SetOrientRotationToMovement(bool Orient);

		float GetRotationRateYaw() const;
		bool SetRotationRateYaw(float RateDegreesPerSecond);

	private:
		FQuat ComputeNextRotation(const FQuat& CurrentRotation, const FVector& HorizontalVelocity, float DeltaTime) const;
		void SimulateWalking(float DeltaTime, const FVector& InputVector);
		void SimulateFalling(float DeltaTime, const FVector& InputVector);
		void SimulateFlying(float DeltaTime, const FVector& InputVector);

	private:
		UPROPERTY(Edit, Serialize, Category = "Character Movement", Getter = GetMovementMode, Setter = SetMovementMode)
		Engine::EMovementMode mMovementMode{Engine::EMovementMode::Walking};

		UPROPERTY(Edit, Serialize, Category = "Character Movement", Getter = GetMaxWalkSpeed, Setter = SetMaxWalkSpeed)
		float mMaxWalkSpeed{6.0f};

		UPROPERTY(Edit, Serialize, Category = "Character Movement", Getter = GetMaxAcceleration, Setter = SetMaxAcceleration)
		float mMaxAcceleration{20.0f};

		UPROPERTY(Edit, Serialize, Category = "Character Movement", Getter = GetBrakingDecelerationWalking, Setter = SetBrakingDecelerationWalking)
		float mBrakingDecelerationWalking{20.0f};

		UPROPERTY(Edit, Serialize, Category = "Character Movement", Getter = GetJumpZVelocity, Setter = SetJumpZVelocity)
		float mJumpZVelocity{5.5f};

		UPROPERTY(Edit, Serialize, Category = "Character Movement", Getter = GetGravityScale, Setter = SetGravityScale)
		float mGravityScale{1.0f};

		UPROPERTY(Edit, Serialize, Category = "Character Movement", Getter = GetAirControl, Setter = SetAirControl)
		float mAirControl{0.35f};

		// 공중에서 낼 수 있는 최대 수평 속도 = MaxWalkSpeed * 이 값. 1 이면 지상 최대 속도와 같음. 낮추면 점프 거리가 줄어듦
		UPROPERTY(Edit, Serialize, Category = "Character Movement", Getter = GetAirSpeedScale, Setter = SetAirSpeedScale)
		float mAirSpeedScale{1.0f};

		// 내려가는 중(위로 오르는 중이 아닐 때)에만 중력에 곱함. 1 이면 상승/하강 대칭. 키우면 하강이 빨라져 점프가 묵직해짐
		UPROPERTY(Edit, Serialize, Category = "Character Movement", Getter = GetFallGravityMultiplier, Setter = SetFallGravityMultiplier)
		float mFallGravityMultiplier{1.0f};

		UPROPERTY(Edit, Serialize, Category = "Character Movement", Getter = GetWalkableFloorZ, Setter = SetWalkableFloorZ)
		float mWalkableFloorZ{0.71f};

		UPROPERTY(Edit, Serialize, Category = "Character Movement", Getter = ShouldOrientRotationToMovement, Setter = SetOrientRotationToMovement)
		bool mOrientRotationToMovement{true};

		UPROPERTY(Edit, Serialize, Category = "Character Movement", Getter = GetRotationRateYaw, Setter = SetRotationRateYaw)
		float mRotationRateYaw{540.0f};

		FVector mWalkingFloorNormal{0.0f, 0.0f, 1.0f};
	};

}
