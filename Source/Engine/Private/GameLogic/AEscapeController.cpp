#include "Engine/GameLogic/AEscapeController.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "Core/Math/FVector.h"
#include "Engine/ACharacter.h"
#include "Engine/APawn.h"
#include "Engine/Component/UCharacterMovementComponent.h"
#include "Engine/Component/USpringArmComponent.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/MenuButtonSounds.h"
#include "Engine/Week15/UStageFailSubsystem.h"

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
			// 목숨 시스템이 맵 밖 낙하를 맡으면 순간이동하지 않는다
			Engine::UStageFailSubsystem* StageFail{GetWorld() != nullptr ? GetWorld()->GetSubsystem<Engine::UStageFailSubsystem>() : nullptr};

			if (StageFail == nullptr || !StageFail->HandleOffMapFall()) {
				RespawnPawn();
			}
		}
	}

	bool AEscapeController::TryResolveReviveTransform(float MinFloorZ, FTransform& OutTransform) {
		// Respawn Z 를 잠시 바꿔 "바닥이 MinFloorZ 이상인 칸"만 고르게 한 뒤 되돌린다
		const float SavedRespawnZ{mRespawnZ};
		mRespawnZ = MinFloorZ - std::max(mRespawnClearance, 0.0f);
		bool Found{true};
		OutTransform = ResolveRespawnTransform(&Found);
		mRespawnZ = SavedRespawnZ;

		return Found;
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

		Engine::PlayWeek15Sound(GetWorld(), Engine::Week15Sound::PlayerRespawn, 0.7f);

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

	FTransform AEscapeController::ResolveRespawnTransform(bool* OutFound) {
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

			// Respawn Z는 용암처럼 올라올 수 있다. 캡슐 중심이 아니라 바닥으로 비교해야 발이 잠긴 칸에서 부활하지 않는다
			if (IsFloorAboveRespawnZ(Grid->GetCellCenter(Safe.mCell).z)) {
				return MakeRespawnTransform(*Grid, Safe.mCell, Safe.mHeightAboveFloor, Safe.mYaw);
			}
		}

		if (IsFloorAboveRespawnZ(mSpawnTransform.mLocation.z - GetPawnHalfHeight())) {
			return mSpawnTransform;
		}

		// 최근 칸이 모두 잠겼으면 마지막으로 밟은 칸(없으면 떨어진 곳) 가까이에서 찾음. 가장 높은 칸은 출구일 수 있어 먼저 고르지 않음
		FVector Reference{mSpawnTransform.mLocation};

		if (!mSafeCells.empty()) {
			Reference = Grid->GetCellCenter(mSafeCells.back().mCell);
		} else if (const Engine::APawn* Pawn{GetPawn()}) {
			Reference = Pawn->GetActorTransform().mLocation;
		}

		return ResolveNearestRespawnTransform(*Grid, Reference, OutFound);
	}

	bool AEscapeController::IsFloorAboveRespawnZ(float FloorZ) const {
		return FloorZ >= mRespawnZ + std::max(mRespawnClearance, 0.0f);
	}

	float AEscapeController::GetPawnHalfHeight() const {
		const Engine::ACharacter* Character{GetCharacter()};
		const Engine::UCapsuleComponent* Capsule{Character != nullptr ? Character->GetCapsuleComponent() : nullptr};

		return Capsule != nullptr ? Capsule->GetScaledCapsuleHalfHeight().GetBase() : 0.0f;
	}

	FTransform AEscapeController::MakeRespawnTransform(const Engine::AEscapeGrid& Grid, const Engine::FEscapeCellIndex& Cell, float HeightAboveFloor, float Yaw) const {
		// 발 위치가 아니라 칸 중심. 가장자리에서 미끄러져 떨어졌어도 칸 한가운데로 돌아옴
		const FVector Floor{Grid.GetCellCenter(Cell)};

		return FTransform{FVector{Floor.x, Floor.y, Floor.z + HeightAboveFloor + RespawnLift}, FQuat{FRotator{0.0f, Yaw, 0.0f}}, FVector{1.0f, 1.0f, 1.0f}};
	}

	FTransform AEscapeController::ResolveNearestRespawnTransform(const Engine::AEscapeGrid& Grid, const FVector& Reference, bool* OutFound) const {
		const float HeightAboveFloor{GetPawnHalfHeight()};
		const float Yaw{FRotator{mSpawnTransform.mRotation}.yaw};

		FTransform Highest{mSpawnTransform};
		FTransform Nearest{};
		bool FoundNearest{};
		float NearestDistanceSquared{};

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

					if (!IsFloorAboveRespawnZ(Grid.GetCellCenter(Cell).z)) {
						continue;
					}

					const FVector Offset{Candidate.mLocation - Reference};
					const float DistanceSquared{Offset.x * Offset.x + Offset.y * Offset.y + Offset.z * Offset.z};

					if (!FoundNearest || DistanceSquared < NearestDistanceSquared) {
						Nearest = Candidate;
						NearestDistanceSquared = DistanceSquared;
						FoundNearest = true;
					}
				}
			}
		}

		if (OutFound != nullptr) {
			*OutFound = FoundNearest;
		}

		return FoundNearest ? Nearest : Highest;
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
