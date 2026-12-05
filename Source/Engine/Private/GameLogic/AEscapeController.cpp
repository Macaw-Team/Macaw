#include "Engine/GameLogic/AEscapeController.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "Core/Math/FVector.h"
#include "Engine/ACharacter.h"
#include "Engine/APawn.h"
#include "Engine/Component/UCharacterMovementComponent.h"
#include "Engine/Component/USpringArmComponent.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>

namespace Engine {

	namespace {

		// 기억해 둘 최근 안전한 칸 수
		constexpr Uint32 MaxSafeCells{8};

		// 부활할 때 바닥에 끼지 않도록 기록한 높이에 더 띄우는 높이(m)
		constexpr float RespawnLift{0.1f};

	}

	AEscapeController::AEscapeController() = default;

	AEscapeController::~AEscapeController() = default;

	void AEscapeController::BeginPlay() {
		Engine::APlayerController::BeginPlay();

		mSpawnedPawn = {};
		mGrid = {};
		mSafeCells.clear();
		CaptureSpawnIfPawnChanged();
	}

	void AEscapeController::Tick(float DeltaTime) {
		Engine::APlayerController::Tick(DeltaTime);

		CaptureSpawnIfPawnChanged();
		RecordSafeCell();

		const Engine::APawn* Pawn{GetPawn()};

		if (Pawn != nullptr && Pawn->GetActorTransform().mLocation.z < mRespawnZ) {
			RespawnPawn();
		}
	}

	void AEscapeController::EndPlay() {
		mSpawnedPawn = {};
		mGrid = {};
		mSafeCells.clear();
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

	FTransform AEscapeController::ResolveRespawnTransform() {
		Engine::AEscapeGrid* Grid{ResolveGrid()};

		if (Grid == nullptr) {
			return mSpawnTransform;
		}

		// 최신 칸부터 보고, 그사이 명령이 놓이는 등 안전하지 않게 된 칸은 버림
		for (size_t Index{mSafeCells.size()}; Index > 0; --Index) {
			const FSafeCell Safe{mSafeCells[Index - 1]};

			if (!IsSafeCell(*Grid, Safe.mCell)) {
				mSafeCells.erase(mSafeCells.begin() + (Index - 1));
				continue;
			}

			const FTransform Candidate{MakeRespawnTransform(*Grid, Safe.mCell, Safe.mHeightAboveFloor, Safe.mYaw)};

			// Respawn Z는 용암처럼 올라올 수 있다. 그보다 낮은 칸에서 부활하면 곧바로 다시 부활하게 된다
			if (Candidate.mLocation.z > mRespawnZ) {
				return Candidate;
			}
		}

		if (mSpawnTransform.mLocation.z > mRespawnZ) {
			return mSpawnTransform;
		}

		return ResolveHighestRespawnTransform(*Grid);
	}

	FTransform AEscapeController::MakeRespawnTransform(const Engine::AEscapeGrid& Grid, const Engine::FEscapeCellIndex& Cell, float HeightAboveFloor, float Yaw) const {
		// 발 위치가 아니라 칸 중심. 가장자리에서 미끄러져 떨어졌어도 칸 한가운데로 돌아옴
		const FVector Floor{Grid.GetCellCenter(Cell)};

		return FTransform{FVector{Floor.x, Floor.y, Floor.z + HeightAboveFloor + RespawnLift}, FQuat{FRotator{0.0f, Yaw, 0.0f}}, FVector{1.0f, 1.0f, 1.0f}};
	}

	FTransform AEscapeController::ResolveHighestRespawnTransform(const Engine::AEscapeGrid& Grid) const {
		const Engine::ACharacter* Character{GetCharacter()};
		const Engine::UCapsuleComponent* Capsule{Character != nullptr ? Character->GetCapsuleComponent() : nullptr};
		const float HeightAboveFloor{Capsule != nullptr ? Capsule->GetScaledCapsuleHalfHeight().GetBase() : 0.0f};
		const float Yaw{FRotator{mSpawnTransform.mRotation}.yaw};

		FTransform Highest{mSpawnTransform};

		for (Int32 Z{}; Z < Grid.GetGridDepth(); ++Z) {
			for (Int32 Y{}; Y < Grid.GetGridHeight(); ++Y) {
				for (Int32 X{}; X < Grid.GetGridWidth(); ++X) {
					const Engine::FEscapeCellIndex Cell{X, Y, Z};

					if (!IsSafeCell(Grid, Cell)) {
						continue;
					}

					const FTransform Candidate{MakeRespawnTransform(Grid, Cell, HeightAboveFloor, Yaw)};

					if (Candidate.mLocation.z > Highest.mLocation.z) {
						Highest = Candidate;
					}
				}
			}
		}

		return Highest;
	}

	void AEscapeController::RecordSafeCell() {
		const Engine::ACharacter* Character{GetCharacter()};
		const Engine::UCharacterMovementComponent* Movement{Character != nullptr ? Character->GetCharacterMovement() : nullptr};

		if (Movement == nullptr || !Movement->IsMovingOnGround()) {
			return;
		}

		Engine::AEscapeGrid* Grid{ResolveGrid()};

		if (Grid == nullptr) {
			return;
		}

		const FTransform& Transform{Character->GetActorTransform()};
		Engine::FEscapeCellIndex Cell{};

		// 폰 위치는 캡슐 중심이라, 서 있는 칸은 칸 판정과 같은 방식으로 바닥 쪽에서 찾음
		if (!Grid->WorldToCell(Transform.mLocation, Cell)) {
			return;
		}

		// 캡슐 중심이 칸 높이를 넘으면 위 칸으로 잡힐 수 있으므로 아래 칸들까지 바닥을 찾음
		for (Int32 Down{}; Down < 3 && !IsSafeCell(*Grid, Cell); ++Down) {
			const Engine::FEscapeGridCell* Data{Grid->GetCell(Cell)};

			if (Data != nullptr && (Data->mWalkable || Data->mSolid)) {
				// 바닥은 있지만 흐름·명령이 있는 칸이면 기록하지 않음
				return;
			}

			--Cell.mZ;
		}

		if (!IsSafeCell(*Grid, Cell)) {
			return;
		}

		const float HeightAboveFloor{Transform.mLocation.z - Grid->GetFloorHeight(Cell, Transform.mLocation.x, Transform.mLocation.y)};
		const FSafeCell Safe{Cell, std::max(HeightAboveFloor, 0.0f), FRotator{Transform.mRotation}.yaw};

		// 같은 칸에 머무는 동안은 높이·방향만 갱신
		if (!mSafeCells.empty() && mSafeCells.back().mCell == Cell) {
			mSafeCells.back() = Safe;
			return;
		}

		if (mSafeCells.size() >= MaxSafeCells) {
			mSafeCells.erase(mSafeCells.begin());
		}

		mSafeCells.push_back(Safe);
	}

	bool AEscapeController::IsSafeCell(const Engine::AEscapeGrid& Grid, const Engine::FEscapeCellIndex& Cell) const {
		const Engine::FEscapeGridCell* Data{Grid.GetCell(Cell)};

		return Data != nullptr && Data->mWalkable && !Data->mSolid && Data->mCommand == Engine::EEscapeCommand::None && Data->mFlow.IsNearlyZero();
	}

	Engine::AEscapeGrid* AEscapeController::ResolveGrid() {
		Engine::AEscapeGrid* Grid{mGrid.Get()};

		if (Grid == nullptr || Grid->IsPendingDestroy()) {
			Grid = Engine::AEscapeGrid::Find(GetWorld());
			mGrid = Grid;
		}

		return Grid != nullptr && !Grid->IsPendingDestroy() && Grid->HasCells() ? Grid : nullptr;
	}

	void AEscapeController::CaptureSpawnIfPawnChanged() {
		Engine::APawn* Pawn{GetPawn()};

		if (Pawn == nullptr || Pawn == mSpawnedPawn.Get()) {
			return;
		}

		// GameMode가 PlayerStart에 배치한 뒤 빙의하므로, 처음 확인한 위치를 시작 위치로 사용.
		// 폰이 바뀌면 이전 폰이 밟은 칸 기록은 버림
		mSpawnedPawn = Pawn;
		mSpawnTransform = Pawn->GetActorTransform();
		mSafeCells.clear();
	}

}
