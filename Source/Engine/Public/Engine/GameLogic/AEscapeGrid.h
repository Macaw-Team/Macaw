#pragma once

#include "Core/Math/FTransform.h"
#include "Core/Math/FVector.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TDelegate.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/AActor.h"
#include "Engine/Crowd/CrowdTypes.h"
#include "Engine/GameLogic/EEscapeCommand.h"
#include "Engine/GameLogic/EEscapeDirection.h"
#include "AEscapeGrid.generated.h"

namespace Engine {

	class UParticleSystemComponent;

	// 복셀 칸 번호. X = 동(+X), Y = 북(+Y), Z = 층(위로 증가)
	struct FEscapeCellIndex {
		Int32 mX{};
		Int32 mY{};
		Int32 mZ{};

		bool operator==(const FEscapeCellIndex& Other) const {
			return mX == Other.mX && mY == Other.mY && mZ == Other.mZ;
		}
	};

	// 칸을 보는 쪽에서 본 발판 종류
	enum class EEscapeTileType : Uint8 {
		// 발 디딜 곳이 없음(낭떠러지). 격자 밖도 여기에 해당
		Empty,
		// 지형으로 막혀 들어갈 수 없음. 위쪽이면 천장, 아래쪽이면 받쳐 주는 지형
		Wall,
		Flat,
		// 보는 쪽 진행 방향으로 올라가는/내려가는 계단
		StairsUp,
		StairsDown,
		Jump,
		HighJump,
		ArrowEast,
		ArrowWest,
		ArrowSouth,
		ArrowNorth,
	};

	// 현재 칸 기준 이웃 칸 방향
	enum class EEscapeNeighbor : Uint8 {
		East,
		West,
		North,
		South,
		Up,
		Down,
		Count,
	};

	// 칸 하나의 조회 결과
	struct FEscapeTileInfo {
		Engine::EEscapeTileType mType{Engine::EEscapeTileType::Empty};

		// 발판: 위치 = 바닥 중심, 회전 = 화살표 방향 또는 계단이 올라가는 방향(그 외 0)
		// 벽: 위치 = 현재 칸과 맞닿은 면의 중심, 회전 = 앞(+X)이 현재 칸 쪽을 향함
		// 비어 있음: 위치 = 칸 중심
		// 스케일은 모두 칸 크기 (CellSize, CellSize, LayerHeight)
		FTransform mTransform{};

		Engine::FEscapeCellIndex mCell{};

		// 발판 위 컨베이어가 미는 속도(m/s, XY). 컨베이어가 없거나 발판이 아니면 0. 타입과 별개라 화살표·계단과 겹칠 수 있음
		FVector mFlow{};
	};

	// 엔티티 위치 기준 현재 칸과 6방향 이웃 칸
	struct FEscapeNeighborhood {
		Engine::FEscapeTileInfo mCurrent{};
		Engine::FEscapeTileInfo mNeighbors[static_cast<Uint8>(Engine::EEscapeNeighbor::Count)]{};

		const Engine::FEscapeTileInfo& Get(Engine::EEscapeNeighbor Neighbor) const {
			return mNeighbors[static_cast<Uint8>(Neighbor)];
		}
	};

	// 복셀 격자 한 칸의 런타임 데이터
	struct FEscapeGridCell {
		// 지형이 칸을 위까지 채워 들어갈 수 없음
		bool mSolid{};

		// 막히지 않았고 칸 안(바닥면 포함)에 디딜 바닥이 있음
		bool mWalkable{};

		// 칸 중심의 바닥 높이(m). 계단은 칸 가운데 높이
		float mHeight{};

		// 계단이면 올라가는 방향과 칸 한 변을 지나며 오르는 높이(m)
		bool mStairs{};
		Engine::EEscapeDirection mRiseDirection{Engine::EEscapeDirection::None};
		float mRise{};

		// 이 칸 위의 사람을 미는 수평 흐름 속도(m/s). 컨베이어가 없으면 영벡터
		FVector mFlow{};

		// 플레이어가 놓은 명령. None 이면 비어 있음
		Engine::EEscapeCommand mCommand{Engine::EEscapeCommand::None};

		// 방향 전환(Turn) 명령의 방향. 점프 계열은 사용하지 않음
		Engine::EEscapeDirection mDirection{Engine::EEscapeDirection::None};

		// 명령을 보여주는 파티클 슬롯 인덱스. 없으면 -1
		Int32 mArrowSlot{-1};
	};

	// 명령 하나를 보여주는 파티클 컴포넌트 슬롯. 해제해도 컴포넌트는 지우지 않고 다음 명령에 재사용
	struct FEscapeArrowSlot {
		CoreUObject::TObjectRef<Engine::UParticleSystemComponent> mComponent{};
		bool mInUse{};

		// 칸 바닥 중심, 명령 종류와 방향
		FVector mFloorCenter{};
		Engine::EEscapeCommand mCommand{Engine::EEscapeCommand::None};
		Engine::EEscapeDirection mDirection{Engine::EEscapeDirection::None};

		// 바닥에서 커지며 떠오르는 등장 연출 진행 시간(초)
		float mAppearElapsed{};

		// 지워지는 중(칸에서는 이미 떨어졌고 가라앉으며 작아지는 연출이 끝나면 빈 슬롯이 됨)
		bool mRemoving{};
		// 사라지는 연출 진행 시간(초)과 시작할 때의 등장 진행도(0~1)
		float mRemoveElapsed{};
		float mRemoveStartProgress{1.0f};

		// 배치 미리보기 슬롯인지. 방향 전환 미리보기는 사방 선택 파티클이고, 방향을 고르면 그 방향으로 기울어짐
		bool mPreview{};

		// 지금 기울어진 각도(도). 목표 각도로 부드럽게 따라감
		float mTilt{};
	};

	// 맵의 격자 설정을 들고, 게임 시작 시 지형을 읽어 칸 배열을 만들고, 플레이어가 놓은 명령과 화살표 파티클(컴포넌트 풀)을 관리
	UCLASS()
	class AEscapeGrid : public Engine::AActor {
		GENERATED_BODY()

	public:
		// 칸 정보(놓인 명령)가 바뀌었을 때. 보낸 격자, 칸 번호, 바뀐 뒤의 칸 데이터를 전달함.
		// 명령 배치·덮어쓰기·해제·미리보기 확정·전체 지우기에서 실제로 값이 바뀐 칸마다 한 번씩 부름
		using FCellInfoChangedDelegate = CoreUObject::TDelegate<Engine::AEscapeGrid*, const Engine::FEscapeCellIndex&, const Engine::FEscapeGridCell&>;

	public:
		AEscapeGrid();
		~AEscapeGrid() override;

	public:
		bool InitializeDefaultComponents() override;
		void BeginPlay() override;
		void Tick(float DeltaTime) override;
		void EndPlay() override;

		// 월드에 배치된 첫 번째 격자를 찾음
		static Engine::AEscapeGrid* Find(const Engine::UWorld* World);

		// 맵 지형을 다시 읽어 칸 배열을 만듦. 놓인 명령은 모두 지워짐
		void RebuildCells();

		// 지형을 읽어 칸 배열이 만들어졌는지(플레이 중)
		bool HasCells() const;
		bool IsValidCell(const Engine::FEscapeCellIndex& Cell) const;
		const Engine::FEscapeGridCell* GetCell(const Engine::FEscapeCellIndex& Cell) const;

		// 발 위치가 서 있는 칸. 발 높이가 속한 층을 쓰되, 그 칸에 바닥이 없고 바로 아래 칸 바닥이 발과 가까우면(계단 꼭대기 등) 아래 칸.
		// 격자 밖이면 false 이지만 OutCell 에는 계산한 번호가 들어 있음
		bool WorldToCell(const FVector& Location, Engine::FEscapeCellIndex& OutCell) const;

		// 칸 중심의 바닥 위치. 바닥이 없으면 칸 바닥면 높이
		FVector GetCellCenter(const Engine::FEscapeCellIndex& Cell) const;

		// 칸 안 수평 위치(X, Y)의 바닥 높이. 계단은 올라가는 방향으로 보간
		float GetFloorHeight(const Engine::FEscapeCellIndex& Cell, float X, float Y) const;

		// 칸의 흐름 속도(m/s, 수평). 컨베이어가 없거나 격자 밖이면 영벡터. 군중과 플레이어가 이동에 더함
		FVector GetCellFlow(const Engine::FEscapeCellIndex& Cell) const;
		// 월드 위치가 서 있는 칸의 흐름 속도
		FVector GetFlowAt(const FVector& Location) const;

		// 엔티티 위치와 진행 방향으로 현재 칸과 6방향 이웃 칸의 발판 종류와 Transform 을 구함.
		// 계단의 올라감/내려감은 현재 칸은 Heading, 이웃 칸은 그 이웃으로 가는 방향 기준. 칸 배열이 없으면 false
		bool QueryNeighborhood(const FVector& Location, Engine::ECrowdHeading Heading, Engine::FEscapeNeighborhood& Out) const;

		// 발 위치에서 수평 거리 MaxDistance 이내, 높이 차 MaxStepHeight 이내의 가장 가까운 걷기 가능 칸
		bool FindBestCell(const FVector& FootLocation, float MaxDistance, Engine::FEscapeCellIndex& OutCell) const;

		// 명령 조회/배치/해제. Direction 은 Turn 에서만 쓰고 점프 계열은 무시. 계단 칸에는 놓을 수 없음
		Engine::EEscapeCommand GetCommand(const Engine::FEscapeCellIndex& Cell) const;
		Engine::EEscapeDirection GetCommandDirection(const Engine::FEscapeCellIndex& Cell) const;
		bool CanPlaceCommand(const Engine::FEscapeCellIndex& Cell) const;
		bool PlaceCommand(const Engine::FEscapeCellIndex& Cell, Engine::EEscapeCommand Command, Engine::EEscapeDirection Direction);
		bool RemoveCommand(const Engine::FEscapeCellIndex& Cell);
		// 놓인 명령과 미리보기를 모두 지움
		void ClearCommands();
		Int32 GetCommandCount() const;

		// 칸 정보가 바뀔 때 부르는 델리게이트. 이미 그 칸에 들어와 있는 엔티티가 바뀐 정보를 다시 받게 할 때 구독
		FCellInfoChangedDelegate& GetOnCellInfoChanged();

		// 배치 미리보기. 한 번에 하나만 있으며, 확정하면 미리보기 파티클을 그대로 그 칸의 파티클로 넘겨 깜빡이지 않음.
		// 방향 전환은 미리보기 내내 사방 선택 파티클을 띄우고, 방향을 정하면 그 파티클이 그 방향으로 기울어짐.
		// 확정하면 평평한 화살표 파티클로 바뀜. 방향 없이 확정하면 놓이지 않음
		bool BeginPreview(const Engine::FEscapeCellIndex& Cell, Engine::EEscapeCommand Command, Engine::EEscapeDirection Direction);
		bool HasPreview() const;
		Engine::EEscapeCommand GetPreviewCommand() const;
		void SetPreviewCommand(Engine::EEscapeCommand Command);
		Engine::EEscapeDirection GetPreviewDirection() const;
		void SetPreviewDirection(Engine::EEscapeDirection Direction);
		bool ConfirmPreview();
		void CancelPreview();

		float GetCellSize() const;
		bool SetCellSize(float Size);

		const FVector& GetGridOrigin() const;
		bool SetGridOrigin(const FVector& Origin);

		Int32 GetGridWidth() const;
		bool SetGridWidth(Int32 Width);

		Int32 GetGridHeight() const;
		bool SetGridHeight(Int32 Height);

		Int32 GetGridDepth() const;
		bool SetGridDepth(Int32 Depth);

		float GetLayerHeight() const;
		bool SetLayerHeight(float Height);

		Int32 GetMaxCommands() const;
		bool SetMaxCommands(Int32 MaxCommands);

		float GetMaxStepHeight() const;
		bool SetMaxStepHeight(float Height);

		const Core::FString& GetArrowTemplatePath() const;
		bool SetArrowTemplatePath(const Core::FString& Path);

	private:
		Index_t ToIndex(const Engine::FEscapeCellIndex& Cell) const;
		// 칸 정보가 바뀌었음을 구독자에게 알림
		void NotifyCellInfoChanged(const Engine::FEscapeCellIndex& Cell);
		// 층 Z 의 바닥면 높이
		float GetLayerBottom(Int32 Z) const;
		// 월드의 컨베이어가 덮는 칸에 흐름을 기록
		void ApplyConveyors();

		// 칸을 진행 방향 Moving 으로 들어가는 쪽에서 본 발판 종류. SideStairsIsWall 이면 계단 옆면은 벽으로 봄
		Engine::EEscapeTileType ClassifyCell(const Engine::FEscapeCellIndex& Cell, Engine::EEscapeDirection Moving, bool SideStairsIsWall) const;
		// 발판/비어 있음 칸의 조회 결과
		Engine::FEscapeTileInfo MakeTileInfo(const Engine::FEscapeCellIndex& Cell, Engine::EEscapeTileType Type) const;
		// From 칸에서 본 Wall 칸의 조회 결과. 맞닿은 면 중심에 두고 From 쪽을 향하게 함
		Engine::FEscapeTileInfo MakeWallInfo(const Engine::FEscapeCellIndex& Cell, const Engine::FEscapeCellIndex& From) const;
		// 현재 칸에서 수평 방향 Direction 으로 이웃한 칸. 계단 오르내림 보정 포함
		Engine::FEscapeTileInfo QueryHorizontalNeighbor(const Engine::FEscapeCellIndex& Current, Engine::EEscapeDirection Direction) const;

		// 빈 슬롯을 켜서 칸에 화살표를 띄움. 빈 슬롯이 없으면 컴포넌트를 하나 추가. 실패하면 -1
		Int32 AcquireArrowSlot(const Engine::FEscapeCellIndex& Cell, Engine::EEscapeCommand Command, Engine::EEscapeDirection Direction);
		// 파티클을 지우고 숨겨 빈 슬롯으로 되돌림. Animate 면 등장의 거꾸로(가라앉으며 작아짐)를 보여 준 뒤 되돌림
		void ReleaseArrowSlot(Int32 Slot, bool Animate = false);
		void SetArrowSlotDirection(Int32 Slot, Engine::EEscapeDirection Direction);
		// 명령 종류가 바뀌면 그 종류의 파티클로 바꿔 다시 재생. 등장 연출 진행은 유지
		void SetArrowSlotCommand(Int32 Slot, Engine::EEscapeCommand Command);
		// 슬롯의 명령/방향에 맞는 파티클 템플릿으로 바꿈. 이미 같으면 그대로 둠
		void RefreshArrowSlotTemplate(const Engine::FEscapeArrowSlot& Slot) const;
		// 방향 전환 미리보기(또는 방향이 아직 없는 방향 전환)는 사방 선택 파티클
		const Core::FString& GetSlotTemplatePath(const Engine::FEscapeArrowSlot& Slot) const;
		// 슬롯이 기울어야 할 각도(도)
		float GetArrowSlotTargetTilt(const Engine::FEscapeArrowSlot& Slot) const;
		// 명령 종류가 있고, Turn 이면 방향도 있는지
		static bool IsValidCommand(Engine::EEscapeCommand Command, Engine::EEscapeDirection Direction);
		void ApplyArrowSlotTransform(const Engine::FEscapeArrowSlot& Slot) const;
		bool IsValidArrowSlot(Int32 Slot) const;

	private:
		// 칸 한 변의 길이(m)
		UPROPERTY(Edit, Serialize, Category = "Grid", Getter = GetCellSize, Setter = SetCellSize)
		float mCellSize{4.0f};

		// 칸 (0, 0, 0) 의 남서쪽 아래 모서리 월드 위치. Z 는 0층 바닥면 높이
		UPROPERTY(Edit, Serialize, Category = "Grid", Getter = GetGridOrigin, Setter = SetGridOrigin)
		FVector mGridOrigin{};

		UPROPERTY(Edit, Serialize, Category = "Grid", Getter = GetGridWidth, Setter = SetGridWidth)
		Int32 mGridWidth{16};

		UPROPERTY(Edit, Serialize, Category = "Grid", Getter = GetGridHeight, Setter = SetGridHeight)
		Int32 mGridHeight{16};

		// 층 수
		UPROPERTY(Edit, Serialize, Category = "Grid", Getter = GetGridDepth, Setter = SetGridDepth)
		Int32 mGridDepth{4};

		// 한 층의 높이(m). 큐브와 계단 한 칸의 높이와 같아야 함
		UPROPERTY(Edit, Serialize, Category = "Grid", Getter = GetLayerHeight, Setter = SetLayerHeight)
		float mLayerHeight{2.0f};

		// 칸을 고를 때 허용하는 발과 바닥의 높이 차(m)
		UPROPERTY(Edit, Serialize, Category = "Grid", Getter = GetMaxStepHeight, Setter = SetMaxStepHeight)
		float mMaxStepHeight{1.0f};

		// 동시에 놓을 수 있는 명령 수. 0 이면 무제한
		UPROPERTY(Edit, Serialize, Category = "Commands", Getter = GetMaxCommands, Setter = SetMaxCommands)
		Int32 mMaxCommands{};

		UPROPERTY(Edit, Serialize, Category = "Commands", Meta = (AssetType = "ParticleSystem"), Getter = GetArrowTemplatePath, Setter = SetArrowTemplatePath)
		Core::FString mArrowTemplatePath{"Particles/Arrow/P_Arrow.masset"};

		UPROPERTY(Edit, Serialize, Category = "Commands", Meta = (AssetType = "ParticleSystem"), Getter = GetJumpTemplatePath, Setter = SetJumpTemplatePath)
		Core::FString mJumpTemplatePath{"Particles/Arrow/P_Jump.masset"};

		UPROPERTY(Edit, Serialize, Category = "Commands", Meta = (AssetType = "ParticleSystem"), Getter = GetHighJumpTemplatePath, Setter = SetHighJumpTemplatePath)
		Core::FString mHighJumpTemplatePath{"Particles/Arrow/P_HighJump.masset"};

		// 방향 전환을 놓으며 아직 방향을 고르지 않았을 때 보이는 사방 선택 파티클
		UPROPERTY(Edit, Serialize, Category = "Commands", Meta = (AssetType = "ParticleSystem"), Getter = GetTurnSelectTemplatePath, Setter = SetTurnSelectTemplatePath)
		Core::FString mTurnSelectTemplatePath{"Particles/Arrow/P_TurnSelect.masset"};

		// 방향을 고른 사방 선택 파티클이 그 방향으로 기울어지는 각도(도). 양수면 고른 방향 쪽이 아래로 내려감
		UPROPERTY(Edit, Serialize, Category = "Commands", Getter = GetPreviewTiltAngle, Setter = SetPreviewTiltAngle)
		float mPreviewTiltAngle{30.0f};

		// 화살표를 바닥 위로 띄우는 높이(m)
		UPROPERTY(Edit, Serialize, Category = "Commands", Getter = GetArrowHeightOffset, Setter = SetArrowHeightOffset)
		float mArrowHeightOffset{1.6f};

		// 화살표가 칸 바닥 중심에서 커지며 떠오르는 데 걸리는 시간(초). 0 이면 연출 없이 바로 표시
		UPROPERTY(Edit, Serialize, Category = "Commands", Getter = GetArrowAppearDuration, Setter = SetArrowAppearDuration)
		float mArrowAppearDuration{0.35f};

		// 게임 시작 때 미리 놓는 방향 전환 명령. "X,Y,방향" 또는 "X,Y,Z,방향" 을 ; 로 이음 (방향은 N/E/S/W).
		// Z 를 빼면 그 칸 기둥에서 가장 높은 걸을 수 있는 바닥에 놓음. 예: "4,4,N; 15,4,W"
		// 플레이어 없이 군중이 같은 길을 계속 도는 장면(타이틀 화면 등)에 씀. 비우면 아무것도 놓지 않음
		UPROPERTY(Edit, Serialize, Category = "Preset Commands", Getter = GetPresetCommands, Setter = SetPresetCommands)
		Core::FString mPresetCommands{};

		// 미리 놓은 명령의 화살표를 보일지
		UPROPERTY(Edit, Serialize, Category = "Preset Commands", Getter = IsPresetArrowVisible, Setter = SetPresetArrowVisible)
		bool mShowPresetArrows{false};

		// 격자를 디버그 선으로 표시(에디터와 플레이 모두)
		UPROPERTY(Edit, Serialize, Category = "Debug", Getter = IsDebugGridVisible, Setter = SetDebugGridVisible)
		bool mShowDebugGrid{false};

		Core::TArray<Engine::FEscapeGridCell> mCells{};
		Int32 mCommandCount{};

		FCellInfoChangedDelegate mOnCellInfoChanged{};

		Core::TArray<Engine::FEscapeArrowSlot> mArrowSlots{};

		// 미리보기 화살표 슬롯과 칸. 없으면 -1
		Int32 mPreviewSlot{-1};
		Engine::FEscapeCellIndex mPreviewCell{};

	public:
		float GetArrowHeightOffset() const;
		bool SetArrowHeightOffset(float Offset);

		float GetArrowAppearDuration() const;
		bool SetArrowAppearDuration(float Duration);

		const Core::FString& GetJumpTemplatePath() const;
		bool SetJumpTemplatePath(const Core::FString& Path);

		bool IsDebugGridVisible() const;
		bool SetDebugGridVisible(bool Visible);

		const Core::FString& GetHighJumpTemplatePath() const;
		bool SetHighJumpTemplatePath(const Core::FString& Path);

		const Core::FString& GetTurnSelectTemplatePath() const;
		bool SetTurnSelectTemplatePath(const Core::FString& Path);

		float GetPreviewTiltAngle() const;
		bool SetPreviewTiltAngle(float Angle);

		const Core::FString& GetPresetCommands() const;
		bool SetPresetCommands(const Core::FString& Commands);

		bool IsPresetArrowVisible() const;
		bool SetPresetArrowVisible(bool Visible);

	private:
		// mPresetCommands 를 읽어 칸에 방향 전환 명령을 놓음. 칸 배열을 만든 뒤 부름
		void ApplyPresetCommands();
	};

}
