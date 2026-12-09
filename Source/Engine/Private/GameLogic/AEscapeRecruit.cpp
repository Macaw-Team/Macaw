#include "Engine/GameLogic/AEscapeRecruit.h"
#include "Core/Log/Log.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FTransform.h"
#include "Core/Math/FVector.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/Component/USkeletalMeshComponent.h"
#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/MenuButtonSounds.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Engine {

	namespace {
		// 액터 위치가 바닥에 딱 붙어 있어도 아래층 칸으로 잡히지 않게 칸을 찾을 때 올려 보는 높이(m)
		constexpr float CellProbeHeight{0.1f};
		constexpr float SnapTolerance{0.001f};
		// 이보다 빠르게 움직이면 걷는 동작(m/s)
		constexpr float WalkMotionSpeed{0.2f};
	}

	AEscapeRecruit::AEscapeRecruit() = default;

	AEscapeRecruit::~AEscapeRecruit() = default;

	bool AEscapeRecruit::InitializeDefaultComponents() {
		if (!GetComponents().empty()) {
			return false;
		}

		// 액터 위치가 발. 군중 사람도 발 위치에 같은 메시를 그리므로 그대로 붙임
		auto Mesh{CoreUObject::NewObject<Engine::USkeletalMeshComponent>()};
		Mesh->SetName("Mesh");
		Mesh->SetCollisionEnabled(false);
		Engine::USkeletalMeshComponent* MeshPtr{Mesh.get()};

		if (!AddComponent(std::move(Mesh))) {
			return false;
		}

		mMesh = MeshPtr;
		ApplyMeshAssets();

		return true;
	}

	void AEscapeRecruit::BeginPlay() {
		Engine::AActor::BeginPlay();

		mHasCell = false;
		mJoined = false;
		mAgentTag = 0;
		mAgentFound = false;
		mWalkingMotion = false;
		mOutcome = Engine::ECrowdTagOutcome::None;
		SnapToGrid();
		ApplyMeshAssets();

		// 새 판이 시작되면 이 VIP는 아직 구하지 못한 상태
		if (mVipSlot >= 0) {
			const Engine::UWorld* World{GetWorld()};
			const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};

			if (Engine::UVipRecordSubsystem* Records{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UVipRecordSubsystem>() : nullptr}) {
				Records->BeginRunVip(World, mVipSlot);
			}
		}
	}

	void AEscapeRecruit::Tick(float DeltaTime) {
		Engine::AActor::Tick(DeltaTime);

		// 합류한 뒤에는 군중 속 자기 사람을 따라감. 그 사람이 사라지면(출구 도착 또는 낙하) 같이 사라짐
		if (mJoined) {
			if (!FollowAgent()) {
				// 사라진 이유(출구 도착/추락)를 군중에서 받아 기록함. 군중이 지워져 이유를 모르면 기록하지 않음
				Engine::UWorld* World{GetWorld()};
				const Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};
				mOutcome = Crowd != nullptr ? Crowd->FindTagOutcome(mAgentTag) : Engine::ECrowdTagOutcome::None;

				if (mOutcome == Engine::ECrowdTagOutcome::Arrived) {
					ReportVipStatus(Engine::EVipStatus::Saved);
					Engine::PlayWeek15Sound(World, Engine::Week15Sound::VipRescue, 0.8f);
				} else if (mOutcome == Engine::ECrowdTagOutcome::Fell) {
					ReportVipStatus(Engine::EVipStatus::Dead);
					Engine::PlayWeek15Sound(World, Engine::Week15Sound::VipFall, 0.8f);
				}

				UE_LOG(LogTemp, Log, "EscapeRecruit: {} left the crowd.", GetName());
				mOnRecruitLeft.Broadcast(this);
				Destroy();
			}

			return;
		}

		if (!mEnabled) {
			return;
		}

		// 격자는 자기 BeginPlay 에서 칸을 만드므로 칸이 생긴 뒤에 서 있는 칸을 찾음
		if (!mHasCell && !ResolveCell()) {
			return;
		}

		Engine::UWorld* World{GetWorld()};
		const Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};

		if (Crowd == nullptr || !Crowd->IsRunning()) {
			return;
		}

		// 군중이 이 칸에 들어오면 그 사람의 진행 방향으로 합류
		Engine::ECrowdHeading Heading{};

		if (Crowd->FindHeadingInCell(mCell.mX, mCell.mY, mCell.mZ, Heading)) {
			Join(Heading);
		}
	}

	void AEscapeRecruit::EndPlay() {
		mHasCell = false;

		Engine::AActor::EndPlay();
	}

	bool AEscapeRecruit::Join(Engine::ECrowdHeading Heading) {
		if (mJoined || !mEnabled) {
			return false;
		}

		Engine::UWorld* World{GetWorld()};
		Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};

		if (Crowd == nullptr) {
			return false;
		}

		// 반경 0: 이 액터가 선 칸에서만 생김. 생긴 사람은 지나가던 무리와 같은 방향으로 걸어 자연스럽게 섞임.
		// 표식을 붙여 BAT 군중 그리기에서 빼고, 이 액터가 그 사람을 찾아 대신 그림
		const Uint32 Tag{Crowd->AllocateAgentTag()};
		Core::FString Message{};

		if (!Crowd->AddSpawn(GetActorLocation(), 0.0f, 1, Heading, Message, Tag)) {
			UE_LOG(LogTemp, Warning, "EscapeRecruit: {} could not join the crowd. {}", GetName(), Message);
			// 다음 프레임에 또 시도하지 않도록 끔
			mEnabled = false;

			return false;
		}

		mJoined = true;
		mAgentTag = Tag;
		mAgentFound = false;
		Engine::PlayWeek15Sound(World, Engine::Week15Sound::VipJoin, 0.8f);
		UE_LOG(LogTemp, Log, "EscapeRecruit: {} joined the crowd.", GetName());
		mOnRecruitJoined.Broadcast(this);

		return true;
	}

	bool AEscapeRecruit::FollowAgent() {
		Engine::UWorld* World{GetWorld()};
		const Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};

		if (Crowd == nullptr) {
			return false;
		}

		Engine::FCrowdAgentSnapshot Agent{};

		if (!Crowd->FindTaggedAgent(mAgentTag, Agent)) {
			// 초당 생성 인원 때문에 아직 안 생겼으면 그 자리에 서서 기다림
			return !mAgentFound && Crowd->IsTagPending(mAgentTag);
		}

		mAgentFound = true;
		// BAT 군중과 같은 방식(위 축으로 yaw 라디안 회전)으로 돌려 군중 사이에서 방향이 어긋나지 않게 함
		const FVector Scale{GetActorTransform().mScale};
		// MeshRotation 보정(누운 모델 세우기 등)을 함께 적용
		const float FacingYawDegrees{Agent.mYaw * 180.0f / 3.14159265358979323846f};
		SetActorTransform(FTransform{FVector{Agent.mX, Agent.mY, Agent.mZ}, MakeActorRotation(FacingYawDegrees), Scale});
		PlayMotion(Agent.mState != Engine::ECrowdAgentState::Blocked && Agent.mSpeed > WalkMotionSpeed);

		return true;
	}

	void AEscapeRecruit::PlayMotion(bool Walking) {
		if (Walking == mWalkingMotion) {
			return;
		}

		mWalkingMotion = Walking;

		if (Engine::USkeletalMeshComponent* Mesh{GetMesh()}) {
			Mesh->SetLooping(true);
			Mesh->SetAnimationPath(Walking ? mWalkAnimationPath : mIdleAnimationPath);
		}
	}

	bool AEscapeRecruit::HasJoined() const {
		return mJoined;
	}

	Uint32 AEscapeRecruit::GetAgentTag() const {
		return mAgentTag;
	}

	Engine::AEscapeRecruit::FRecruitDelegate& AEscapeRecruit::GetOnRecruitJoined() {
		return mOnRecruitJoined;
	}

	Engine::AEscapeRecruit::FRecruitDelegate& AEscapeRecruit::GetOnRecruitLeft() {
		return mOnRecruitLeft;
	}

	const Core::FString& AEscapeRecruit::GetMeshPath() const {
		return mMeshPath;
	}

	bool AEscapeRecruit::SetMeshPath(const Core::FString& Path) {
		mMeshPath = Path;
		ApplyMeshAssets();

		return true;
	}

	const Core::FString& AEscapeRecruit::GetSkeletonPath() const {
		return mSkeletonPath;
	}

	bool AEscapeRecruit::SetSkeletonPath(const Core::FString& Path) {
		mSkeletonPath = Path;
		ApplyMeshAssets();

		return true;
	}

	const Core::FString& AEscapeRecruit::GetIdleAnimationPath() const {
		return mIdleAnimationPath;
	}

	bool AEscapeRecruit::SetIdleAnimationPath(const Core::FString& Path) {
		mIdleAnimationPath = Path;
		ApplyMeshAssets();

		return true;
	}

	const Core::FString& AEscapeRecruit::GetWalkAnimationPath() const {
		return mWalkAnimationPath;
	}

	bool AEscapeRecruit::SetWalkAnimationPath(const Core::FString& Path) {
		mWalkAnimationPath = Path;
		ApplyMeshAssets();

		return true;
	}

	const Core::FString& AEscapeRecruit::GetMaterialPath() const {
		return mMaterialPath;
	}

	bool AEscapeRecruit::SetMaterialPath(const Core::FString& Path) {
		mMaterialPath = Path;
		ApplyMeshAssets();

		return true;
	}

	const FRotator& AEscapeRecruit::GetMeshRotation() const {
		return mMeshRotation;
	}

	bool AEscapeRecruit::SetMeshRotation(const FRotator& Rotation) {
		if (!std::isfinite(Rotation.pitch) || !std::isfinite(Rotation.yaw) || !std::isfinite(Rotation.roll)) {
			return false;
		}

		// 이전 보정의 Yaw 를 빼야 바라보는 방향이 남음
		const float FacingYaw{FRotator{GetActorTransform().mRotation}.yaw - mMeshRotation.yaw};
		mMeshRotation = Rotation;

		if (!mJoined) {
			mSnapping = true;
			FTransform Transform{GetActorTransform()};
			Transform.mRotation = MakeActorRotation(FacingYaw);
			SetActorTransform(Transform);
			mSnapping = false;
		}

		return true;
	}

	FQuat AEscapeRecruit::MakeActorRotation(float FacingYawDegrees) const {
		// 오일러 순서상 Roll·Pitch 가 먼저 모델 자체를 세우고, 그 뒤 Yaw 로 바라보는 방향을 돌림
		return FQuat{FRotator{mMeshRotation.pitch, FacingYawDegrees + mMeshRotation.yaw, mMeshRotation.roll}};
	}

	void AEscapeRecruit::ApplyMeshRotation() {
		if (mJoined || mSnapping) {
			return;
		}

		const FRotator Current{GetActorTransform().mRotation};

		if (std::abs(Current.pitch - mMeshRotation.pitch) <= 0.01f && std::abs(Current.roll - mMeshRotation.roll) <= 0.01f) {
			return;
		}

		mSnapping = true;
		FTransform Transform{GetActorTransform()};
		Transform.mRotation = MakeActorRotation(Current.yaw - mMeshRotation.yaw);
		SetActorTransform(Transform);
		mSnapping = false;
	}

	bool AEscapeRecruit::IsSnapToGrid() const {
		return mSnapToGrid;
	}

	bool AEscapeRecruit::SetSnapToGrid(bool Snap) {
		mSnapToGrid = Snap;
		SnapToGrid();

		return true;
	}

	bool AEscapeRecruit::IsRecruitEnabled() const {
		return mEnabled;
	}

	bool AEscapeRecruit::SetRecruitEnabled(bool Enabled) {
		mEnabled = Enabled;

		return true;
	}

	Engine::ECrowdTagOutcome AEscapeRecruit::GetOutcome() const {
		return mOutcome;
	}

	Int32 AEscapeRecruit::GetVipSlot() const {
		return mVipSlot;
	}

	bool AEscapeRecruit::SetVipSlot(Int32 Slot) {
		mVipSlot = std::max(Slot, -1);

		return true;
	}

	void AEscapeRecruit::ReportVipStatus(Engine::EVipStatus Status) const {
		if (mVipSlot < 0) {
			return;
		}

		const Engine::UWorld* World{GetWorld()};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};

		if (Engine::UVipRecordSubsystem* Records{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UVipRecordSubsystem>() : nullptr}) {
			Records->ReportRunStatus(World, mVipSlot, Status);
		}
	}

	Engine::USkeletalMeshComponent* AEscapeRecruit::GetMesh() const {
		return mMesh.Get();
	}

	void AEscapeRecruit::OnWorldChanged(Engine::UWorld* PreviousWorld) {
		(void)PreviousWorld;

		SnapToGrid();
		ApplyMeshRotation();
		// 월드에 들어와야 에셋을 불러올 수 있으므로 여기서 다시 적용
		ApplyMeshAssets();
	}

	void AEscapeRecruit::OnActorTransformChanged(const FTransform& PreviousTransform) {
		(void)PreviousTransform;

		SnapToGrid();
		ApplyMeshRotation();
	}

	void AEscapeRecruit::SnapToGrid() {
		// 맞추는 중에 옮긴 것이 다시 이 함수를 부르므로 한 번만 돌게 막음. 합류한 뒤에는 군중을 따라 움직이므로 맞추지 않음
		if (!mSnapToGrid || mSnapping || mJoined) {
			return;
		}

		const Engine::AEscapeGrid* Grid{Engine::AEscapeGrid::Find(GetWorld())};

		if (Grid == nullptr || Grid->GetCellSize() <= 0.0f) {
			return;
		}

		// 칸 번호와 중심은 격자 원점과 칸 크기만으로 정해지므로 에디터(칸 배열이 없을 때)에서도 맞출 수 있음
		const float CellSize{Grid->GetCellSize()};
		const FVector& Origin{Grid->GetGridOrigin()};
		const FVector Location{GetActorLocation()};
		const float CellX{std::floor((Location.x - Origin.x) / CellSize)};
		const float CellY{std::floor((Location.y - Origin.y) / CellSize)};
		const FVector Snapped{Origin.x + (CellX + 0.5f) * CellSize, Origin.y + (CellY + 0.5f) * CellSize, Location.z};

		if (std::abs(Snapped.x - Location.x) <= SnapTolerance && std::abs(Snapped.y - Location.y) <= SnapTolerance) {
			return;
		}

		mSnapping = true;
		SetActorLocation(Snapped);
		mSnapping = false;
	}

	bool AEscapeRecruit::ResolveCell() {
		const Engine::AEscapeGrid* Grid{Engine::AEscapeGrid::Find(GetWorld())};

		if (Grid == nullptr || !Grid->HasCells()) {
			return false;
		}

		Engine::FEscapeCellIndex Cell{};

		if (!Grid->WorldToCell(GetActorLocation() + FVector{0.0f, 0.0f, CellProbeHeight}, Cell)) {
			UE_LOG(LogTemp, Warning, "EscapeRecruit: {} is outside the escape grid.", GetName());
			mEnabled = false;

			return false;
		}

		mCell = Cell;
		mHasCell = true;

		return true;
	}

	void AEscapeRecruit::ApplyMeshAssets() {
		Engine::USkeletalMeshComponent* Mesh{GetMesh()};

		if (Mesh == nullptr) {
			return;
		}

		Mesh->SetSkeletonPath(mSkeletonPath);
		Mesh->SetMeshPath(mMeshPath);
		// 메시를 바꾸면 덮어쓰기 머티리얼이 지워질 수 있으므로 메시 뒤에 적용
		Mesh->SetMaterialPath(mMaterialPath);
		Mesh->SetLooping(true);
		Mesh->SetAnimationPath(mWalkingMotion ? mWalkAnimationPath : mIdleAnimationPath);
	}

}
