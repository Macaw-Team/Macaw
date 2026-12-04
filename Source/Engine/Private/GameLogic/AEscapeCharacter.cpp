#include "Engine/GameLogic/AEscapeCharacter.h"
#include "Core/Input.h"
#include "Core/Literals/UnitLiterals.h"
#include "Core/Math/FRotator.h"
#include "Engine/Component/UCameraComponent.h"
#include "Engine/Component/UCharacterMovementComponent.h"
#include "Engine/Component/USpringArmComponent.h"

#include <algorithm>
#include <cmath>

using namespace Core::Literals;

namespace Engine {

	namespace {
		// 맵 전체 흐름이 보이도록 멀리 떨어진 카메라 거리(m)
		constexpr float EscapeCameraDistance{14.0f};
		constexpr float EscapeCameraTargetHeight{0.5f};
		constexpr float EscapeCameraLagSpeed{10.0f};

		constexpr float EscapeJogSpeed{8.0f};
		constexpr float EscapeSprintSpeed{13.0f};
		constexpr float EscapeCrouchSpeed{3.0f};

		// 스프링 암이 허용하는 피치 범위
		constexpr float SpringArmMinPitch{-65.0f};
		constexpr float SpringArmMaxPitch{50.0f};
	}

	AEscapeCharacter::AEscapeCharacter() {
		SetJogSpeed(EscapeJogSpeed);
		SetSprintSpeed(EscapeSprintSpeed);
		SetCrouchSpeed(EscapeCrouchSpeed);
		SetCameraDistance(EscapeCameraDistance);
		SetCameraTargetHeight(EscapeCameraTargetHeight);
	}

	AEscapeCharacter::~AEscapeCharacter() = default;

	bool AEscapeCharacter::InitializeDefaultComponents() {
		if (!Engine::ATestCharacter::InitializeDefaultComponents()) {
			return false;
		}

		ApplyEscapeMovementSettings();
		ApplyEscapeCameraSettings();

		return true;
	}

	void AEscapeCharacter::BeginPlay() {
		Engine::ATestCharacter::BeginPlay();

		ApplyEscapeMovementSettings();
		ApplyEscapeCameraSettings();

		if (Engine::USpringArmComponent* Boom{GetCameraBoom()}) {
			// 부모가 지정한 수평 시점 대신 높은 곳에서 내려다보는 시점으로 시작
			const FRotator Current{Boom->GetControlRotation()};
			Boom->SetControlRotation(FRotator{mCameraPitch, Current.yaw, 0.0f});
			Boom->UpdateDesiredArmLocation(0.0f);
		}
	}

	void AEscapeCharacter::Input(const Core::FInput& Input, float DeltaTime) {
		Engine::ATestCharacter::Input(Input, DeltaTime);

		ClampCameraPitch();
	}

	float AEscapeCharacter::GetCameraPitch() const {
		return mCameraPitch;
	}

	bool AEscapeCharacter::SetCameraPitch(float Pitch) {
		if (!std::isfinite(Pitch) || Pitch < SpringArmMinPitch || Pitch > SpringArmMaxPitch) {
			return false;
		}

		mCameraPitch = Pitch;

		return true;
	}

	float AEscapeCharacter::GetMinCameraPitch() const {
		return mMinCameraPitch;
	}

	bool AEscapeCharacter::SetMinCameraPitch(float Pitch) {
		if (!std::isfinite(Pitch) || Pitch < SpringArmMinPitch || Pitch > mMaxCameraPitch) {
			return false;
		}

		mMinCameraPitch = Pitch;

		return true;
	}

	float AEscapeCharacter::GetMaxCameraPitch() const {
		return mMaxCameraPitch;
	}

	bool AEscapeCharacter::SetMaxCameraPitch(float Pitch) {
		if (!std::isfinite(Pitch) || Pitch > SpringArmMaxPitch || Pitch < mMinCameraPitch) {
			return false;
		}

		mMaxCameraPitch = Pitch;

		return true;
	}

	float AEscapeCharacter::GetCameraFieldOfView() const {
		return mCameraFieldOfView;
	}

	bool AEscapeCharacter::SetCameraFieldOfView(float FieldOfViewDegrees) {
		if (!std::isfinite(FieldOfViewDegrees) || FieldOfViewDegrees <= 0.0f || FieldOfViewDegrees >= 180.0f) {
			return false;
		}

		mCameraFieldOfView = FieldOfViewDegrees;

		if (Engine::UCameraComponent* Camera{GetFollowCamera()}) {
			Camera->SetFieldOfView(mCameraFieldOfView * 1_deg);
		}

		return true;
	}

	float AEscapeCharacter::GetTurnRate() const {
		return mTurnRate;
	}

	bool AEscapeCharacter::SetTurnRate(float RateDegreesPerSecond) {
		if (!std::isfinite(RateDegreesPerSecond) || RateDegreesPerSecond <= 0.0f) {
			return false;
		}

		mTurnRate = RateDegreesPerSecond;

		if (Engine::UCharacterMovementComponent* Movement{GetCharacterMovement()}) {
			Movement->SetRotationRateYaw(mTurnRate);
		}

		return true;
	}

	float AEscapeCharacter::GetAcceleration() const {
		return mAcceleration;
	}

	bool AEscapeCharacter::SetAcceleration(float Acceleration) {
		if (!std::isfinite(Acceleration) || Acceleration <= 0.0f) {
			return false;
		}

		mAcceleration = Acceleration;

		if (Engine::UCharacterMovementComponent* Movement{GetCharacterMovement()}) {
			Movement->SetMaxAcceleration(mAcceleration);
			Movement->SetBrakingDecelerationWalking(mAcceleration);
		}

		return true;
	}

	void AEscapeCharacter::ApplyEscapeMovementSettings() {
		Engine::UCharacterMovementComponent* Movement{GetCharacterMovement()};

		if (Movement == nullptr) {
			return;
		}

		// 입력에 즉각 반응하도록 가속/감속과 회전 속도를 크게 설정
		Movement->SetMaxWalkSpeed(GetJogSpeed());
		Movement->SetMaxAcceleration(mAcceleration);
		Movement->SetBrakingDecelerationWalking(mAcceleration);
		Movement->SetRotationRateYaw(mTurnRate);
		Movement->SetOrientRotationToMovement(true);
	}

	void AEscapeCharacter::ApplyEscapeCameraSettings() {
		if (Engine::USpringArmComponent* Boom{GetCameraBoom()}) {
			Boom->SetTargetArmLength(GetCameraDistance());
			Boom->SetTargetOffset({0.0f, 0.0f, GetCameraTargetHeight()});
			// 멀리 있는 카메라가 지형에 막혀 끌려오지 않도록 충돌 검사를 끄고, 빠른 이동에 맞춰 부드럽게 따라가게 함
			Boom->SetDoCollisionTest(false);
			Boom->SetCameraLagEnabled(true);
			Boom->SetCameraLagSpeed(EscapeCameraLagSpeed);
		}

		if (Engine::UCameraComponent* Camera{GetFollowCamera()}) {
			Camera->SetUseFieldOfView(true);
			Camera->SetFieldOfView(mCameraFieldOfView * 1_deg);
		}
	}

	void AEscapeCharacter::ClampCameraPitch() {
		Engine::USpringArmComponent* Boom{GetCameraBoom()};

		if (Boom == nullptr) {
			return;
		}

		const FRotator Current{Boom->GetControlRotation()};
		const float ClampedPitch{std::clamp(Current.pitch, mMinCameraPitch, mMaxCameraPitch)};

		if (ClampedPitch != Current.pitch) {
			Boom->SetControlRotation(FRotator{ClampedPitch, Current.yaw, Current.roll});
		}
	}

}
