#pragma once

#include "Core/Math/FTransform.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/APlayerController.h"
#include "Engine/GameLogic/AEscapeGrid.h"
#include "AEscapeController.generated.h"

namespace Engine {

	// 군중 탈출 게임의 플레이어 컨트롤러. 빙의한 폰이 맵 밖으로 떨어지면 마지막으로 밟은 안전한 칸의 중심으로 되돌림.
	// 안전한 칸: 디딜 바닥이 있고, 컨베이어 흐름과 놓인 명령이 없는 격자 칸. 아직 밟은 적이 없으면 시작 위치
	UCLASS()
	class AEscapeController : public Engine::APlayerController {
		GENERATED_BODY()

	public:
		AEscapeController();
		~AEscapeController() override;

	public:
		void BeginPlay() override;
		void Tick(float DeltaTime) override;
		void EndPlay() override;

		// 현재 폰을 마지막으로 밟은 안전한 칸(없으면 시작 위치)으로 되돌리고 이동 속도를 초기화
		// 용암처럼 Respawn Z가 올라오므로 바닥이 Respawn Z보다 RespawnClearance 이상 높은 칸만 씀.
		// 최근 칸이 모두 낮으면 시작 위치, 시작 위치도 낮으면 마지막 칸에서 가장 가까운 높은 안전한 칸으로 되돌림
		bool RespawnPawn();

		// 목숨이 남아 되살아날 때 새 개가 떨어질 자리. RespawnPawn 과 같은 안전한 칸 규칙에 쓰되,
		// 용암에 잠긴 칸을 피하도록 바닥이 MinFloorZ 이상인 칸만 고름(Respawn Z 는 건드리지 않음). 폰의 위치는 옮기지 않음
		// 그런 칸이 하나도 없으면 false(OutTransform 은 쓰지 말 것). 되살아날 곳이 없다는 뜻이다
		bool TryResolveReviveTransform(float MinFloorZ, FTransform& OutTransform);

		float GetRespawnZ() const;
		bool SetRespawnZ(float Z);

	private:
		// 최근에 밟은 안전한 칸 하나. 부활할 때 그 사이 칸이 바뀌었는지(명령을 놓았는지) 다시 확인함
		struct FSafeCell {
			Engine::FEscapeCellIndex mCell{};
			// 칸 바닥에서 폰 위치(캡슐 중심)까지의 높이(m)
			float mHeightAboveFloor{};
			float mYaw{};
		};

	private:
		void CaptureSpawnIfPawnChanged();
		// OutFound 가 있으면 조건에 맞는 칸을 찾았는지(못 찾고 가장 높은 칸/시작 위치로 대신했으면 false) 담음
		FTransform ResolveRespawnTransform(bool* OutFound = nullptr);
		// 칸 중심 위로 HeightAboveFloor 만큼 띄운 부활 위치
		FTransform MakeRespawnTransform(const Engine::AEscapeGrid& Grid, const Engine::FEscapeCellIndex& Cell, float HeightAboveFloor, float Yaw) const;
		// 바닥이 Respawn Z보다 충분히 높은 안전한 칸 중 Reference에서 가장 가까운 칸. 그런 칸이 없으면 가장 높은 안전한 칸(없으면 시작 위치)
		FTransform ResolveNearestRespawnTransform(const Engine::AEscapeGrid& Grid, const FVector& Reference, bool* OutFound = nullptr) const;
		// 바닥 높이가 Respawn Z보다 RespawnClearance 이상 높은지
		bool IsFloorAboveRespawnZ(float FloorZ) const;
		// 폰 캡슐 반 높이(바닥에서 캡슐 중심까지). 캡슐이 없으면 0
		float GetPawnHalfHeight() const;
		// 폰이 안전한 칸 위에 서 있으면 그 칸을 기록
		void RecordSafeCell();
		bool IsSafeCell(const Engine::AEscapeGrid& Grid, const Engine::FEscapeCellIndex& Cell) const;
		Engine::AEscapeGrid* ResolveGrid();

	private:
		// 폰 위치가 이 높이(m)보다 낮아지면 부활
		UPROPERTY(Edit, Serialize, Category = "Escape", Getter = GetRespawnZ, Setter = SetRespawnZ)
		float mRespawnZ{-10.0f};

		// 부활할 칸의 바닥이 Respawn Z보다 이만큼(m) 높아야 함. 용암이 올라오는 동안 부활하자마자 다시 잠기지 않게 함
		UPROPERTY(Edit, Serialize, Category = "Escape")
		float mRespawnClearance{1.5f};

		CoreUObject::TObjectRef<Engine::APawn> mSpawnedPawn{};
		FTransform mSpawnTransform{};
		CoreUObject::TObjectRef<Engine::AEscapeGrid> mGrid{};

		// 최근에 밟은 서로 다른 안전한 칸들(뒤가 최신). 마지막 칸에 나중에 명령이 놓여도 그 앞 칸으로 돌아갈 수 있게 몇 칸 들고 있음
		Core::TArray<FSafeCell> mSafeCells{};
	};

}
