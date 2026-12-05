#include "Engine/Component/USpringArmComponent.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FTransform.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/AActor.h"
#include "Engine/APawn.h"
#include "Engine/APlayerController.h"
#include "Engine/FWorldHit.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>

namespace Engine {

	USpringArmComponent::USpringArmComponent() {
		SetTickGroup(Engine::ETickingGroup::PostPhysics);
	}

	USpringArmComponent::~USpringArmComponent() = default;

	void USpringArmComponent::BeginPlay() {
		Engine::USceneComponent::BeginPlay();

		mHasPreviousOrigin = false;
		mHasPreviousRotation = false;
		mCurrentArmLength = mTargetArmLength;

		mControlRotation.pitch = ClampPitch(mInitialPitch);

		if (const Engine::AActor* Owner{GetOwner()}) {
			mControlRotation.yaw = FRotator{Owner->GetActorTransform().mRotation}.yaw;
		}

		UpdateDesiredArmLocation(0.0f);
	}

	void USpringArmComponent::Tick(float DeltaTime) {
		Engine::USceneComponent::Tick(DeltaTime);

		if (!HasBegunPlay()) {
			return;
		}

		UpdateDesiredArmLocation(DeltaTime);
	}

	void USpringArmComponent::EndPlay() {
		mHasPreviousOrigin = false;
		mHasPreviousRotation = false;
		Engine::USceneComponent::EndPlay();
	}

	void USpringArmComponent::UpdateDesiredArmLocation(float DeltaTime) {
		Engine::AActor* Owner{GetOwner()};

		if (Owner == nullptr) {
			return;
		}

		const Engine::USceneComponent* Anchor{GetAttachParent() != nullptr ? GetAttachParent() : Owner->GetRootComponent()};
		const FVector AnchorLocation{Anchor != nullptr ? Anchor->GetTransform().mLocation : GetTransform().mLocation};
		FVector ArmOrigin{AnchorLocation + mTargetOffset};

		if (mEnableCameraLag && mHasPreviousOrigin && std::isfinite(DeltaTime) && DeltaTime > 0.0f && mCameraLagSpeed > 0.0f) {
			const float Alpha{std::clamp(DeltaTime * mCameraLagSpeed, 0.0f, 1.0f)};
			ArmOrigin = mPreviousArmOrigin.Lerp(ArmOrigin, Alpha);
		}

		mPreviousArmOrigin = ArmOrigin;
		mHasPreviousOrigin = true;

		FQuat DesiredRotation{ResolveDesiredRotation()};

		// DeltaTime 0 (시작/리스폰) 이면 지연 없이 바로 맞춤
		if (mEnableCameraRotationLag && mHasPreviousRotation && std::isfinite(DeltaTime) && DeltaTime > 0.0f && mCameraRotationLagSpeed > 0.0f) {
			const float Alpha{std::clamp(DeltaTime * mCameraRotationLagSpeed, 0.0f, 1.0f)};
			DesiredRotation = mPreviousRotation.Slerp(DesiredRotation, Alpha).Normalized();
		}

		mPreviousRotation = DesiredRotation;
		mHasPreviousRotation = true;
		const FVector BackDirection{DesiredRotation.RotateVector(FVector{-1.0f, 0.0f, 0.0f})};
		float TargetLength{mTargetArmLength};

		if (mDoCollisionTest) {
			if (const Engine::UWorld* World{GetWorld()}) {
				const Engine::FWorldHit Obstacle{World->Raycast(ArmOrigin, BackDirection, Owner)};

				if (Obstacle.mActor.IsValid()) {
					TargetLength = std::clamp(Obstacle.mDistance.GetBase() - mProbeSize, 0.25f, mTargetArmLength);
				}
			}
		}

		// 충돌로 줄어든 카메라가 장애물을 벗어날 때 튀어나오지 않도록, 충돌 검사 중에는 늘어나는 속도만 제한.
		// 충돌 검사를 끈 카메라(줌 등으로 목표 길이를 바꾸는 경우)는 목표 길이를 바로 따름
		if (DeltaTime <= 0.0f || mCurrentArmLength <= 0.0f || !mDoCollisionTest) {
			mCurrentArmLength = TargetLength;
		} else {
			mCurrentArmLength = std::min(TargetLength, mCurrentArmLength + DeltaTime * 8.0f);
		}

		const FVector SocketLocation{ArmOrigin + BackDirection * mCurrentArmLength + DesiredRotation.RotateVector(mSocketOffset)};

		// 이 스프링 암에 부착된 모든 자식 컴포넌트의 월드 위치와 회전을 소켓 끝에 배치
		for (const auto& Component : Owner->GetComponents()) {
			Engine::USceneComponent* Child{CoreUObject::Cast<Engine::USceneComponent>(Component.get())};

			if (Child != nullptr && Child != this && Child->GetAttachParent() == this) {
				Child->SetTransform(FTransform{SocketLocation, DesiredRotation, Child->GetTransform().mScale});
			}
		}
	}

	float USpringArmComponent::GetTargetArmLength() const {
		return mTargetArmLength;
	}

	bool USpringArmComponent::SetTargetArmLength(float Length) {
		if (!std::isfinite(Length) || Length < 0.0f) {
			return false;
		}

		mTargetArmLength = Length;

		return true;
	}

	const FVector& USpringArmComponent::GetTargetOffset() const {
		return mTargetOffset;
	}

	bool USpringArmComponent::SetTargetOffset(const FVector& Offset) {
		if (!Offset.IsFinite()) {
			return false;
		}

		mTargetOffset = Offset;

		return true;
	}

	const FVector& USpringArmComponent::GetSocketOffset() const {
		return mSocketOffset;
	}

	bool USpringArmComponent::SetSocketOffset(const FVector& Offset) {
		if (!Offset.IsFinite()) {
			return false;
		}

		mSocketOffset = Offset;

		return true;
	}

	bool USpringArmComponent::IsDoCollisionTest() const {
		return mDoCollisionTest;
	}

	bool USpringArmComponent::SetDoCollisionTest(bool DoCollisionTest) {
		mDoCollisionTest = DoCollisionTest;

		return true;
	}

	float USpringArmComponent::GetProbeSize() const {
		return mProbeSize;
	}

	bool USpringArmComponent::SetProbeSize(float ProbeSize) {
		if (!std::isfinite(ProbeSize) || ProbeSize < 0.0f) {
			return false;
		}

		mProbeSize = ProbeSize;

		return true;
	}

	bool USpringArmComponent::ShouldUsePawnControlRotation() const {
		return mUsePawnControlRotation;
	}

	bool USpringArmComponent::SetUsePawnControlRotation(bool UseControlRotation) {
		mUsePawnControlRotation = UseControlRotation;

		return true;
	}

	bool USpringArmComponent::IsCameraLagEnabled() const {
		return mEnableCameraLag;
	}

	bool USpringArmComponent::SetCameraLagEnabled(bool Enabled) {
		mEnableCameraLag = Enabled;

		return true;
	}

	float USpringArmComponent::GetCameraLagSpeed() const {
		return mCameraLagSpeed;
	}

	bool USpringArmComponent::SetCameraLagSpeed(float Speed) {
		if (!std::isfinite(Speed) || Speed < 0.0f) {
			return false;
		}

		mCameraLagSpeed = Speed;

		return true;
	}

	bool USpringArmComponent::IsCameraRotationLagEnabled() const {
		return mEnableCameraRotationLag;
	}

	bool USpringArmComponent::SetCameraRotationLagEnabled(bool Enabled) {
		mEnableCameraRotationLag = Enabled;

		return true;
	}

	float USpringArmComponent::GetCameraRotationLagSpeed() const {
		return mCameraRotationLagSpeed;
	}

	bool USpringArmComponent::SetCameraRotationLagSpeed(float Speed) {
		if (!std::isfinite(Speed) || Speed < 0.0f) {
			return false;
		}

		mCameraRotationLagSpeed = Speed;

		return true;
	}

	float USpringArmComponent::GetInitialPitch() const {
		return mInitialPitch;
	}

	bool USpringArmComponent::SetInitialPitch(float Pitch) {
		if (!std::isfinite(Pitch) || Pitch < -89.0f || Pitch > 89.0f) {
			return false;
		}

		mInitialPitch = Pitch;

		return true;
	}

	float USpringArmComponent::GetMinPitch() const {
		return mMinPitch;
	}

	bool USpringArmComponent::SetMinPitch(float Pitch) {
		if (!std::isfinite(Pitch) || Pitch < -89.0f || Pitch > 89.0f) {
			return false;
		}

		mMinPitch = Pitch;

		return true;
	}

	float USpringArmComponent::GetMaxPitch() const {
		return mMaxPitch;
	}

	bool USpringArmComponent::SetMaxPitch(float Pitch) {
		if (!std::isfinite(Pitch) || Pitch < -89.0f || Pitch > 89.0f) {
			return false;
		}

		mMaxPitch = Pitch;

		return true;
	}

	float USpringArmComponent::ClampPitch(float Pitch) const {
		// Min/Max 를 따로 편집하는 동안 순서가 뒤바뀌어도 동작하도록 작은 값을 하한으로 사용
		return std::clamp(Pitch, std::min(mMinPitch, mMaxPitch), std::max(mMinPitch, mMaxPitch));
	}

	const FRotator& USpringArmComponent::GetControlRotation() const {
		return mControlRotation;
	}

	bool USpringArmComponent::SetControlRotation(const FRotator& Rotation) {
		if (!std::isfinite(Rotation.pitch) || !std::isfinite(Rotation.yaw) || !std::isfinite(Rotation.roll)) {
			return false;
		}

		mControlRotation = Rotation;

		return true;
	}

	void USpringArmComponent::AddControlYawInput(float DeltaDegrees) {
		if (!std::isfinite(DeltaDegrees)) {
			return;
		}

		mControlRotation.yaw += DeltaDegrees;
	}

	void USpringArmComponent::AddControlPitchInput(float DeltaDegrees) {
		if (!std::isfinite(DeltaDegrees)) {
			return;
		}

		mControlRotation.pitch = ClampPitch(mControlRotation.pitch + DeltaDegrees);
	}

	float USpringArmComponent::GetCurrentArmLength() const {
		return mCurrentArmLength;
	}

	FQuat USpringArmComponent::ResolveDesiredRotation() const {
		if (!mUsePawnControlRotation) {
			return GetTransform().mRotation;
		}

		if (const Engine::UWorld* World{GetWorld()}) {
			if (const Engine::APlayerController* Controller{World->GetFirstPlayerController()}) {
				if (Controller->GetPawn() == GetOwner() && Controller->ShouldUseMouseLook()) {
					return FQuat{Controller->GetControlRotation()};
				}
			}
		}

		return FQuat{mControlRotation};
	}

}
