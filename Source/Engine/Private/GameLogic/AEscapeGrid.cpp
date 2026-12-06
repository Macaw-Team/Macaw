#include "Engine/GameLogic/AEscapeGrid.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Core/Math/FBox.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRay.h"
#include "Core/Math/FRotator.h"
#include "Core/Math/FTransform.h"
#include "Engine/APawn.h"
#include "Engine/Component/UParticleSystemComponent.h"
#include "Engine/Component/UPrimitiveComponent.h"
#include "Engine/Component/UShapeComponent.h"
#include "Engine/Component/UStaticMeshComponent.h"
#include "Engine/Component/USceneComponent.h"
#include "Engine/FWorldHit.h"
#include "Engine/MeshPicking.h"
#include "Engine/GameLogic/AEscapeConveyor.h"
#include "Engine/GameLogic/AEscapeRecruit.h"
#include "Engine/GameLogic/UEscapeGridDebugComponent.h"
#include "Engine/ULevel.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/ALava.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <string>
#include <utility>

namespace Engine {

	namespace {
		// 크기가 0 이면 파티클 행렬의 역행렬이 없어 그려지지 않으므로 등장 연출은 아주 작은 크기에서 시작
		constexpr float MinArrowScale{0.01f};

		// 명령을 지울 때 가라앉으며 작아지는 연출 시간(초)
		constexpr float ArrowRemoveDuration{0.25f};

		// 기울기가 목표 각도를 따라가는 빠르기(1/초). 클수록 빨리 따라감
		constexpr float ArrowTiltSharpness{18.0f};

		// 지형 높이와 층 경계를 비교할 때의 여유(m)
		constexpr float LayerTolerance{0.1f};

		// 계단 판정 시 칸 중심에서 앞뒤로 높이를 재는 거리(칸 크기 비율)
		constexpr float StairSampleRatio{0.35f};

		// 앞뒤 높이 차가 이보다 크면 계단으로 봄(m)
		constexpr float StairMinHeightDifference{0.2f};

		// 바닥 없는 칸에 있는 발을 바로 아래 칸 바닥에 선 것으로 볼 최대 높이 차(층 높이 비율). 계단 꼭대기 근처용
		constexpr float FootSnapRatio{0.25f};

		// 컨베이어 판 높이와 칸 바닥 높이의 허용 차(m)
		constexpr float ConveyorHeightTolerance{0.5f};

		// 지형 스캔 대상 프리미티브와 월드 바운드
		struct FScanPrimitive {
			const Engine::UPrimitiveComponent* mPrimitive{};
			FBox mBounds{};
		};

		// 한 기둥(X, Y)을 지나는 프리미티브가 차지하는 높이 구간. 윗면 아래는 바운드 바닥까지 채워져 있다고 봄
		struct FColumnSpan {
			Index_t mPrimitive{};
			float mBottom{};
			float mTop{};
		};

		// 프리미티브 하나만 대상으로 바운드 위에서 아래로 쏜 광선이 처음 맞은 높이
		bool RaycastTop(const FScanPrimitive& Target, float X, float Y, float& OutHeight) {
			const float StartZ{Target.mBounds.mMaximum.z + 1.0f};
			const FRay Ray{FVector{X, Y, StartZ}, FVector{0.0f, 0.0f, -1.0f}};
			float Distance{Target.mBounds.mMaximum.z - Target.mBounds.mMinimum.z + 2.0f};

			if (!Engine::RaycastMesh(&Target.mPrimitive->GetMeshData(), Target.mPrimitive->GetWorldMatrix(), Ray, Distance)) {
				return false;
			}

			OutHeight = StartZ - Distance;

			return true;
		}

		bool ContainsColumn(const FBox& Bounds, float X, float Y) {
			constexpr float Epsilon{0.001f};

			return X >= Bounds.mMinimum.x - Epsilon && X <= Bounds.mMaximum.x + Epsilon && Y >= Bounds.mMinimum.y - Epsilon && Y <= Bounds.mMaximum.y + Epsilon;
		}

		// 칸 중심 앞뒤 높이 차로 계단인지와 올라가는 방향을 정함
		void DetectStairs(const FScanPrimitive& Target, float CenterX, float CenterY, float CellSize, Engine::FEscapeGridCell& Cell) {
			const float Offset{CellSize * StairSampleRatio};
			const auto Sample{[&](float X, float Y) {
				float Height{};

				return RaycastTop(Target, X, Y, Height) ? Height : Cell.mHeight;
			}};

			const float SlopeX{Sample(CenterX + Offset, CenterY) - Sample(CenterX - Offset, CenterY)};
			const float SlopeY{Sample(CenterX, CenterY + Offset) - Sample(CenterX, CenterY - Offset)};
			const bool AlongX{std::fabs(SlopeX) >= std::fabs(SlopeY)};
			const float Difference{AlongX ? SlopeX : SlopeY};

			if (std::fabs(Difference) < StairMinHeightDifference) {
				return;
			}

			Cell.mStairs = true;
			Cell.mRiseDirection = AlongX ? (Difference > 0.0f ? Engine::EEscapeDirection::East : Engine::EEscapeDirection::West)
				: (Difference > 0.0f ? Engine::EEscapeDirection::North : Engine::EEscapeDirection::South);
			Cell.mRise = std::fabs(Difference) / (2.0f * StairSampleRatio);
		}

		Engine::EEscapeDirection ToEscapeDirection(Engine::ECrowdHeading Heading) {
			switch (Heading) {
			case Engine::ECrowdHeading::East:
				return Engine::EEscapeDirection::East;
			case Engine::ECrowdHeading::North:
				return Engine::EEscapeDirection::North;
			case Engine::ECrowdHeading::West:
				return Engine::EEscapeDirection::West;
			case Engine::ECrowdHeading::South:
				return Engine::EEscapeDirection::South;
			}

			return Engine::EEscapeDirection::None;
		}

		Engine::EEscapeDirection Opposite(Engine::EEscapeDirection Direction) {
			switch (Direction) {
			case Engine::EEscapeDirection::North:
				return Engine::EEscapeDirection::South;
			case Engine::EEscapeDirection::East:
				return Engine::EEscapeDirection::West;
			case Engine::EEscapeDirection::South:
				return Engine::EEscapeDirection::North;
			case Engine::EEscapeDirection::West:
				return Engine::EEscapeDirection::East;
			default:
				return Engine::EEscapeDirection::None;
			}
		}

		Engine::EEscapeTileType ToArrowTileType(Engine::EEscapeDirection Direction) {
			switch (Direction) {
			case Engine::EEscapeDirection::North:
				return Engine::EEscapeTileType::ArrowNorth;
			case Engine::EEscapeDirection::East:
				return Engine::EEscapeTileType::ArrowEast;
			case Engine::EEscapeDirection::South:
				return Engine::EEscapeTileType::ArrowSouth;
			case Engine::EEscapeDirection::West:
				return Engine::EEscapeTileType::ArrowWest;
			default:
				return Engine::EEscapeTileType::Flat;
			}
		}

		Engine::FEscapeTileInfo& NeighborSlot(Engine::FEscapeNeighborhood& Neighborhood, Engine::EEscapeNeighbor Neighbor) {
			return Neighborhood.mNeighbors[static_cast<Uint8>(Neighbor)];
		}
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
		ApplyPresetCommands();
	}

	void AEscapeGrid::ApplyPresetCommands() {
		if (mPresetCommands.empty() || !HasCells()) {
			return;
		}

		// 항목 하나: 쉼표나 공백으로 나눈 "X,Y,방향" 또는 "X,Y,Z,방향"
		std::size_t Start{};

		while (Start <= mPresetCommands.size()) {
			const std::size_t End{std::min(mPresetCommands.find(';', Start), mPresetCommands.size())};
			const std::string Entry{mPresetCommands.substr(Start, End - Start)};
			Start = End + 1;

			Core::TArray<std::string> Parts{};
			std::string Part{};

			for (const char Character : Entry) {
				if (Character == ',' || Character == ' ' || Character == '\t' || Character == '\r' || Character == '\n') {
					if (!Part.empty()) {
						Parts.push_back(Part);
						Part.clear();
					}
				} else {
					Part.push_back(Character);
				}
			}

			if (!Part.empty()) {
				Parts.push_back(Part);
			}

			if (Parts.size() != 3 && Parts.size() != 4) {
				continue;
			}

			Engine::EEscapeDirection Direction{Engine::EEscapeDirection::None};

			switch (Parts.back().empty() ? '\0' : Parts.back()[0]) {
			case 'N': case 'n': Direction = Engine::EEscapeDirection::North; break;
			case 'E': case 'e': Direction = Engine::EEscapeDirection::East; break;
			case 'S': case 's': Direction = Engine::EEscapeDirection::South; break;
			case 'W': case 'w': Direction = Engine::EEscapeDirection::West; break;
			default: break;
			}

			// 정수 하나를 읽음. 숫자가 아니면 false
			const auto ReadInt{[](const std::string& Text, Int32& Out) {
				char* Last{};
				const long Value{std::strtol(Text.c_str(), &Last, 10)};

				if (Last == Text.c_str() || *Last != '\0') {
					return false;
				}

				Out = static_cast<Int32>(Value);

				return true;
			}};

			Engine::FEscapeCellIndex Index{-1, -1, -1};

			if (Direction == Engine::EEscapeDirection::None || !ReadInt(Parts[0], Index.mX) || !ReadInt(Parts[1], Index.mY)
				|| (Parts.size() == 4 && !ReadInt(Parts[2], Index.mZ))) {
				continue;
			}

			// 층을 적지 않았으면 위층부터 내려가며 처음 만나는 걸을 수 있는 바닥
			if (Index.mZ < 0) {
				for (Int32 Z{mGridDepth - 1}; Z >= 0; --Z) {
					const Engine::FEscapeGridCell* Data{GetCell({Index.mX, Index.mY, Z})};

					if (Data != nullptr && Data->mWalkable && !Data->mStairs) {
						Index.mZ = Z;
						break;
					}
				}
			}

			if (!CanPlaceCommand(Index)) {
				continue;
			}

			if (mShowPresetArrows) {
				PlaceCommand(Index, Engine::EEscapeCommand::Turn, Direction);
				continue;
			}

			// 화살표 없이 칸 정보만 바꿈
			Engine::FEscapeGridCell& Cell{mCells[ToIndex(Index)]};

			if (Cell.mCommand == Engine::EEscapeCommand::None) {
				++mCommandCount;
			}

			Cell.mCommand = Engine::EEscapeCommand::Turn;
			Cell.mDirection = Direction;
			NotifyCellInfoChanged(Index);
		}
	}

	const Core::FString& AEscapeGrid::GetPresetCommands() const {
		return mPresetCommands;
	}

	bool AEscapeGrid::SetPresetCommands(const Core::FString& Commands) {
		if (Commands.find('\0') != Core::FString::npos) {
			return false;
		}

		mPresetCommands = Commands;

		return true;
	}

	bool AEscapeGrid::IsPresetArrowVisible() const {
		return mShowPresetArrows;
	}

	bool AEscapeGrid::SetPresetArrowVisible(bool Visible) {
		mShowPresetArrows = Visible;

		return true;
	}

	void AEscapeGrid::Tick(float DeltaTime) {
		Engine::AActor::Tick(DeltaTime);

		for (Engine::FEscapeArrowSlot& Slot : mArrowSlots) {
			if (Slot.mRemoving) {
				Slot.mRemoveElapsed += DeltaTime;

				if (Slot.mRemoveElapsed >= ArrowRemoveDuration) {
					Slot.mRemoving = false;

					if (Engine::UParticleSystemComponent* Component{Slot.mComponent.Get()}) {
						Component->DeactivateSystem();
						Component->ResetParticles();
						Component->SetHiddenInGame(true);
					}
				} else {
					ApplyArrowSlotTransform(Slot);
				}

				continue;
			}

			if (!Slot.mInUse) {
				continue;
			}

			bool Changed{};

			if (Slot.mAppearElapsed < mArrowAppearDuration) {
				Slot.mAppearElapsed = std::min(Slot.mAppearElapsed + DeltaTime, mArrowAppearDuration);
				Changed = true;
			}

			// 목표 기울기로 지수적으로 다가가고, 충분히 가까우면 딱 맞춤
			const float TargetTilt{GetArrowSlotTargetTilt(Slot)};

			if (Slot.mTilt != TargetTilt) {
				const float Blend{1.0f - std::exp(-ArrowTiltSharpness * DeltaTime)};
				Slot.mTilt += (TargetTilt - Slot.mTilt) * Blend;

				if (std::fabs(TargetTilt - Slot.mTilt) < 0.05f) {
					Slot.mTilt = TargetTilt;
				}

				Changed = true;
			}

			if (Changed) {
				ApplyArrowSlotTransform(Slot);
			}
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
		mCells.resize(static_cast<Index_t>(mGridWidth) * static_cast<Index_t>(mGridHeight) * static_cast<Index_t>(mGridDepth));

		const Engine::UWorld* World{GetWorld()};

		if (World == nullptr) {
			return;
		}

		// 지형 프리미티브를 모음. 캐릭터(폰), 합류 인원(서 있는 사람 모델), 트리거 셰이프(체크포인트, 레벨 전환 볼륨 등), 격자 자신(화살표 파티클)은 건너뜀
		Core::TArray<FScanPrimitive> Primitives{};

		for (const Engine::ULevel* Level : World->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				if (Actor == nullptr || Actor->IsPendingDestroy() || Actor.get() == this || CoreUObject::Cast<Engine::APawn>(Actor.get()) != nullptr
					|| CoreUObject::Cast<Engine::AEscapeRecruit>(Actor.get()) != nullptr
					// 용암 표면은 바닥이 아님. 격자 안 높이에 있으면 물결 면이 걸을 수 있는 칸·계단 칸으로 잡혀 떨어진 사람이 그 위에 서거나 공중에 뜸
					|| CoreUObject::Cast<Engine::ALava>(Actor.get()) != nullptr) {
					continue;
				}

				for (const auto& Component : Actor->GetComponents()) {
					const Engine::UPrimitiveComponent* Primitive{CoreUObject::Cast<Engine::UPrimitiveComponent>(Component.get())};

					if (Primitive == nullptr || CoreUObject::Cast<Engine::UShapeComponent>(Primitive) != nullptr) {
						continue;
					}

					Primitives.push_back({Primitive, Primitive->GetWorldBounds()});
				}
			}
		}

		// 기둥(X, Y)마다 칸 중심을 지나는 프리미티브의 높이 구간을 구하고, 층마다 막힘/바닥을 판정
		Core::TArray<FColumnSpan> Spans{};

		for (Int32 Y{}; Y < mGridHeight; ++Y) {
			for (Int32 X{}; X < mGridWidth; ++X) {
				const float CenterX{mGridOrigin.x + (static_cast<float>(X) + 0.5f) * mCellSize};
				const float CenterY{mGridOrigin.y + (static_cast<float>(Y) + 0.5f) * mCellSize};
				Spans.clear();

				for (Index_t Index{}; Index < Primitives.size(); ++Index) {
					float Top{};

					if (ContainsColumn(Primitives[Index].mBounds, CenterX, CenterY) && RaycastTop(Primitives[Index], CenterX, CenterY, Top)) {
						Spans.push_back({Index, Primitives[Index].mBounds.mMinimum.z, Top});
					}
				}

				for (Int32 Z{}; Z < mGridDepth; ++Z) {
					const float Bottom{GetLayerBottom(Z)};
					const float Top{Bottom + mLayerHeight};
					Engine::FEscapeGridCell& Cell{mCells[ToIndex({X, Y, Z})]};
					const FColumnSpan* Floor{};

					for (const FColumnSpan& Span : Spans) {
						// 칸을 아래부터 위까지 채우면 막힌 칸
						if (Span.mBottom <= Bottom + LayerTolerance && Span.mTop >= Top - LayerTolerance) {
							Cell.mSolid = true;
							break;
						}

						// 윗면이 칸 바닥면~칸 안에 있으면 디딜 바닥. 여럿이면 가장 높은 것
						if (Span.mTop >= Bottom - LayerTolerance && Span.mTop < Top - LayerTolerance && (Floor == nullptr || Span.mTop > Floor->mTop)) {
							Floor = &Span;
						}
					}

					if (Cell.mSolid || Floor == nullptr) {
						continue;
					}

					Cell.mWalkable = true;
					Cell.mHeight = Floor->mTop;
					DetectStairs(Primitives[Floor->mPrimitive], CenterX, CenterY, mCellSize, Cell);
				}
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
				const Engine::UStaticMeshComponent* Surface{Conveyor->GetSurface()};

				if (Surface == nullptr) {
					continue;
				}

				const float SurfaceZ{Surface->GetWorldBounds().mMaximum.z};

				// 칸 중심이 판 위에 있고 바닥 높이가 판과 같은 칸만. 컨베이어가 겹치면 나중 것이 덮음
				for (Int32 Y{}; Y < mGridHeight; ++Y) {
					for (Int32 X{}; X < mGridWidth; ++X) {
						const FVector Center{mGridOrigin.x + (static_cast<float>(X) + 0.5f) * mCellSize, mGridOrigin.y + (static_cast<float>(Y) + 0.5f) * mCellSize, 0.0f};

						if (!Conveyor->ContainsPoint(Center)) {
							continue;
						}

						for (Int32 Z{}; Z < mGridDepth; ++Z) {
							Engine::FEscapeGridCell& Cell{mCells[ToIndex({X, Y, Z})]};

							if (Cell.mWalkable && std::fabs(Cell.mHeight - SurfaceZ) <= ConveyorHeightTolerance) {
								Cell.mFlow = Flow;
							}
						}
					}
				}
			}
		}
	}

	FVector AEscapeGrid::GetCellFlow(const Engine::FEscapeCellIndex& Cell) const {
		const Engine::FEscapeGridCell* Data{GetCell(Cell)};

		return Data != nullptr ? Data->mFlow : FVector{};
	}

	FVector AEscapeGrid::GetFlowAt(const FVector& Location) const {
		Engine::FEscapeCellIndex Cell{};

		return WorldToCell(Location, Cell) ? GetCellFlow(Cell) : FVector{};
	}

	bool AEscapeGrid::HasCells() const {
		return !mCells.empty();
	}

	bool AEscapeGrid::IsValidCell(const Engine::FEscapeCellIndex& Cell) const {
		return Cell.mX >= 0 && Cell.mY >= 0 && Cell.mZ >= 0 && Cell.mX < mGridWidth && Cell.mY < mGridHeight && Cell.mZ < mGridDepth && ToIndex(Cell) < mCells.size();
	}

	const Engine::FEscapeGridCell* AEscapeGrid::GetCell(const Engine::FEscapeCellIndex& Cell) const {
		return IsValidCell(Cell) ? &mCells[ToIndex(Cell)] : nullptr;
	}

	bool AEscapeGrid::WorldToCell(const FVector& Location, Engine::FEscapeCellIndex& OutCell) const {
		// 발이 바닥면에 딱 붙어 있어도 아래층으로 내려가지 않도록 여유를 더함
		OutCell.mX = static_cast<Int32>(std::floor((Location.x - mGridOrigin.x) / mCellSize));
		OutCell.mY = static_cast<Int32>(std::floor((Location.y - mGridOrigin.y) / mCellSize));
		OutCell.mZ = static_cast<Int32>(std::floor((Location.z - mGridOrigin.z + LayerTolerance) / mLayerHeight));

		// 바닥 없는 칸이면 바로 아래 칸 바닥에 서 있는지 봄(계단 꼭대기 근처는 발이 위층 칸에 걸침)
		const Engine::FEscapeGridCell* Cell{GetCell(OutCell)};

		if (Cell == nullptr || (!Cell->mSolid && !Cell->mWalkable)) {
			const Engine::FEscapeCellIndex Below{OutCell.mX, OutCell.mY, OutCell.mZ - 1};
			const Engine::FEscapeGridCell* BelowCell{GetCell(Below)};

			if (BelowCell != nullptr && BelowCell->mWalkable && Location.z - GetFloorHeight(Below, Location.x, Location.y) <= mLayerHeight * FootSnapRatio) {
				OutCell = Below;
			}
		}

		return IsValidCell(OutCell);
	}

	FVector AEscapeGrid::GetCellCenter(const Engine::FEscapeCellIndex& Cell) const {
		const Engine::FEscapeGridCell* Data{GetCell(Cell)};
		const float Z{Data != nullptr && Data->mWalkable ? Data->mHeight : GetLayerBottom(Cell.mZ)};

		return FVector{mGridOrigin.x + (static_cast<float>(Cell.mX) + 0.5f) * mCellSize, mGridOrigin.y + (static_cast<float>(Cell.mY) + 0.5f) * mCellSize, Z};
	}

	float AEscapeGrid::GetFloorHeight(const Engine::FEscapeCellIndex& Cell, float X, float Y) const {
		const Engine::FEscapeGridCell* Data{GetCell(Cell)};

		if (Data == nullptr || !Data->mWalkable) {
			return GetLayerBottom(Cell.mZ);
		}

		if (!Data->mStairs) {
			return Data->mHeight;
		}

		// 올라가는 방향 축으로 칸 중심에서 떨어진 비율(-0.5 ~ 0.5)만큼 오름
		const FVector Center{GetCellCenter(Cell)};
		const FVector Rise{Engine::EscapeDirection::ToVector(Data->mRiseDirection)};
		const float Ratio{std::clamp(((X - Center.x) * Rise.x + (Y - Center.y) * Rise.y) / mCellSize, -0.5f, 0.5f)};

		return Data->mHeight + Data->mRise * Ratio;
	}

	bool AEscapeGrid::QueryNeighborhood(const FVector& Location, Engine::ECrowdHeading Heading, Engine::FEscapeNeighborhood& Out) const {
		Out = {};

		if (mCells.empty()) {
			return false;
		}

		// 격자 밖이어도 칸 번호는 계산되어 있어 이웃(대부분 비어 있음)을 그대로 구할 수 있음
		Engine::FEscapeCellIndex Current{};
		WorldToCell(Location, Current);

		const Engine::EEscapeDirection Moving{ToEscapeDirection(Heading)};
		Out.mCurrent = MakeTileInfo(Current, ClassifyCell(Current, Moving, false));

		NeighborSlot(Out, Engine::EEscapeNeighbor::East) = QueryHorizontalNeighbor(Current, Engine::EEscapeDirection::East);
		NeighborSlot(Out, Engine::EEscapeNeighbor::West) = QueryHorizontalNeighbor(Current, Engine::EEscapeDirection::West);
		NeighborSlot(Out, Engine::EEscapeNeighbor::North) = QueryHorizontalNeighbor(Current, Engine::EEscapeDirection::North);
		NeighborSlot(Out, Engine::EEscapeNeighbor::South) = QueryHorizontalNeighbor(Current, Engine::EEscapeDirection::South);

		// 위: 위 칸이 막혔거나 위 칸에 바닥(= 머리 위 지형)이 있으면 천장
		const Engine::FEscapeCellIndex Above{Current.mX, Current.mY, Current.mZ + 1};
		const Engine::FEscapeGridCell* AboveCell{GetCell(Above)};
		NeighborSlot(Out, Engine::EEscapeNeighbor::Up) = AboveCell != nullptr && (AboveCell->mSolid || AboveCell->mWalkable)
			? MakeWallInfo(Above, Current)
			: MakeTileInfo(Above, Engine::EEscapeTileType::Empty);

		// 아래: 아래 칸을 그대로 봄. 0층 아래는 격자 밖이지만, 현재 칸에 바닥이 있으면 받쳐 주는 지형이 있다고 봄
		const Engine::FEscapeCellIndex Below{Current.mX, Current.mY, Current.mZ - 1};
		Engine::FEscapeTileInfo& Down{NeighborSlot(Out, Engine::EEscapeNeighbor::Down)};

		if (IsValidCell(Below)) {
			const Engine::EEscapeTileType Type{ClassifyCell(Below, Moving, false)};
			Down = Type == Engine::EEscapeTileType::Wall ? MakeWallInfo(Below, Current) : MakeTileInfo(Below, Type);
		} else {
			const Engine::FEscapeGridCell* CurrentCell{GetCell(Current)};
			Down = CurrentCell != nullptr && CurrentCell->mWalkable ? MakeWallInfo(Below, Current) : MakeTileInfo(Below, Engine::EEscapeTileType::Empty);
		}

		return true;
	}

	bool AEscapeGrid::FindBestCell(const FVector& FootLocation, float MaxDistance, Engine::FEscapeCellIndex& OutCell) const {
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
				for (Int32 Z{}; Z < mGridDepth; ++Z) {
					const Engine::FEscapeCellIndex Index{X, Y, Z};
					const Engine::FEscapeGridCell* Cell{GetCell(Index)};

					if (Cell == nullptr || !Cell->mWalkable || std::fabs(Cell->mHeight - FootLocation.z) > mMaxStepHeight) {
						continue;
					}

					const FVector Center{GetCellCenter(Index)};
					const float DX{Center.x - FootLocation.x};
					const float DY{Center.y - FootLocation.y};
					const float DistanceSquared{DX * DX + DY * DY};

					if (DistanceSquared <= BestDistanceSquared) {
						BestDistanceSquared = DistanceSquared;
						OutCell = Index;
						Found = true;
					}
				}
			}
		}

		return Found;
	}

	Engine::EEscapeCommand AEscapeGrid::GetCommand(const Engine::FEscapeCellIndex& Cell) const {
		const Engine::FEscapeGridCell* Data{GetCell(Cell)};

		return Data != nullptr ? Data->mCommand : Engine::EEscapeCommand::None;
	}

	Engine::EEscapeDirection AEscapeGrid::GetCommandDirection(const Engine::FEscapeCellIndex& Cell) const {
		const Engine::FEscapeGridCell* Data{GetCell(Cell)};

		return Data != nullptr ? Data->mDirection : Engine::EEscapeDirection::None;
	}

	bool AEscapeGrid::CanPlaceCommand(const Engine::FEscapeCellIndex& Cell) const {
		const Engine::FEscapeGridCell* Data{GetCell(Cell)};

		if (Data == nullptr || !Data->mWalkable || Data->mStairs) {
			return false;
		}

		// 이미 명령이 있는 칸은 덮어쓰기이므로 개수 제한에 걸리지 않음
		return Data->mCommand != Engine::EEscapeCommand::None || mMaxCommands <= 0 || mCommandCount < mMaxCommands;
	}

	bool AEscapeGrid::PlaceCommand(const Engine::FEscapeCellIndex& Index, Engine::EEscapeCommand Command, Engine::EEscapeDirection Direction) {
		if (!IsValidCommand(Command, Direction) || !CanPlaceCommand(Index)) {
			return false;
		}

		Engine::FEscapeGridCell& Cell{mCells[ToIndex(Index)]};
		const Engine::EEscapeCommand OldCommand{Cell.mCommand};
		const Engine::EEscapeDirection OldDirection{Cell.mDirection};

		if (Cell.mCommand == Engine::EEscapeCommand::None) {
			++mCommandCount;
		}

		Cell.mCommand = Command;
		Cell.mDirection = Engine::EscapeCommand::UsesDirection(Command) ? Direction : Engine::EEscapeDirection::None;

		if (IsValidArrowSlot(Cell.mArrowSlot)) {
			SetArrowSlotCommand(Cell.mArrowSlot, Command);
			SetArrowSlotDirection(Cell.mArrowSlot, Direction);
		} else {
			Cell.mArrowSlot = AcquireArrowSlot(Index, Command, Direction);
		}

		if (Cell.mCommand != OldCommand || Cell.mDirection != OldDirection) {
			NotifyCellInfoChanged(Index);
		}

		return true;
	}

	bool AEscapeGrid::RemoveCommand(const Engine::FEscapeCellIndex& Index) {
		if (!IsValidCell(Index)) {
			return false;
		}

		Engine::FEscapeGridCell& Cell{mCells[ToIndex(Index)]};

		if (Cell.mCommand == Engine::EEscapeCommand::None) {
			return false;
		}

		Cell.mCommand = Engine::EEscapeCommand::None;
		Cell.mDirection = Engine::EEscapeDirection::None;
		--mCommandCount;
		ReleaseArrowSlot(Cell.mArrowSlot, true);
		Cell.mArrowSlot = -1;

		NotifyCellInfoChanged(Index);

		return true;
	}

	void AEscapeGrid::ClearCommands() {
		CancelPreview();

		// 명령이 있던 칸만 모아 두었다가 다 지운 뒤 알림. 구독자가 알림 안에서 다른 칸을 읽어도 지우는 중간 상태를 보지 않게 함
		Core::TArray<Engine::FEscapeCellIndex> Changed{};

		if (mCells.size() == static_cast<Index_t>(mGridWidth) * static_cast<Index_t>(mGridHeight) * static_cast<Index_t>(mGridDepth)) {
			for (Int32 Z{}; Z < mGridDepth; ++Z) {
				for (Int32 Y{}; Y < mGridHeight; ++Y) {
					for (Int32 X{}; X < mGridWidth; ++X) {
						const Engine::FEscapeCellIndex Index{X, Y, Z};

						if (mCells[ToIndex(Index)].mCommand != Engine::EEscapeCommand::None) {
							Changed.push_back(Index);
						}
					}
				}
			}
		}

		for (Engine::FEscapeGridCell& Cell : mCells) {
			Cell.mCommand = Engine::EEscapeCommand::None;
			Cell.mDirection = Engine::EEscapeDirection::None;
			ReleaseArrowSlot(Cell.mArrowSlot);
			Cell.mArrowSlot = -1;
		}

		mCommandCount = 0;

		for (const Engine::FEscapeCellIndex& Index : Changed) {
			NotifyCellInfoChanged(Index);
		}
	}

	Int32 AEscapeGrid::GetCommandCount() const {
		return mCommandCount;
	}

	Engine::AEscapeGrid::FCellInfoChangedDelegate& AEscapeGrid::GetOnCellInfoChanged() {
		return mOnCellInfoChanged;
	}

	void AEscapeGrid::NotifyCellInfoChanged(const Engine::FEscapeCellIndex& Cell) {
		if (!IsValidCell(Cell) || !mOnCellInfoChanged.IsBound()) {
			return;
		}

		// 구독자가 알림 안에서 명령을 바꿔 배열이 다시 잡혀도 안전하도록 칸 데이터를 복사해서 넘김
		const Engine::FEscapeGridCell Data{mCells[ToIndex(Cell)]};
		mOnCellInfoChanged.Broadcast(this, Cell, Data);
	}

	bool AEscapeGrid::BeginPreview(const Engine::FEscapeCellIndex& Cell, Engine::EEscapeCommand Command, Engine::EEscapeDirection Direction) {
		CancelPreview();

		// 방향은 None 이어도 됨. 방향 전환이면 방향을 고를 때까지 사방 선택 파티클을 띄움
		if (Command == Engine::EEscapeCommand::None || !CanPlaceCommand(Cell)) {
			return false;
		}

		mPreviewSlot = AcquireArrowSlot(Cell, Command, Direction);
		mPreviewCell = Cell;

		if (mPreviewSlot < 0) {
			return false;
		}

		Engine::FEscapeArrowSlot& Slot{mArrowSlots[static_cast<Index_t>(mPreviewSlot)]};
		Slot.mPreview = true;
		RefreshArrowSlotTemplate(Slot);

		return true;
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

		if (!IsValidCommand(Command, Direction) || !CanPlaceCommand(mPreviewCell)) {
			ReleaseArrowSlot(Slot);

			return false;
		}

		Engine::FEscapeGridCell& Cell{mCells[ToIndex(mPreviewCell)]};
		const Engine::EEscapeCommand OldCommand{Cell.mCommand};
		const Engine::EEscapeDirection OldDirection{Cell.mDirection};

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

		// 미리보기에서 벗어나면 기울어 있던 사방 선택 파티클 대신 평평한 화살표 파티클을 띄움
		Engine::FEscapeArrowSlot& Placed{mArrowSlots[static_cast<Index_t>(Slot)]};
		Placed.mPreview = false;
		Placed.mTilt = 0.0f;
		RefreshArrowSlotTemplate(Placed);
		ApplyArrowSlotTransform(Placed);

		if (Cell.mCommand != OldCommand || Cell.mDirection != OldDirection) {
			NotifyCellInfoChanged(mPreviewCell);
		}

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

	Int32 AEscapeGrid::GetGridDepth() const {
		return mGridDepth;
	}

	bool AEscapeGrid::SetGridDepth(Int32 Depth) {
		if (Depth <= 0 || Depth > 256) {
			return false;
		}

		mGridDepth = Depth;

		return true;
	}

	float AEscapeGrid::GetLayerHeight() const {
		return mLayerHeight;
	}

	bool AEscapeGrid::SetLayerHeight(float Height) {
		if (!std::isfinite(Height) || Height <= 0.01f) {
			return false;
		}

		mLayerHeight = Height;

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

	const Core::FString& AEscapeGrid::GetTurnSelectTemplatePath() const {
		return mTurnSelectTemplatePath;
	}

	bool AEscapeGrid::SetTurnSelectTemplatePath(const Core::FString& Path) {
		if (Path.find('\0') != Core::FString::npos) {
			return false;
		}

		mTurnSelectTemplatePath = Path;

		return true;
	}

	float AEscapeGrid::GetPreviewTiltAngle() const {
		return mPreviewTiltAngle;
	}

	bool AEscapeGrid::SetPreviewTiltAngle(float Angle) {
		if (!std::isfinite(Angle) || Angle < -89.0f || Angle > 89.0f) {
			return false;
		}

		mPreviewTiltAngle = Angle;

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

	Index_t AEscapeGrid::ToIndex(const Engine::FEscapeCellIndex& Cell) const {
		const Index_t Layer{static_cast<Index_t>(Cell.mZ) * static_cast<Index_t>(mGridHeight) + static_cast<Index_t>(Cell.mY)};

		return Layer * static_cast<Index_t>(mGridWidth) + static_cast<Index_t>(Cell.mX);
	}

	float AEscapeGrid::GetLayerBottom(Int32 Z) const {
		return mGridOrigin.z + static_cast<float>(Z) * mLayerHeight;
	}

	Engine::EEscapeTileType AEscapeGrid::ClassifyCell(const Engine::FEscapeCellIndex& Cell, Engine::EEscapeDirection Moving, bool SideStairsIsWall) const {
		const Engine::FEscapeGridCell* Data{GetCell(Cell)};

		if (Data == nullptr) {
			return Engine::EEscapeTileType::Empty;
		}

		if (Data->mSolid) {
			return Engine::EEscapeTileType::Wall;
		}

		if (!Data->mWalkable) {
			return Engine::EEscapeTileType::Empty;
		}

		switch (Data->mCommand) {
		case Engine::EEscapeCommand::Turn:
			return ToArrowTileType(Data->mDirection);
		case Engine::EEscapeCommand::Jump:
			return Engine::EEscapeTileType::Jump;
		case Engine::EEscapeCommand::HighJump:
			return Engine::EEscapeTileType::HighJump;
		default:
			break;
		}

		if (Data->mStairs) {
			if (Moving == Data->mRiseDirection) {
				return Engine::EEscapeTileType::StairsUp;
			}

			if (Moving == Opposite(Data->mRiseDirection)) {
				return Engine::EEscapeTileType::StairsDown;
			}

			// 계단을 옆에서 들어가면 옆면에 막힘. 계단 위에서 옆을 보고 있으면 오르는 계단으로 돌려주고 방향은 Transform 회전으로 알림
			return SideStairsIsWall ? Engine::EEscapeTileType::Wall : Engine::EEscapeTileType::StairsUp;
		}

		return Engine::EEscapeTileType::Flat;
	}

	Engine::FEscapeTileInfo AEscapeGrid::MakeTileInfo(const Engine::FEscapeCellIndex& Cell, Engine::EEscapeTileType Type) const {
		Engine::FEscapeTileInfo Info{};
		Info.mType = Type;
		Info.mCell = Cell;

		const FVector Scale{mCellSize, mCellSize, mLayerHeight};
		const float CenterX{mGridOrigin.x + (static_cast<float>(Cell.mX) + 0.5f) * mCellSize};
		const float CenterY{mGridOrigin.y + (static_cast<float>(Cell.mY) + 0.5f) * mCellSize};
		const Engine::FEscapeGridCell* Data{GetCell(Cell)};

		// 비어 있거나 막힌 칸은 칸 중심
		if (Data == nullptr || !Data->mWalkable || Type == Engine::EEscapeTileType::Empty || Type == Engine::EEscapeTileType::Wall) {
			const FVector Location{CenterX, CenterY, GetLayerBottom(Cell.mZ) + mLayerHeight * 0.5f};
			Info.mTransform = FTransform{Location, FQuat{FRotator{0.0f, 0.0f, 0.0f}}, Scale};

			return Info;
		}

		float Yaw{};

		if (Data->mStairs) {
			Yaw = Engine::EscapeDirection::ToYaw(Data->mRiseDirection);
		} else if (Data->mCommand == Engine::EEscapeCommand::Turn) {
			Yaw = Engine::EscapeDirection::ToYaw(Data->mDirection);
		}

		Info.mTransform = FTransform{FVector{CenterX, CenterY, Data->mHeight}, FQuat{FRotator{0.0f, Yaw, 0.0f}}, Scale};
		Info.mFlow = Data->mFlow;

		return Info;
	}

	Engine::FEscapeTileInfo AEscapeGrid::MakeWallInfo(const Engine::FEscapeCellIndex& Cell, const Engine::FEscapeCellIndex& From) const {
		Engine::FEscapeTileInfo Info{};
		Info.mType = Engine::EEscapeTileType::Wall;
		Info.mCell = Cell;

		const Int32 DX{Cell.mX - From.mX};
		const Int32 DY{Cell.mY - From.mY};
		const Int32 DZ{Cell.mZ - From.mZ};
		const FVector Center{mGridOrigin.x + (static_cast<float>(Cell.mX) + 0.5f) * mCellSize, mGridOrigin.y + (static_cast<float>(Cell.mY) + 0.5f) * mCellSize,
			GetLayerBottom(Cell.mZ) + mLayerHeight * 0.5f};
		FVector Location{Center};
		FRotator Rotation{0.0f, 0.0f, 0.0f};

		if (DX != 0 || DY != 0) {
			// 옆 벽: From 쪽 옆면 중심, 앞이 From 쪽 수평 방향
			Location = Center - FVector{static_cast<float>(DX) * mCellSize * 0.5f, static_cast<float>(DY) * mCellSize * 0.5f, 0.0f};
			Rotation = FRotator{0.0f, std::atan2(static_cast<float>(-DY), static_cast<float>(-DX)) * 180.0f / 3.14159265358979323846f, 0.0f};
		} else if (DZ > 0) {
			// 천장: 아랫면 중심, 앞이 아래
			Location = Center - FVector{0.0f, 0.0f, mLayerHeight * 0.5f};
			Rotation = FRotator{-90.0f, 0.0f, 0.0f};
		} else if (DZ < 0) {
			// 받쳐 주는 지형: 윗면 중심, 앞이 위
			Location = Center + FVector{0.0f, 0.0f, mLayerHeight * 0.5f};
			Rotation = FRotator{90.0f, 0.0f, 0.0f};
		}

		Info.mTransform = FTransform{Location, FQuat{Rotation}, FVector{mCellSize, mCellSize, mLayerHeight}};

		return Info;
	}

	Engine::FEscapeTileInfo AEscapeGrid::QueryHorizontalNeighbor(const Engine::FEscapeCellIndex& Current, Engine::EEscapeDirection Direction) const {
		Int32 DX{};
		Int32 DY{};
		Engine::EscapeDirection::ToCellOffset(Direction, DX, DY);

		Engine::FEscapeCellIndex Target{Current.mX + DX, Current.mY + DY, Current.mZ};

		// 올라가는 계단의 끝은 한 층 위 칸으로 이어짐
		if (const Engine::FEscapeGridCell* CurrentCell{GetCell(Current)};
			CurrentCell != nullptr && CurrentCell->mWalkable && CurrentCell->mStairs && CurrentCell->mRiseDirection == Direction) {
			++Target.mZ;
		}

		const Engine::EEscapeTileType Type{ClassifyCell(Target, Direction, true)};

		if (Type == Engine::EEscapeTileType::Wall) {
			return MakeWallInfo(Target, Current);
		}

		// 내려가는 계단은 위층에서 보면 칸이 비어 있으므로, 바로 아래 칸이 이쪽으로 올라오는 계단이면 그 계단으로 이어줌
		if (Type == Engine::EEscapeTileType::Empty) {
			const Engine::FEscapeCellIndex Below{Target.mX, Target.mY, Target.mZ - 1};
			const Engine::FEscapeGridCell* BelowCell{GetCell(Below)};

			if (BelowCell != nullptr && BelowCell->mWalkable && BelowCell->mStairs && BelowCell->mRiseDirection == Opposite(Direction)) {
				return MakeTileInfo(Below, Engine::EEscapeTileType::StairsDown);
			}
		}

		return MakeTileInfo(Target, Type);
	}

	Int32 AEscapeGrid::AcquireArrowSlot(const Engine::FEscapeCellIndex& Cell, Engine::EEscapeCommand Command, Engine::EEscapeDirection Direction) {
		if (!IsValidCell(Cell) || Command == Engine::EEscapeCommand::None) {
			return -1;
		}

		Int32 Index{-1};

		for (Index_t Candidate{}; Candidate < mArrowSlots.size(); ++Candidate) {
			const Engine::FEscapeArrowSlot& Slot{mArrowSlots[Candidate]};

			if (!Slot.mInUse && !Slot.mRemoving && Slot.mComponent.IsValid()) {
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
		Slot.mFloorCenter = GetCellCenter(Cell);
		Slot.mCommand = Command;
		Slot.mDirection = Direction;
		Slot.mAppearElapsed = 0.0f;
		Slot.mPreview = false;
		Slot.mTilt = 0.0f;
		ApplyArrowSlotTransform(Slot);

		if (Engine::UParticleSystemComponent* Component{Slot.mComponent.Get()}) {
			const Core::FString& TemplatePath{GetSlotTemplatePath(Slot)};

			if (Component->GetTemplatePath() != TemplatePath) {
				Component->SetTemplatePath(TemplatePath);
			}

			Component->SetHiddenInGame(false);
			Component->ActivateSystem(true);
		}

		return Index;
	}

	void AEscapeGrid::ReleaseArrowSlot(Int32 Index, bool Animate) {
		if (!IsValidArrowSlot(Index)) {
			return;
		}

		Engine::FEscapeArrowSlot& Slot{mArrowSlots[static_cast<Index_t>(Index)]};
		Slot.mInUse = false;
		Slot.mCommand = Engine::EEscapeCommand::None;

		// 방향은 가라앉는 동안 그대로 보이도록 연출일 때는 남겨 둠
		if (Animate && Slot.mComponent.IsValid()) {
			// 등장이 다 끝나기 전에 지워도 지금 모습에서 이어서 작아지게 시작 진행도를 잡음
			const float Linear{mArrowAppearDuration > 0.0f ? std::clamp(Slot.mAppearElapsed / mArrowAppearDuration, 0.0f, 1.0f) : 1.0f};
			const float Inverse{1.0f - Linear};

			Slot.mRemoving = true;
			Slot.mRemoveElapsed = 0.0f;
			Slot.mRemoveStartProgress = 1.0f - Inverse * Inverse * Inverse;

			return;
		}

		Slot.mDirection = Engine::EEscapeDirection::None;
		Slot.mPreview = false;
		Slot.mTilt = 0.0f;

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
		// 놓인 명령의 방향을 바꿀 때 방향이 없던 슬롯이면 화살표로 바뀜
		RefreshArrowSlotTemplate(Slot);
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
		RefreshArrowSlotTemplate(Slot);
		ApplyArrowSlotTransform(Slot);
	}

	void AEscapeGrid::RefreshArrowSlotTemplate(const Engine::FEscapeArrowSlot& Slot) const {
		Engine::UParticleSystemComponent* Component{Slot.mComponent.Get()};

		if (Component == nullptr) {
			return;
		}

		const Core::FString& TemplatePath{GetSlotTemplatePath(Slot)};

		if (Component->GetTemplatePath() != TemplatePath) {
			Component->SetTemplatePath(TemplatePath);
			Component->ActivateSystem(true);
		}
	}

	const Core::FString& AEscapeGrid::GetSlotTemplatePath(const Engine::FEscapeArrowSlot& Slot) const {
		switch (Slot.mCommand) {
			case Engine::EEscapeCommand::Jump:
				return mJumpTemplatePath;
			case Engine::EEscapeCommand::HighJump:
				return mHighJumpTemplatePath;
			default:
				return Slot.mPreview || Slot.mDirection == Engine::EEscapeDirection::None ? mTurnSelectTemplatePath : mArrowTemplatePath;
		}
	}

	float AEscapeGrid::GetArrowSlotTargetTilt(const Engine::FEscapeArrowSlot& Slot) const {
		// 방향을 고른 방향 전환 미리보기(사방 선택 파티클)만 기울어짐. 확정되었거나 점프 계열이면 평평
		const bool Tilted{Slot.mPreview && Engine::EscapeCommand::UsesDirection(Slot.mCommand) && Slot.mDirection != Engine::EEscapeDirection::None};

		return Tilted ? mPreviewTiltAngle : 0.0f;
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

		float Progress{};

		if (Slot.mRemoving) {
			// 사라지는 진행도. 등장(ease-out)을 거꾸로 돌린 ease-in 으로 처음엔 천천히 가라앉다 빠르게 작아짐
			const float Linear{std::clamp(Slot.mRemoveElapsed / ArrowRemoveDuration, 0.0f, 1.0f)};
			Progress = Slot.mRemoveStartProgress * (1.0f - Linear * Linear * Linear);
		} else {
			// 등장 진행도. 빠르게 올라오다 끝에서 부드럽게 멈추도록 ease-out 적용
			const float Linear{mArrowAppearDuration > 0.0f ? std::clamp(Slot.mAppearElapsed / mArrowAppearDuration, 0.0f, 1.0f) : 1.0f};
			const float Inverse{1.0f - Linear};
			Progress = 1.0f - Inverse * Inverse * Inverse;
		}

		const float Scale{std::max(Progress, MinArrowScale)};
		const FVector Location{Slot.mFloorCenter + FVector{0.0f, 0.0f, mArrowHeightOffset * Progress}};
		// 메시 앞(+X)이 방향 쪽이므로, Pitch 를 음수로 주면 고른 방향 쪽이 아래로 기울어짐
		const FRotator Rotation{-Slot.mTilt, Engine::EscapeDirection::ToYaw(Slot.mDirection), 0.0f};

		// 파티클은 로컬 스페이스라 컴포넌트 위치/회전/스케일을 그대로 따라감
		Component->SetTransform(FTransform{Location, FQuat{Rotation}, FVector{Scale, Scale, Scale}});
	}

	bool AEscapeGrid::IsValidArrowSlot(Int32 Index) const {
		return Index >= 0 && static_cast<Index_t>(Index) < mArrowSlots.size() && mArrowSlots[static_cast<Index_t>(Index)].mInUse;
	}

}
