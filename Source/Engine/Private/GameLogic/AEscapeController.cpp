#include "Engine/GameLogic/AEscapeController.h"
#include "Core/Input.h"
#include "Engine/ACharacter.h"
#include "Engine/APawn.h"
#include "Engine/Component/UCharacterMovementComponent.h"
#include "Engine/Component/USpringArmComponent.h"
#include "Engine/GameLogic/AEscapeCheckpoint.h"

#include <cmath>

namespace Engine {

	AEscapeController::AEscapeController() = default;

	AEscapeController::~AEscapeController() = default;

	void AEscapeController::BeginPlay() {
		Engine::APlayerController::BeginPlay();

		mSpawnedPawn = {};
		mActiveCheckpoint = {};
		CaptureSpawnIfPawnChanged();
	}

	void AEscapeController::Tick(float DeltaTime) {
		Engine::APlayerController::Tick(DeltaTime);

		CaptureSpawnIfPawnChanged();

		const Engine::APawn* Pawn{GetPawn()};

		if (Pawn != nullptr && Pawn->GetActorTransform().mLocation.z < mRespawnZ) {
			RespawnPawn();
		}
	}

	void AEscapeController::Input(const Core::FInput& Input, float DeltaTime) {
		Engine::APlayerController::Input(Input, DeltaTime);

		if (Input.WasPressed(Core::EKey::Backspace, Core::EInputRoute::Game)) {
			RespawnPawn();
		}
	}

	void AEscapeController::EndPlay() {
		mSpawnedPawn = {};
		mActiveCheckpoint = {};
		Engine::APlayerController::EndPlay();
	}

	bool AEscapeController::RespawnPawn() {
		CaptureSpawnIfPawnChanged();

		Engine::APawn* Pawn{GetPawn()};

		if (Pawn == nullptr) {
			return false;
		}

		Engine::ACharacter* Character{GetCharacter()};

		if (Character != nullptr) {
			if (Engine::UCharacterMovementComponent* Movement{Character->GetCharacterMovement()}) {
				Movement->StopMovementImmediately();
			}
		}

		FTransform RespawnTransform{ResolveRespawnTransform()};
		RespawnTransform.mScale = Pawn->GetActorTransform().mScale;
		Pawn->SetActorTransform(RespawnTransform);

		if (Character != nullptr) {
			if (Engine::USpringArmComponent* Boom{Character->GetCameraBoom()}) {
				// 카메라를 부활 방향 뒤로 돌리고, 카메라 지연 때문에 맵을 가로질러 따라오지 않도록 즉시 붙임
				const FRotator Current{Boom->GetControlRotation()};
				Boom->SetControlRotation(FRotator{Current.pitch, FRotator{RespawnTransform.mRotation}.yaw, 0.0f});
				Boom->UpdateDesiredArmLocation(0.0f);
			}
		}

		return true;
	}

	bool AEscapeController::ActivateCheckpoint(Engine::AEscapeCheckpoint* Checkpoint) {
		if (Checkpoint == nullptr || Checkpoint->IsPendingDestroy() || !Checkpoint->IsCheckpointEnabled()) {
			return false;
		}

		const Engine::AEscapeCheckpoint* Current{GetActiveCheckpoint()};

		if (Current == Checkpoint) {
			return true;
		}

		if (Current != nullptr && Checkpoint->GetOrder() < Current->GetOrder()) {
			return false;
		}

		mActiveCheckpoint = Checkpoint;

		return true;
	}

	Engine::AEscapeCheckpoint* AEscapeController::GetActiveCheckpoint() const {
		Engine::AEscapeCheckpoint* Checkpoint{mActiveCheckpoint.Get()};

		return Checkpoint != nullptr && !Checkpoint->IsPendingDestroy() ? Checkpoint : nullptr;
	}

	float AEscapeController::GetRespawnZ() const {
		return mRespawnZ;
	}

	bool AEscapeController::SetRespawnZ(float Z) {
		if (!std::isfinite(Z)) {
			return false;
		}

		mRespawnZ = Z;

		return true;
	}

	FTransform AEscapeController::ResolveRespawnTransform() const {
		if (const Engine::AEscapeCheckpoint* Checkpoint{GetActiveCheckpoint()}) {
			return Checkpoint->GetRespawnTransform();
		}

		return mSpawnTransform;
	}

	void AEscapeController::CaptureSpawnIfPawnChanged() {
		Engine::APawn* Pawn{GetPawn()};

		if (Pawn == nullptr || Pawn == mSpawnedPawn.Get()) {
			return;
		}

		// GameMode가 PlayerStart에 배치한 뒤 빙의하므로, 처음 확인한 위치를 시작 위치로 사용
		mSpawnedPawn = Pawn;
		mSpawnTransform = Pawn->GetActorTransform();
	}

}
