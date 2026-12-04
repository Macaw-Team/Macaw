#include "Engine/GameLogic/UEscapeGridDebugComponent.h"
#include "Core/Math/FBox.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/FPrimitiveDrawInterface.h"
#include "Engine/GameLogic/AEscapeGrid.h"
#include "PhysicsRuntime/CollisionTypes.h"

#include <algorithm>

namespace Engine {

	namespace {
		// 바닥 면과 겹쳐 깜빡이지 않도록 선을 띄우는 높이(m)
		constexpr float LineLift{0.05f};

		// 이웃 칸과 선이 겹치지 않도록 칸 테두리를 안쪽으로 들이는 거리(m)
		constexpr float CellInset{0.08f};

		constexpr float LineThickness{1.5f};

		// 명령이 놓인 칸의 색
		const FVector CommandCellColor{1.0f, 0.75f, 0.2f};
	}

	UEscapeGridDebugComponent::UEscapeGridDebugComponent() {
		SetCollisionPreset(PhysicsRuntime::ECollisionPreset::NoCollision);
		SetGenerateOverlapEvents(false);
		// 게임 뷰포트는 HiddenInGame 이 꺼진 셰이프만 그리므로 꺼 두고, 표시 여부는 격자의 ShowDebugGrid 로 정함
		SetHiddenInGame(false);
		SetDrawOnlyIfSelected(false);
		SetShapeColor({0.3f, 0.85f, 1.0f, 0.8f});
	}

	UEscapeGridDebugComponent::~UEscapeGridDebugComponent() = default;

	FBox UEscapeGridDebugComponent::CalcLocalBounds() const {
		const Engine::AEscapeGrid* Grid{CoreUObject::Cast<Engine::AEscapeGrid>(GetOwner())};

		if (Grid == nullptr) {
			return FBox{FVector{-0.5f, -0.5f, -0.5f}, FVector{0.5f, 0.5f, 0.5f}};
		}

		const FVector Location{GetTransform().mLocation};
		const FVector& Origin{Grid->GetGridOrigin()};
		const float SizeX{static_cast<float>(Grid->GetGridWidth()) * Grid->GetCellSize()};
		const float SizeY{static_cast<float>(Grid->GetGridHeight()) * Grid->GetCellSize()};

		return FBox{FVector{Origin.x - Location.x, Origin.y - Location.y, Origin.z - Location.z - 0.5f},
			FVector{Origin.x - Location.x + SizeX, Origin.y - Location.y + SizeY, Origin.z - Location.z + 0.5f}};
	}

	void UEscapeGridDebugComponent::DrawShape(Engine::FPrimitiveDrawInterface& DrawInterface, const FVector& Color, float Opacity) const {
		const Engine::AEscapeGrid* Grid{CoreUObject::Cast<Engine::AEscapeGrid>(GetOwner())};

		if (Grid == nullptr || !Grid->IsDebugGridVisible()) {
			return;
		}

		const Int32 Width{Grid->GetGridWidth()};
		const Int32 Height{Grid->GetGridHeight()};
		const float CellSize{Grid->GetCellSize()};
		const FVector& Origin{Grid->GetGridOrigin()};

		// 지형을 아직 읽지 않았으면(에디터) 격자 전체를 원점 높이에 그림
		if (!Grid->HasCells()) {
			const float Z{Origin.z + LineLift};
			const float SizeX{static_cast<float>(Width) * CellSize};
			const float SizeY{static_cast<float>(Height) * CellSize};

			for (Int32 X{}; X <= Width; ++X) {
				const float LineX{Origin.x + static_cast<float>(X) * CellSize};
				DrawInterface.DrawLine({LineX, Origin.y, Z}, {LineX, Origin.y + SizeY, Z}, Color, true, LineThickness, Opacity);
			}

			for (Int32 Y{}; Y <= Height; ++Y) {
				const float LineY{Origin.y + static_cast<float>(Y) * CellSize};
				DrawInterface.DrawLine({Origin.x, LineY, Z}, {Origin.x + SizeX, LineY, Z}, Color, true, LineThickness, Opacity);
			}

			return;
		}

		// 플레이 중에는 걷기 가능한 칸만 각자의 바닥 높이에 그림
		const float Half{std::max(0.0f, CellSize * 0.5f - CellInset)};

		for (Int32 Y{}; Y < Height; ++Y) {
			for (Int32 X{}; X < Width; ++X) {
				const Engine::FEscapeGridCell* Cell{Grid->GetCell(X, Y)};

				if (Cell == nullptr || !Cell->mWalkable) {
					continue;
				}

				const FVector Center{Grid->GetCellCenter(X, Y) + FVector{0.0f, 0.0f, LineLift}};
				const FVector& CellColor{Cell->mCommand != Engine::EEscapeCommand::None ? CommandCellColor : Color};
				const FVector Corner0{Center.x - Half, Center.y - Half, Center.z};
				const FVector Corner1{Center.x + Half, Center.y - Half, Center.z};
				const FVector Corner2{Center.x + Half, Center.y + Half, Center.z};
				const FVector Corner3{Center.x - Half, Center.y + Half, Center.z};

				DrawInterface.DrawLine(Corner0, Corner1, CellColor, true, LineThickness, Opacity);
				DrawInterface.DrawLine(Corner1, Corner2, CellColor, true, LineThickness, Opacity);
				DrawInterface.DrawLine(Corner2, Corner3, CellColor, true, LineThickness, Opacity);
				DrawInterface.DrawLine(Corner3, Corner0, CellColor, true, LineThickness, Opacity);
			}
		}
	}

	void UEscapeGridDebugComponent::UpdateBodySetup(PhysicsRuntime::FKAggregateGeom& Geometry) const {
		// 그리기 전용이라 충돌 형상이 없음
		(void)Geometry;
	}

}
