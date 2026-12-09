#include "Engine/Component/UCharacterMovementComponent.h"
#include "Core/Literals/QuantityTypes.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "Engine/Collision/FHitResult.h"
#include "Engine/Component/USceneComponent.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>

namespace Engine {

	namespace {
		constexpr float StandardGravityZ = 9.81f;
		constexpr float FloorProbeDistance = 0.08f;
		constexpr float FloorRecoveryLift{0.025f};
		// 턱을 넘을 때 앞으로 최소 이만큼은 나아가 봄(m). 너무 짧으면 캡슐 아래 반구가 턱 모서리에 걸려 기울어진 면으로 잡혀 못 올라섬
		constexpr float StepForwardMin{0.15f};

		FVector MakeFloorMoveDelta(const FVector& HorizontalDelta, const FVector& FloorNormal) {
			if (FloorNormal.z <= 0.0001f) {
				return HorizontalDelta;
			}

			return {HorizontalDelta.x, HorizontalDelta.y, -HorizontalDelta.Dot(FloorNormal) / FloorNormal.z};
		}

		float NormalizeDeltaAngleDegrees(float DeltaDegrees) {
			float Wrapped{std::fmod(DeltaDegrees + 180.0f, 360.0f)};

			if (Wrapped < 0.0f) {
				Wrapped += 360.0f;
			}

			return Wrapped - 180.0f;
		}
	}

	UCharacterMovementComponent::UCharacterMovementComponent() = default;

	UCharacterMovementComponent::~UCharacterMovementComponent() = default;

	void UCharacterMovementComponent::BeginPlay() {
		Engine::UPawnMovementComponent::BeginPlay();

		if (mMovementMode == Engine::EMovementMode::None) {
			mMovementMode = Engine::EMovementMode::Walking;
		}
	}

	void UCharacterMovementComponent::Tick(float DeltaTime) {
		Engine::UWorld* World{GetWorld()};
		const Core::FTime FrameTime{Core::FTime::FromBase(DeltaTime)};

		if (World == nullptr || (World->GetWorldType() != Engine::EWorldType::Game && World->GetWorldType() != Engine::EWorldType::PIE) || !HasBegunPlay() || ShouldSkipUpdate(FrameTime)) {
			return;
		}

		const FVector InputVector{ConsumeInputVector()};
		Engine::UWorld::FDispatchScope Scope{World};

		switch (mMovementMode) {
			case Engine::EMovementMode::Walking:
				SimulateWalking(DeltaTime, InputVector);
				break;
			case Engine::EMovementMode::Falling:
				SimulateFalling(DeltaTime, InputVector);
				break;
			case Engine::EMovementMode::Flying:
				SimulateFlying(DeltaTime, InputVector);
				break;
			case Engine::EMovementMode::None:
			default:
				break;
		}
	}

	void UCharacterMovementComponent::EndPlay() {
		StopMovementImmediately();
		Engine::UPawnMovementComponent::EndPlay();
	}

	void UCharacterMovementComponent::StopMovementImmediately() {
		Engine::UPawnMovementComponent::StopMovementImmediately();
	}

	Engine::EMovementMode UCharacterMovementComponent::GetMovementMode() const {
		return mMovementMode;
	}

	bool UCharacterMovementComponent::SetMovementMode(Engine::EMovementMode Mode) {
		mMovementMode = Mode;
		mWalkingFloorNormal = {0.0f, 0.0f, 1.0f};

		if (Mode == Engine::EMovementMode::None) {
			StopMovementImmediately();
		}

		return true;
	}

	bool UCharacterMovementComponent::IsMovingOnGround() const {
		return mMovementMode == Engine::EMovementMode::Walking;
	}

	bool UCharacterMovementComponent::IsFalling() const {
		return mMovementMode == Engine::EMovementMode::Falling;
	}

	bool UCharacterMovementComponent::IsFlying() const {
		return mMovementMode == Engine::EMovementMode::Flying;
	}

	bool UCharacterMovementComponent::DoJump() {
		if (!IsMovingOnGround()) {
			return false;
		}

		FVector Velocity{GetVelocity()};
		Velocity.z = mJumpZVelocity;

		if (!SetVelocity(Velocity)) {
			return false;
		}

		mMovementMode = Engine::EMovementMode::Falling;

		return true;
	}

	float UCharacterMovementComponent::GetMaxWalkSpeed() const {
		return mMaxWalkSpeed;
	}

	bool UCharacterMovementComponent::SetMaxWalkSpeed(float Speed) {
		if (!std::isfinite(Speed) || Speed < 0.0f) {
			return false;
		}

		mMaxWalkSpeed = Speed;

		return true;
	}

	float UCharacterMovementComponent::GetMaxAcceleration() const {
		return mMaxAcceleration;
	}

	bool UCharacterMovementComponent::SetMaxAcceleration(float Acceleration) {
		if (!std::isfinite(Acceleration) || Acceleration < 0.0f) {
			return false;
		}

		mMaxAcceleration = Acceleration;

		return true;
	}

	float UCharacterMovementComponent::GetBrakingDecelerationWalking() const {
		return mBrakingDecelerationWalking;
	}

	bool UCharacterMovementComponent::SetBrakingDecelerationWalking(float Deceleration) {
		if (!std::isfinite(Deceleration) || Deceleration < 0.0f) {
			return false;
		}

		mBrakingDecelerationWalking = Deceleration;

		return true;
	}

	float UCharacterMovementComponent::GetJumpZVelocity() const {
		return mJumpZVelocity;
	}

	bool UCharacterMovementComponent::SetJumpZVelocity(float VelocityZ) {
		if (!std::isfinite(VelocityZ) || VelocityZ < 0.0f) {
			return false;
		}

		mJumpZVelocity = VelocityZ;

		return true;
	}

	float UCharacterMovementComponent::GetGravityScale() const {
		return mGravityScale;
	}

	bool UCharacterMovementComponent::SetGravityScale(float Scale) {
		if (!std::isfinite(Scale) || Scale < 0.0f) {
			return false;
		}

		mGravityScale = Scale;

		return true;
	}

	float UCharacterMovementComponent::GetAirControl() const {
		return mAirControl;
	}

	bool UCharacterMovementComponent::SetAirControl(float Control) {
		if (!std::isfinite(Control)) {
			return false;
		}

		mAirControl = std::clamp(Control, 0.0f, 1.0f);

		return true;
	}

	float UCharacterMovementComponent::GetAirSpeedScale() const {
		return mAirSpeedScale;
	}

	bool UCharacterMovementComponent::SetAirSpeedScale(float Scale) {
		if (!std::isfinite(Scale)) {
			return false;
		}

		mAirSpeedScale = std::clamp(Scale, 0.0f, 10.0f);

		return true;
	}

	float UCharacterMovementComponent::GetFallGravityMultiplier() const {
		return mFallGravityMultiplier;
	}

	bool UCharacterMovementComponent::SetFallGravityMultiplier(float Multiplier) {
		if (!std::isfinite(Multiplier)) {
			return false;
		}

		mFallGravityMultiplier = std::clamp(Multiplier, 0.1f, 10.0f);

		return true;
	}

	float UCharacterMovementComponent::GetWalkableFloorZ() const {
		return mWalkableFloorZ;
	}

	bool UCharacterMovementComponent::SetWalkableFloorZ(float FloorZ) {
		if (!std::isfinite(FloorZ)) {
			return false;
		}

		mWalkableFloorZ = std::clamp(FloorZ, 0.0f, 1.0f);

		return true;
	}

	bool UCharacterMovementComponent::ShouldOrientRotationToMovement() const {
		return mOrientRotationToMovement;
	}

	bool UCharacterMovementComponent::SetOrientRotationToMovement(bool Orient) {
		mOrientRotationToMovement = Orient;

		return true;
	}

	float UCharacterMovementComponent::GetRotationRateYaw() const {
		return mRotationRateYaw;
	}

	bool UCharacterMovementComponent::SetRotationRateYaw(float RateDegreesPerSecond) {
		if (!std::isfinite(RateDegreesPerSecond) || RateDegreesPerSecond < 0.0f) {
			return false;
		}

		mRotationRateYaw = RateDegreesPerSecond;

		return true;
	}

	float UCharacterMovementComponent::GetMaxStepHeight() const {
		return mMaxStepHeight;
	}

	bool UCharacterMovementComponent::SetMaxStepHeight(float Height) {
		if (!std::isfinite(Height) || Height < 0.0f) {
			return false;
		}

		mMaxStepHeight = Height;

		return true;
	}

	bool UCharacterMovementComponent::TryStepUp(const FVector& HorizontalDelta, const FQuat& Rotation) {
		Engine::USceneComponent* Updated{GetUpdatedComponent()};
		const FVector Flat{HorizontalDelta.x, HorizontalDelta.y, 0.0f};
		const float FlatLength{Flat.Length()};

		if (Updated == nullptr || mMaxStepHeight <= 0.0f || FlatLength < 0.0001f) {
			return false;
		}

		const FVector Start{Updated->GetTransform().mLocation};
		const auto Revert{[&]() {
			const FVector Back{Start - Updated->GetTransform().mLocation};

			if (!Back.IsNearlyZero(0.00001f)) {
				MoveUpdatedComponent(Back, Rotation, false);
			}
		}};

		// 1) 턱 높이만큼 올라섬. 머리 위가 막혀 거의 못 오르면 포기
		Engine::FHitResult UpHit{};
		SafeMoveUpdatedComponent({0.0f, 0.0f, mMaxStepHeight}, Rotation, true, UpHit);
		const float Lifted{Updated->GetTransform().mLocation.z - Start.z};

		if (Lifted < 0.02f) {
			Revert();
			return false;
		}

		// 2) 앞으로. 아직 턱보다 높은 벽에 막혀 거의 못 나가면 포기
		const FVector Forward{Flat * (std::max(FlatLength, StepForwardMin) / FlatLength)};
		Engine::FHitResult ForwardHit{};
		SafeMoveUpdatedComponent(Forward, Rotation, true, ForwardHit);
		const FVector Moved{Updated->GetTransform().mLocation - Start};

		if (Moved.x * Moved.x + Moved.y * Moved.y < 0.0004f) {
			Revert();
			return false;
		}

		// 3) 내려앉기. 걸을 수 있는 바닥에 닿아야 받아들임(낭떠러지 위로 떠 버리거나 경사 벽에 서는 것 막기)
		Engine::FHitResult DownHit{};
		SafeMoveUpdatedComponent({0.0f, 0.0f, -(Lifted + 0.05f)}, Rotation, true, DownHit);

		// 같은 높이 바닥으로 도로 내려앉았으면 턱이 아니라 그냥 벽이므로(비스듬히 벽을 스칠 때) 벽 미끄러짐에 맡김
		const bool Climbed{Updated->GetTransform().mLocation.z > Start.z + 0.005f};

		if (!DownHit.mBlockingHit || DownHit.mStartPenetrating || DownHit.mNormal.z < mWalkableFloorZ || !Climbed) {
			Revert();
			return false;
		}

		mWalkingFloorNormal = DownHit.mNormal;

		return true;
	}

	FQuat UCharacterMovementComponent::ComputeNextRotation(const FQuat& CurrentRotation, const FVector& HorizontalVelocity, float DeltaTime) const {
		if (!mOrientRotationToMovement || HorizontalVelocity.LengthSquared() <= 0.0004f) {
			return CurrentRotation;
		}

		const FRotator CurrentRotator{CurrentRotation};
		const FRotator TargetRotator{HorizontalVelocity.Normalized().Rotation()};
		const float DeltaYaw{NormalizeDeltaAngleDegrees(TargetRotator.yaw - CurrentRotator.yaw)};
		const float MaxStep{mRotationRateYaw * DeltaTime};
		const float AppliedYaw{mRotationRateYaw > 0.0f ? std::clamp(DeltaYaw, -MaxStep, MaxStep) : DeltaYaw};

		return FQuat{FRotator{CurrentRotator.pitch, CurrentRotator.yaw + AppliedYaw, CurrentRotator.roll}};
	}

	void UCharacterMovementComponent::SimulateWalking(float DeltaTime, const FVector& InputVector) {
		Engine::USceneComponent* Updated{GetUpdatedComponent()};

		if (Updated == nullptr) {
			return;
		}

		FVector HorizontalInput{InputVector.x, InputVector.y, 0.0f};
		const float InputLength{HorizontalInput.Length()};

		if (InputLength > 1.0f) {
			HorizontalInput = HorizontalInput / InputLength;
		}

		FVector Velocity{GetVelocity()};
		FVector HorizontalVelocity{Velocity.x, Velocity.y, 0.0f};

		if (HorizontalInput.LengthSquared() > 0.0001f) {
			const FVector DesiredVelocity{HorizontalInput * mMaxWalkSpeed};
			const FVector VelocityDelta{DesiredVelocity - HorizontalVelocity};
			const float MaxChange{mMaxAcceleration * DeltaTime};
			HorizontalVelocity += VelocityDelta.ClampedLength(MaxChange);
		} else {
			const float CurrentSpeed{HorizontalVelocity.Length()};
			const float NextSpeed{std::max(0.0f, CurrentSpeed - mBrakingDecelerationWalking * DeltaTime)};
			HorizontalVelocity = CurrentSpeed > 0.0001f ? HorizontalVelocity * (NextSpeed / CurrentSpeed) : FVector{};
		}

		HorizontalVelocity = HorizontalVelocity.ClampedLength(mMaxWalkSpeed);
		Velocity.x = HorizontalVelocity.x;
		Velocity.y = HorizontalVelocity.y;
		Velocity.z = 0.0f;

		const FQuat NextRotation{ComputeNextRotation(Updated->GetTransform().mRotation, HorizontalVelocity, DeltaTime)};
		const FVector HorizontalDelta{HorizontalVelocity * DeltaTime};
		const bool FollowFloor{mGravityScale > 0.0f && GetUpdatedPrimitive() != nullptr};
		const FVector MoveDelta{FollowFloor ? MakeFloorMoveDelta(HorizontalDelta, mWalkingFloorNormal) : HorizontalDelta};
		const FVector StartLocation{Updated->GetTransform().mLocation};
		Engine::FHitResult MoveHit{};

		if (!MoveDelta.IsNearlyZero(0.00001f) || NextRotation != Updated->GetTransform().mRotation) {
			SafeMoveUpdatedComponent(MoveDelta, NextRotation, true, MoveHit);

			if (MoveHit.mBlockingHit) {
				if (FollowFloor && !MoveHit.mStartPenetrating && MoveHit.mNormal.z >= mWalkableFloorZ) {
					const FVector RemainingDelta{HorizontalDelta * (1.0f - std::clamp(MoveHit.mTime, 0.0f, 1.0f))};
					const FVector RampDelta{MakeFloorMoveDelta(RemainingDelta, MoveHit.mNormal)};
					Engine::FHitResult RampHit{};
					SafeMoveUpdatedComponent(RampDelta, NextRotation, true, RampHit);
					SlideAlongSurface(RampDelta, RampHit);
				} else {
					// 서 있는 면(벽·턱)에 막힘: 낮은 턱이면 올라서 넘고, 아니면 원래대로 벽을 따라 미끄러짐
					const FVector RemainingDelta{HorizontalDelta * (1.0f - std::clamp(MoveHit.mTime, 0.0f, 1.0f))};
					const bool SteppedUp{FollowFloor && TryStepUp(RemainingDelta.IsNearlyZero(0.00001f) ? HorizontalDelta : RemainingDelta, NextRotation)};

					if (SteppedUp) {
						MoveHit = Engine::FHitResult{};
					} else {
						SlideAlongSurface(MoveDelta, MoveHit);
					}
				}
			}
		}

		const FVector Displacement{Updated->GetTransform().mLocation - StartLocation};
		const bool BlockedByFloor{MoveHit.mBlockingHit && (MoveHit.mNormal.z >= mWalkableFloorZ || (MoveHit.mStartPenetrating && MoveDelta.z > 0.0f))};
		if (FollowFloor && BlockedByFloor && !HorizontalDelta.IsNearlyZero() && Displacement.x * Displacement.x + Displacement.y * Displacement.y < 0.000001f) {
			const float HeightBeforeLift{Updated->GetTransform().mLocation.z};
			Engine::FHitResult LiftHit{};
			SafeMoveUpdatedComponent({0.0f, 0.0f, FloorRecoveryLift}, NextRotation, true, LiftHit);

			if (Updated->GetTransform().mLocation.z > HeightBeforeLift + 0.01f) {
				const FVector RetryDelta{MakeFloorMoveDelta(HorizontalDelta, mWalkingFloorNormal)};
				Engine::FHitResult RetryHit{};
				SafeMoveUpdatedComponent(RetryDelta, NextRotation, true, RetryHit);
				SlideAlongSurface(RetryDelta, RetryHit);
			}
		}

		// 보행 중 바닥 유지 여부를 하향 스윕으로 확인해 낭떠러지에서 낙하로 전환
		if (FollowFloor) {
			const float ProbeDistance{std::max(FloorProbeDistance, std::abs(MoveDelta.z) + 0.03f)};
			Engine::FHitResult FloorHit{};
			SafeMoveUpdatedComponent(FVector{0.0f, 0.0f, -ProbeDistance}, NextRotation, true, FloorHit);

			if (!FloorHit.mBlockingHit || FloorHit.mNormal.z < mWalkableFloorZ) {
				SetMovementMode(Engine::EMovementMode::Falling);
			} else {
				mWalkingFloorNormal = FloorHit.mNormal;
			}
		}

		SetVelocity(Velocity);
	}

	void UCharacterMovementComponent::SimulateFalling(float DeltaTime, const FVector& InputVector) {
		Engine::USceneComponent* Updated{GetUpdatedComponent()};

		if (Updated == nullptr) {
			return;
		}

		FVector HorizontalInput{InputVector.x, InputVector.y, 0.0f};
		const float InputLength{HorizontalInput.Length()};

		if (InputLength > 1.0f) {
			HorizontalInput = HorizontalInput / InputLength;
		}

		FVector Velocity{GetVelocity()};
		FVector HorizontalVelocity{Velocity.x, Velocity.y, 0.0f};

		const float MaxAirSpeed{mMaxWalkSpeed * mAirSpeedScale};
		const float PreviousSpeed{HorizontalVelocity.Length()};

		if (HorizontalInput.LengthSquared() > 0.0001f && mAirControl > 0.0f) {
			const FVector DesiredVelocity{HorizontalInput * MaxAirSpeed};
			const FVector VelocityDelta{DesiredVelocity - HorizontalVelocity};
			const float MaxChange{mMaxAcceleration * mAirControl * DeltaTime};
			HorizontalVelocity += VelocityDelta.ClampedLength(MaxChange);
			// 공중 속도 제한을 낮춘 경우 이미 빠른 속도는 한 번에 깎지 않고 아래 감속으로 서서히 줄임
			HorizontalVelocity = HorizontalVelocity.ClampedLength(mAirSpeedScale < 1.0f ? std::max(MaxAirSpeed, PreviousSpeed) : MaxAirSpeed);
		}

		// 입력이 없어도 공중 속도 제한을 넘으면 MaxAcceleration 만큼씩 줄여 제한까지 낮춤(제한이 1 미만일 때만)
		if (mAirSpeedScale < 1.0f) {
			const float Speed{HorizontalVelocity.Length()};

			if (Speed > MaxAirSpeed) {
				HorizontalVelocity = HorizontalVelocity.ClampedLength(std::max(MaxAirSpeed, Speed - mMaxAcceleration * DeltaTime));
			}
		}

		const float WorldGravityZ{GetWorld() != nullptr ? GetWorld()->GetGravityZ() : -StandardGravityZ};
		Velocity.x = HorizontalVelocity.x;
		Velocity.y = HorizontalVelocity.y;
		const float GravityMultiplier{Velocity.z < 0.0f ? mFallGravityMultiplier : 1.0f};
		Velocity.z += WorldGravityZ * mGravityScale * GravityMultiplier * DeltaTime;

		const FQuat NextRotation{ComputeNextRotation(Updated->GetTransform().mRotation, HorizontalVelocity, DeltaTime)};
		const FVector MoveDelta{Velocity * DeltaTime};
		Engine::FHitResult Hit{};
		SafeMoveUpdatedComponent(MoveDelta, NextRotation, true, Hit);

		if (Hit.mBlockingHit) {
			if (Hit.mNormal.z >= mWalkableFloorZ && Velocity.z <= 0.0f) {
				Velocity.z = 0.0f;
				mMovementMode = Engine::EMovementMode::Walking;
				mWalkingFloorNormal = Hit.mNormal;
			} else {
				if (Hit.mNormal.z < -0.5f && Velocity.z > 0.0f) {
					Velocity.z = 0.0f;
				}

				Engine::FHitResult SlideHit{};
				SlideAlongSurface(MoveDelta, Hit, &SlideHit);

				if (SlideHit.mBlockingHit && SlideHit.mNormal.z >= mWalkableFloorZ && Velocity.z <= 0.0f) {
					Velocity.z = 0.0f;
					mMovementMode = Engine::EMovementMode::Walking;
					mWalkingFloorNormal = SlideHit.mNormal;
				}
			}
		}

		SetVelocity(Velocity);
	}

	void UCharacterMovementComponent::SimulateFlying(float DeltaTime, const FVector& InputVector) {
		Engine::USceneComponent* Updated{GetUpdatedComponent()};

		if (Updated == nullptr) {
			return;
		}

		FVector ClampedInput{InputVector};
		const float InputLength{ClampedInput.Length()};

		if (InputLength > 1.0f) {
			ClampedInput = ClampedInput / InputLength;
		}

		FVector Velocity{GetVelocity()};

		if (ClampedInput.LengthSquared() > 0.0001f) {
			const FVector DesiredVelocity{ClampedInput * mMaxWalkSpeed};
			Velocity += (DesiredVelocity - Velocity).ClampedLength(mMaxAcceleration * DeltaTime);
		} else {
			const float CurrentSpeed{Velocity.Length()};
			const float NextSpeed{std::max(0.0f, CurrentSpeed - mBrakingDecelerationWalking * DeltaTime)};
			Velocity = CurrentSpeed > 0.0001f ? Velocity * (NextSpeed / CurrentSpeed) : FVector{};
		}

		Velocity = Velocity.ClampedLength(mMaxWalkSpeed);

		const FVector HorizontalVelocity{Velocity.x, Velocity.y, 0.0f};
		const FQuat NextRotation{ComputeNextRotation(Updated->GetTransform().mRotation, HorizontalVelocity, DeltaTime)};
		const FVector MoveDelta{Velocity * DeltaTime};
		Engine::FHitResult Hit{};

		if (!MoveDelta.IsNearlyZero(0.00001f) || NextRotation != Updated->GetTransform().mRotation) {
			SafeMoveUpdatedComponent(MoveDelta, NextRotation, true, Hit);

			if (Hit.mBlockingHit) {
				SlideAlongSurface(MoveDelta, Hit);
			}
		}

		SetVelocity(Velocity);
	}

}
