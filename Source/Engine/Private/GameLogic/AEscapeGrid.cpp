#include "Engine/GameLogic/AEscapeGrid.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRay.h"
#include "Core/Math/FRotator.h"
#include "Core/Math/FTransform.h"
#include "Engine/APawn.h"
#include "Engine/Component/UParticleSystemComponent.h"
#include "Engine/Component/UShapeComponent.h"
#include "Engine/Component/USceneComponent.h"
#include "Engine/FWorldHit.h"
#include "Engine/MeshPicking.h"
#include "Engine/GameLogic/AEscapeConveyor.h"
#include "Engine/GameLogic/UEscapeGridDebugComponent.h"
#include "Engine/ULevel.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <utility>

namespace Engine {

	namespace {
		// 크기가 0 이면 파티클 행렬의 역행렬이 없어 그려지지 않으므로 등장 연출은 아주 작은 크기에서 시작
		constexpr float MinArrowScale{0.01f};
	}

	AEscapeGrid::AEscapeGrid() = default;

	AEscapeGrid::~AEscapeGrid() = default;

	bool AEscapeGrid::InitializeDefaultComponents() {
		if (!GetComponents().empty()) {
			return false;
		}

		auto Root{CoreUObject::NewObject<Engine::USceneComponent>()};
		Root->SetName("Root");
		Engine::USceneComponent* RootPtr{Root.get()};

		if (!AddComponent(std::move(Root))) {
			return false;
		}

		auto DebugGrid{CoreUObject::NewObject<Engine::UEscapeGridDebugComponent>()};
		DebugGrid->SetName("DebugGrid");
		Engine::UEscapeGridDebugComponent* DebugGridPtr{DebugGrid.get()};

		if (!AddComponent(std::move(DebugGrid))) {
			return false;
		}

		DebugGridPtr->SetAttachParent(RootPtr);

		return true;
	}

	void AEscapeGrid::BeginPlay() {
		Engine::AActor::BeginPlay();

		RebuildCells();
	}

	void AEscapeGrid::Tick(float DeltaTime) {
		Engine::AActor::Tick(DeltaTime);

		for (Engine::FEscapeArrowSlot& Slot : mArrowSlots) {
			if (!Slot.mInUse || Slot.mAppearElapsed >= mArrowAppearDuration) {
				continue;
			}

			Slot.mAppearElapsed = std::min(Slot.mAppearElapsed + DeltaTime, mArrowAppearDuration);
			ApplyArrowSlotTransform(Slot);
		}
	}

	void AEscapeGrid::EndPlay() {
		ClearCommands();
		mCells.clear();
		mArrowSlots.clear();

		Engine::AActor::EndPlay();
	}

	Engine::AEscapeGrid* AEscapeGrid::Find(const Engine::UWorld* World) {
		if (World == nullptr) {
			return nullptr;
		}

		for (const Engine::ULevel* Level : World->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				Engine::AEscapeGrid* Grid{CoreUObject::Cast<Engine::AEscapeGrid>(Actor.get())};

				if (Grid != nullptr && !Grid->IsPendingDestroy()) {
					return Grid;
				}
			}
		}

		return nullptr;
	}

	void AEscapeGrid::RebuildCells() {
		ClearCommands();

		mCells.clear();
		mCells.resize(static_cast<Index_t>(mGridWidth) * static_cast<Index_t>(mGridHeight));

		for (Int32 Y{}; Y < mGridHeight; ++Y) {
			for (Int32 X{}; X < mGridWidth; ++X) {
				ScanCell(X, Y, mCells[ToIndex(X, Y)]);
			}
		}

		ApplyConveyors();
	}

	void AEscapeGrid::ApplyConveyors() {
		const Engine::UWorld* World{GetWorld()};

		if (World == nullptr) {
			return;
		}

		for (const Engine::ULevel* Level : World->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				const Engine::AEscapeConveyor* Conveyor{CoreUObject::Cast<Engine::AEscapeConveyor>(Actor.get())};

				if (Conveyor == nullptr || Conveyor->IsPendingDestroy()) {
					continue;
				}

				const FVector Flow{Conveyor->GetFlowVelocity()};

				// 칸 중심이 판 위에 있는 칸만. 컨베이어가 겹치면 나중 것이 덮음
				for (Int32 Y{}; Y < mGridHeight; ++Y) {
					for (Int32 X{}; X < mGridWidth; ++X) {
						const FVector Center{mGridOrigin.x + (static_cast<float>(X) + 0.5f) * mCellSize, mGridOrigin.y + (static_cast<float>(Y) + 0.5f) * mCellSize, 0.0f};

						if (Conveyor->ContainsPoint(Center)) {
							mCells[ToIndex(X, Y)].mFlow = Flow;
						}
					}
				}
			}
		}
	}

	FVector AEscapeGrid::GetCellFlow(Int32 X, Int32 Y) const {
		const Engine::FEscapeGridCell* Cell{GetCell(X, Y)};

		return Cell != nullptr ? Cell->mFlow : FVector{};
	}

	FVector AEscapeGrid::GetFlowAt(const FVector& Location) const {
		Int32 X{};
		Int32 Y{};

		return WorldToCell(Location, X, Y) ? GetCellFlow(X, Y) : FVector{};
	}

	bool AEscapeGrid::HasCells() const {
		return !mCells.empty();
	}

	bool AEscapeGrid::IsValidCell(Int32 X, Int32 Y) const {
		return X >= 0 && Y >= 0 && X < mGridWidth && Y < mGridHeight && ToIndex(X, Y) < mCells.size();
	}

	const Engine::FEscapeGridCell* AEscapeGrid::GetCell(Int32 X, Int32 Y) const {
		return IsValidCell(X, Y) ? &mCells[ToIndex(X, Y)] : nullptr;
	}

	bool AEscapeGrid::WorldToCell(const FVector& Location, Int32& OutX, Int32& OutY) const {
		OutX = static_cast<Int32>(std::floor((Location.x - mGridOrigin.x) / mCellSize));
		OutY = static_cast<Int32>(std::floor((Location.y - mGridOrigin.y) / mCellSize));

		return IsValidCell(OutX, OutY);
	}

	FVector AEscapeGrid::GetCellCenter(Int32 X, Int32 Y) const {
		const Engine::FEscapeGridCell* Cell{GetCell(X, Y)};

		return FVector{mGridOrigin.x + (static_cast<float>(X) + 0.5f) * mCellSize, mGridOrigin.y + (static_cast<float>(Y) + 0.5f) * mCellSize, Cell != nullptr ? Cell->mHeight : 0.0f};
	}

	bool AEscapeGrid::FindBestCell(const FVector& FootLocation, float MaxDistance, Int32& OutX, Int32& OutY) const {
		if (!std::isfinite(MaxDistance) || MaxDistance < 0.0f || mCells.empty()) {
			return false;
		}

		const Int32 CenterX{static_cast<Int32>(std::floor((FootLocation.x - mGridOrigin.x) / mCellSize))};
		const Int32 CenterY{static_cast<Int32>(std::floor((FootLocation.y - mGridOrigin.y) / mCellSize))};
		const Int32 Radius{static_cast<Int32>(std::ceil(MaxDistance / mCellSize)) + 1};
		float BestDistanceSquared{MaxDistance * MaxDistance};
		bool Found{};

		for (Int32 Y{CenterY - Radius}; Y <= CenterY + Radius; ++Y) {
			for (Int32 X{CenterX - Radius}; X <= CenterX + Radius; ++X) {
				const Engine::FEscapeGridCell* Cell{GetCell(X, Y)};

				if (Cell == nullptr || !Cell->mWalkable || std::fabs(Cell->mHeight - FootLocation.z) > mMaxStepHeight) {
					continue;
				}

				const FVector Center{GetCellCenter(X, Y)};
				const float DX{Center.x - FootLocation.x};
				const float DY{Center.y - FootLocation.y};
				const float DistanceSquared{DX * DX + DY * DY};

				if (DistanceSquared <= BestDistanceSquared) {
					BestDistanceSquared = DistanceSquared;
					OutX = X;
					OutY = Y;
					Found = true;
				}
			}
		}

		return Found;
	}

	Engine::EEscapeCommand AEscapeGrid::GetCommand(Int32 X, Int32 Y) const {
		const Engine::FEscapeGridCell* Cell{GetCell(X, Y)};

		return Cell != nullptr ? Cell->mCommand : Engine::EEscapeCommand::None;
	}

	Engine::EEscapeDirection AEscapeGrid::GetCommandDirection(Int32 X, Int32 Y) const {
		const Engine::FEscapeGridCell* Cell{GetCell(X, Y)};

		return Cell != nullptr ? Cell->mDirection : Engine::EEscapeDirection::None;
	}

	bool AEscapeGrid::CanPlaceCommand(Int32 X, Int32 Y) const {
		const Engine::FEscapeGridCell* Cell{GetCell(X, Y)};

		if (Cell == nullptr || !Cell->mWalkable) {
			return false;
		}

		// 이미 명령이 있는 칸은 덮어쓰기이므로 개수 제한에 걸리지 않음
		return Cell->mCommand != Engine::EEscapeCommand::None || mMaxCommands <= 0 || mCommandCount < mMaxCommands;
	}

	bool AEscapeGrid::PlaceCommand(Int32 X, Int32 Y, Engine::EEscapeCommand Command, Engine::EEscapeDirection Direction) {
		if (!IsValidCommand(Command, Direction) || !CanPlaceCommand(X, Y)) {
			return false;
		}

		Engine::FEscapeGridCell& Cell{mCells[ToIndex(X, Y)]};

		if (Cell.mCommand == Engine::EEscapeCommand::None) {
			++mCommandCount;
		}

		Cell.mCommand = Command;
		Cell.mDirection = Engine::EscapeCommand::UsesDirection(Command) ? Direction : Engine::EEscapeDirection::None;

		if (IsValidArrowSlot(Cell.mArrowSlot)) {
			SetArrowSlotCommand(Cell.mArrowSlot, Command);
			SetArrowSlotDirection(Cell.mArrowSlot, Direction);
		} else {
			Cell.mArrowSlot = AcquireArrowSlot(X, Y, Command, Direction);
		}

		return true;
	}

	bool AEscapeGrid::RemoveCommand(Int32 X, Int32 Y) {
		if (!IsValidCell(X, Y)) {
			return false;
		}

		Engine::FEscapeGridCell& Cell{mCells[ToIndex(X, Y)]};

		if (Cell.mCommand == Engine::EEscapeCommand::None) {
			return false;
		}

		Cell.mCommand = Engine::EEscapeCommand::None;
		Cell.mDirection = Engine::EEscapeDirection::None;
		--mCommandCount;
		ReleaseArrowSlot(Cell.mArrowSlot);
		Cell.mArrowSlot = -1;

		return true;
	}

	void AEscapeGrid::ClearCommands() {
		CancelPreview();

		for (Engine::FEscapeGridCell& Cell : mCells) {
			Cell.mCommand = Engine::EEscapeCommand::None;
			Cell.mDirection = Engine::EEscapeDirection::None;
			ReleaseArrowSlot(Cell.mArrowSlot);
			Cell.mArrowSlot = -1;
		}

		mCommandCount = 0;
	}

	Int32 AEscapeGrid::GetCommandCount() const {
		return mCommandCount;
	}

	bool AEscapeGrid::BeginPreview(Int32 X, Int32 Y, Engine::EEscapeCommand Command, Engine::EEscapeDirection Direction) {
		CancelPreview();

		// 점프 계열 미리보기도 방향을 들고 있어, 미리보기 중 Turn 으로 바꾸면 그 방향을 그대로 씀
		if (Command == Engine::EEscapeCommand::None || Direction == Engine::EEscapeDirection::None || !CanPlaceCommand(X, Y)) {
			return false;
		}

		mPreviewSlot = AcquireArrowSlot(X, Y, Command, Direction);
		mPreviewCellX = X;
		mPreviewCellY = Y;

		return mPreviewSlot >= 0;
	}

	bool AEscapeGrid::HasPreview() const {
		return IsValidArrowSlot(mPreviewSlot);
	}

	Engine::EEscapeCommand AEscapeGrid::GetPreviewCommand() const {
		return HasPreview() ? mArrowSlots[static_cast<Index_t>(mPreviewSlot)].mCommand : Engine::EEscapeCommand::None;
	}

	void AEscapeGrid::SetPreviewCommand(Engine::EEscapeCommand Command) {
		if (HasPreview()) {
			SetArrowSlotCommand(mPreviewSlot, Command);
		}
	}

	Engine::EEscapeDirection AEscapeGrid::GetPreviewDirection() const {
		return HasPreview() ? mArrowSlots[static_cast<Index_t>(mPreviewSlot)].mDirection : Engine::EEscapeDirection::None;
	}

	void AEscapeGrid::SetPreviewDirection(Engine::EEscapeDirection Direction) {
		if (HasPreview()) {
			SetArrowSlotDirection(mPreviewSlot, Direction);
		}
	}

	bool AEscapeGrid::ConfirmPreview() {
		if (!HasPreview()) {
			return false;
		}

		const Int32 Slot{mPreviewSlot};
		const Engine::EEscapeCommand Command{mArrowSlots[static_cast<Index_t>(Slot)].mCommand};
		const Engine::EEscapeDirection Direction{mArrowSlots[static_cast<Index_t>(Slot)].mDirection};
		mPreviewSlot = -1;

		if (!IsValidCommand(Command, Direction) || !CanPlaceCommand(mPreviewCellX, mPreviewCellY)) {
			ReleaseArrowSlot(Slot);

			return false;
		}

		Engine::FEscapeGridCell& Cell{mCells[ToIndex(mPreviewCellX, mPreviewCellY)]};

		if (Cell.mCommand == Engine::EEscapeCommand::None) {
			++mCommandCount;
		}

		Cell.mCommand = Command;
		Cell.mDirection = Engine::EscapeCommand::UsesDirection(Command) ? Direction : Engine::EEscapeDirection::None;

		// 미리보기 슬롯을 그대로 이 칸의 파티클로 넘겨받아 다시 시작되며 깜빡이지 않게 함
		if (Cell.mArrowSlot != Slot) {
			ReleaseArrowSlot(Cell.mArrowSlot);
		}

		Cell.mArrowSlot = Slot;

		return true;
	}

	void AEscapeGrid::CancelPreview() {
		ReleaseArrowSlot(mPreviewSlot);
		mPreviewSlot = -1;
	}

	float AEscapeGrid::GetCellSize() const {
		return mCellSize;
	}

	bool AEscapeGrid::SetCellSize(float Size) {
		if (!std::isfinite(Size) || Size <= 0.01f) {
			return false;
		}

		mCellSize = Size;

		return true;
	}

	const FVector& AEscapeGrid::GetGridOrigin() const {
		return mGridOrigin;
	}

	bool AEscapeGrid::SetGridOrigin(const FVector& Origin) {
		if (!Origin.IsFinite()) {
			return false;
		}

		mGridOrigin = Origin;

		return true;
	}

	Int32 AEscapeGrid::GetGridWidth() const {
		return mGridWidth;
	}

	bool AEscapeGrid::SetGridWidth(Int32 Width) {
		if (Width <= 0 || Width > 4096) {
			return false;
		}

		mGridWidth = Width;

		return true;
	}

	Int32 AEscapeGrid::GetGridHeight() const {
		return mGridHeight;
	}

	bool AEscapeGrid::SetGridHeight(Int32 Height) {
		if (Height <= 0 || Height > 4096) {
			return false;
		}

		mGridHeight = Height;

		return true;
	}

	Int32 AEscapeGrid::GetMaxCommands() const {
		return mMaxCommands;
	}

	bool AEscapeGrid::SetMaxCommands(Int32 MaxCommands) {
		if (MaxCommands < 0) {
			return false;
		}

		mMaxCommands = MaxCommands;

		return true;
	}

	float AEscapeGrid::GetMaxStepHeight() const {
		return mMaxStepHeight;
	}

	bool AEscapeGrid::SetMaxStepHeight(float Height) {
		if (!std::isfinite(Height) || Height < 0.0f) {
			return false;
		}

		mMaxStepHeight = Height;

		return true;
	}

	const Core::FString& AEscapeGrid::GetArrowTemplatePath() const {
		return mArrowTemplatePath;
	}

	bool AEscapeGrid::SetArrowTemplatePath(const Core::FString& Path) {
		if (Path.find('\0') != Core::FString::npos) {
			return false;
		}

		mArrowTemplatePath = Path;

		return true;
	}

	const Core::FString& AEscapeGrid::GetJumpTemplatePath() const {
		return mJumpTemplatePath;
	}

	bool AEscapeGrid::SetJumpTemplatePath(const Core::FString& Path) {
		if (Path.find('\0') != Core::FString::npos) {
			return false;
		}

		mJumpTemplatePath = Path;

		return true;
	}

	bool AEscapeGrid::IsDebugGridVisible() const {
		return mShowDebugGrid;
	}

	bool AEscapeGrid::SetDebugGridVisible(bool Visible) {
		mShowDebugGrid = Visible;

		return true;
	}

	const Core::FString& AEscapeGrid::GetHighJumpTemplatePath() const {
		return mHighJumpTemplatePath;
	}

	bool AEscapeGrid::SetHighJumpTemplatePath(const Core::FString& Path) {
		if (Path.find('\0') != Core::FString::npos) {
			return false;
		}

		mHighJumpTemplatePath = Path;

		return true;
	}

	float AEscapeGrid::GetScanTopZ() const {
		return mScanTopZ;
	}

	bool AEscapeGrid::SetScanTopZ(float Z) {
		if (!std::isfinite(Z)) {
			return false;
		}

		mScanTopZ = Z;

		return true;
	}

	float AEscapeGrid::GetArrowHeightOffset() const {
		return mArrowHeightOffset;
	}

	bool AEscapeGrid::SetArrowHeightOffset(float Offset) {
		if (!std::isfinite(Offset)) {
			return false;
		}

		mArrowHeightOffset = Offset;

		return true;
	}

	float AEscapeGrid::GetArrowAppearDuration() const {
		return mArrowAppearDuration;
	}

	bool AEscapeGrid::SetArrowAppearDuration(float Duration) {
		if (!std::isfinite(Duration) || Duration < 0.0f) {
			return false;
		}

		mArrowAppearDuration = Duration;

		return true;
	}

	Index_t AEscapeGrid::ToIndex(Int32 X, Int32 Y) const {
		return static_cast<Index_t>(Y) * static_cast<Index_t>(mGridWidth) + static_cast<Index_t>(X);
	}

	void AEscapeGrid::ScanCell(Int32 X, Int32 Y, Engine::FEscapeGridCell& Cell) const {
		Cell = {};

		const Engine::UWorld* World{GetWorld()};

		if (World == nullptr) {
			return;
		}

		// 위에서 아래로 쏜 광선이 처음 만나는 지형을 찾음. UWorld::Raycast 는 모든 프리미티브에 맞으므로 직접 돌며
		// 캐릭터(폰), 트리거 셰이프(체크포인트, 레벨 전환 볼륨의 박스 등), 격자 자신(화살표 파티클)은 건너뜀
		const FRay Ray{FVector{mGridOrigin.x + (static_cast<float>(X) + 0.5f) * mCellSize, mGridOrigin.y + (static_cast<float>(Y) + 0.5f) * mCellSize, mScanTopZ}, FVector{0.0f, 0.0f, -1.0f}};
		float Closest{std::numeric_limits<float>::max()};
		bool Found{};

		for (Engine::ULevel* Level : World->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				if (Actor == nullptr || Actor->IsPendingDestroy() || Actor.get() == this || CoreUObject::Cast<Engine::APawn>(Actor.get()) != nullptr) {
					continue;
				}

				for (const auto& Component : Actor->GetComponents()) {
					Engine::UPrimitiveComponent* Primitive{CoreUObject::Cast<Engine::UPrimitiveComponent>(Component.get())};

					if (Primitive == nullptr || CoreUObject::Cast<Engine::UShapeComponent>(Primitive) != nullptr) {
						continue;
					}

					if (Engine::RaycastMesh(&Primitive->GetMeshData(), Primitive->GetWorldMatrix(), Ray, Closest)) {
						Found = true;
					}
				}
			}
		}

		if (Found) {
			Cell.mWalkable = true;
			Cell.mHeight = mScanTopZ - Closest;
		}
	}

	Int32 AEscapeGrid::AcquireArrowSlot(Int32 X, Int32 Y, Engine::EEscapeCommand Command, Engine::EEscapeDirection Direction) {
		if (!IsValidCell(X, Y) || Command == Engine::EEscapeCommand::None) {
			return -1;
		}

		Int32 Index{-1};

		for (Index_t Candidate{}; Candidate < mArrowSlots.size(); ++Candidate) {
			const Engine::FEscapeArrowSlot& Slot{mArrowSlots[Candidate]};

			if (!Slot.mInUse && Slot.mComponent.IsValid()) {
				Index = static_cast<Int32>(Candidate);
				break;
			}
		}

		// 빈 슬롯이 없으면 파티클 컴포넌트를 하나 추가. 컴포넌트 제거는 Input/Tick 중 불가능하므로 늘어난 슬롯은 재사용만 함
		if (Index < 0) {
			auto Particles{CoreUObject::NewObject<Engine::UParticleSystemComponent>()};
			Particles->SetName("ArrowParticle_" + std::to_string(mArrowSlots.size()));
			Particles->SetAutoActivate(false);
			Engine::UParticleSystemComponent* Component{Particles.get()};

			if (!AddComponent(std::move(Particles))) {
				return -1;
			}

			Engine::FEscapeArrowSlot& Added{mArrowSlots.emplace_back()};
			Added.mComponent = Component;
			Index = static_cast<Int32>(mArrowSlots.size() - 1);
		}

		Engine::FEscapeArrowSlot& Slot{mArrowSlots[static_cast<Index_t>(Index)]};
		Slot.mInUse = true;
		Slot.mFloorCenter = GetCellCenter(X, Y);
		Slot.mCommand = Command;
		Slot.mDirection = Direction;
		Slot.mAppearElapsed = 0.0f;
		ApplyArrowSlotTransform(Slot);

		if (Engine::UParticleSystemComponent* Component{Slot.mComponent.Get()}) {
			const Core::FString& TemplatePath{GetCommandTemplatePath(Command)};

			if (Component->GetTemplatePath() != TemplatePath) {
				Component->SetTemplatePath(TemplatePath);
			}

			Component->SetHiddenInGame(false);
			Component->ActivateSystem(true);
		}

		return Index;
	}

	void AEscapeGrid::ReleaseArrowSlot(Int32 Index) {
		if (!IsValidArrowSlot(Index)) {
			return;
		}

		Engine::FEscapeArrowSlot& Slot{mArrowSlots[static_cast<Index_t>(Index)]};
		Slot.mInUse = false;
		Slot.mCommand = Engine::EEscapeCommand::None;
		Slot.mDirection = Engine::EEscapeDirection::None;

		if (Engine::UParticleSystemComponent* Component{Slot.mComponent.Get()}) {
			Component->DeactivateSystem();
			Component->ResetParticles();
			Component->SetHiddenInGame(true);
		}
	}

	void AEscapeGrid::SetArrowSlotDirection(Int32 Index, Engine::EEscapeDirection Direction) {
		if (!IsValidArrowSlot(Index) || Direction == Engine::EEscapeDirection::None) {
			return;
		}

		Engine::FEscapeArrowSlot& Slot{mArrowSlots[static_cast<Index_t>(Index)]};
		Slot.mDirection = Direction;
		ApplyArrowSlotTransform(Slot);
	}

	void AEscapeGrid::SetArrowSlotCommand(Int32 Index, Engine::EEscapeCommand Command) {
		if (!IsValidArrowSlot(Index) || Command == Engine::EEscapeCommand::None) {
			return;
		}

		Engine::FEscapeArrowSlot& Slot{mArrowSlots[static_cast<Index_t>(Index)]};

		if (Slot.mCommand == Command) {
			return;
		}

		Slot.mCommand = Command;

		if (Engine::UParticleSystemComponent* Component{Slot.mComponent.Get()}) {
			Component->SetTemplatePath(GetCommandTemplatePath(Command));
			Component->ActivateSystem(true);
		}
	}

	const Core::FString& AEscapeGrid::GetCommandTemplatePath(Engine::EEscapeCommand Command) const {
		switch (Command) {
			case Engine::EEscapeCommand::Jump:
				return mJumpTemplatePath;
			case Engine::EEscapeCommand::HighJump:
				return mHighJumpTemplatePath;
			default:
				return mArrowTemplatePath;
		}
	}

	bool AEscapeGrid::IsValidCommand(Engine::EEscapeCommand Command, Engine::EEscapeDirection Direction) {
		if (Command == Engine::EEscapeCommand::None) {
			return false;
		}

		return !Engine::EscapeCommand::UsesDirection(Command) || Direction != Engine::EEscapeDirection::None;
	}

	void AEscapeGrid::ApplyArrowSlotTransform(const Engine::FEscapeArrowSlot& Slot) const {
		Engine::UParticleSystemComponent* Component{Slot.mComponent.Get()};

		if (Component == nullptr) {
			return;
		}

		// 등장 진행도. 빠르게 올라오다 끝에서 부드럽게 멈추도록 ease-out 적용
		const float Linear{mArrowAppearDuration > 0.0f ? std::clamp(Slot.mAppearElapsed / mArrowAppearDuration, 0.0f, 1.0f) : 1.0f};
		const float Inverse{1.0f - Linear};
		const float Progress{1.0f - Inverse * Inverse * Inverse};

		const float Scale{std::max(Progress, MinArrowScale)};
		const FVector Location{Slot.mFloorCenter + FVector{0.0f, 0.0f, mArrowHeightOffset * Progress}};
		const FRotator Rotation{0.0f, Engine::EscapeDirection::ToYaw(Slot.mDirection), 0.0f};

		// 파티클은 로컬 스페이스라 컴포넌트 위치/회전/스케일을 그대로 따라감
		Component->SetTransform(FTransform{Location, FQuat{Rotation}, FVector{Scale, Scale, Scale}});
	}

	bool AEscapeGrid::IsValidArrowSlot(Int32 Index) const {
		return Index >= 0 && static_cast<Index_t>(Index) < mArrowSlots.size() && mArrowSlots[static_cast<Index_t>(Index)].mInUse;
	}

}
