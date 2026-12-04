#pragma once

#include "Core/Math/FVector.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/AActor.h"
#include "Engine/GameLogic/EEscapeCommand.h"
#include "Engine/GameLogic/EEscapeDirection.h"
#include "AEscapeGrid.generated.h"

namespace Engine {

	class UParticleSystemComponent;

	// 격자 한 칸의 런타임 데이터
	struct FEscapeGridCell {
		// 위에서 내려 쏜 레이캐스트가 바닥에 맞았는지
		bool mWalkable{};

		// 바닥 윗면 높이(m)
		float mHeight{};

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
	};

	// 맵의 격자 설정을 들고, 게임 시작 시 지형을 읽어 칸 배열을 만들고, 플레이어가 놓은 명령과 화살표 파티클(컴포넌트 풀)을 관리
	UCLASS()
	class AEscapeGrid : public Engine::AActor {
		GENERATED_BODY()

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
		bool IsValidCell(Int32 X, Int32 Y) const;
		const Engine::FEscapeGridCell* GetCell(Int32 X, Int32 Y) const;

		// 월드 위치가 속한 칸. 격자 밖이면 false
		bool WorldToCell(const FVector& Location, Int32& OutX, Int32& OutY) const;

		// 칸 중심의 바닥 윗면 위치
		FVector GetCellCenter(Int32 X, Int32 Y) const;

		// 칸의 흐름 속도(m/s, 수평). 컨베이어가 없거나 격자 밖이면 영벡터. 군중과 플레이어가 이동에 더함
		FVector GetCellFlow(Int32 X, Int32 Y) const;
		// 월드 위치가 속한 칸의 흐름 속도
		FVector GetFlowAt(const FVector& Location) const;

		// 발 위치에서 수평 거리 MaxDistance 이내, 높이 차 MaxStepHeight 이내의 가장 가까운 걷기 가능 칸
		bool FindBestCell(const FVector& FootLocation, float MaxDistance, Int32& OutX, Int32& OutY) const;

		// 명령 조회/배치/해제. Direction 은 Turn 에서만 쓰고 점프 계열은 무시
		Engine::EEscapeCommand GetCommand(Int32 X, Int32 Y) const;
		Engine::EEscapeDirection GetCommandDirection(Int32 X, Int32 Y) const;
		bool CanPlaceCommand(Int32 X, Int32 Y) const;
		bool PlaceCommand(Int32 X, Int32 Y, Engine::EEscapeCommand Command, Engine::EEscapeDirection Direction);
		bool RemoveCommand(Int32 X, Int32 Y);
		// 놓인 명령과 미리보기를 모두 지움
		void ClearCommands();
		Int32 GetCommandCount() const;

		// 배치 미리보기. 한 번에 하나만 있으며, 확정하면 미리보기 파티클을 그대로 그 칸의 파티클로 넘겨 깜빡이지 않음
		bool BeginPreview(Int32 X, Int32 Y, Engine::EEscapeCommand Command, Engine::EEscapeDirection Direction);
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

		Int32 GetMaxCommands() const;
		bool SetMaxCommands(Int32 MaxCommands);

		float GetMaxStepHeight() const;
		bool SetMaxStepHeight(float Height);

		const Core::FString& GetArrowTemplatePath() const;
		bool SetArrowTemplatePath(const Core::FString& Path);

	private:
		Index_t ToIndex(Int32 X, Int32 Y) const;
		void ScanCell(Int32 X, Int32 Y, Engine::FEscapeGridCell& Cell) const;
		// 월드의 컨베이어가 덮는 칸에 흐름을 기록
		void ApplyConveyors();

		// 빈 슬롯을 켜서 칸에 화살표를 띄움. 빈 슬롯이 없으면 컴포넌트를 하나 추가. 실패하면 -1
		Int32 AcquireArrowSlot(Int32 X, Int32 Y, Engine::EEscapeCommand Command, Engine::EEscapeDirection Direction);
		// 파티클을 지우고 숨겨 빈 슬롯으로 되돌림
		void ReleaseArrowSlot(Int32 Slot);
		void SetArrowSlotDirection(Int32 Slot, Engine::EEscapeDirection Direction);
		// 명령 종류가 바뀌면 그 종류의 파티클로 바꿔 다시 재생. 등장 연출 진행은 유지
		void SetArrowSlotCommand(Int32 Slot, Engine::EEscapeCommand Command);
		const Core::FString& GetCommandTemplatePath(Engine::EEscapeCommand Command) const;
		// 명령 종류가 있고, Turn 이면 방향도 있는지
		static bool IsValidCommand(Engine::EEscapeCommand Command, Engine::EEscapeDirection Direction);
		void ApplyArrowSlotTransform(const Engine::FEscapeArrowSlot& Slot) const;
		bool IsValidArrowSlot(Int32 Slot) const;

	private:
		// 칸 한 변의 길이(m)
		UPROPERTY(Edit, Serialize, Category = "Grid", Getter = GetCellSize, Setter = SetCellSize)
		float mCellSize{4.0f};

		// 칸 (0, 0) 의 남서쪽 모서리 월드 위치. Z 는 사용하지 않음
		UPROPERTY(Edit, Serialize, Category = "Grid", Getter = GetGridOrigin, Setter = SetGridOrigin)
		FVector mGridOrigin{};

		UPROPERTY(Edit, Serialize, Category = "Grid", Getter = GetGridWidth, Setter = SetGridWidth)
		Int32 mGridWidth{16};

		UPROPERTY(Edit, Serialize, Category = "Grid", Getter = GetGridHeight, Setter = SetGridHeight)
		Int32 mGridHeight{16};

		// 지형을 읽을 때 레이캐스트를 시작하는 높이(m)
		UPROPERTY(Edit, Serialize, Category = "Grid", Getter = GetScanTopZ, Setter = SetScanTopZ)
		float mScanTopZ{100.0f};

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

		// 화살표를 바닥 위로 띄우는 높이(m). 사람 키(약 1.8 m)보다 높게 두어 군중 위에 보이게 함
		UPROPERTY(Edit, Serialize, Category = "Commands", Getter = GetArrowHeightOffset, Setter = SetArrowHeightOffset)
		float mArrowHeightOffset{2.2f};

		// 화살표가 칸 바닥 중심에서 커지며 떠오르는 데 걸리는 시간(초). 0 이면 연출 없이 바로 표시
		UPROPERTY(Edit, Serialize, Category = "Commands", Getter = GetArrowAppearDuration, Setter = SetArrowAppearDuration)
		float mArrowAppearDuration{0.35f};

		// 격자를 디버그 선으로 표시(에디터와 플레이 모두)
		UPROPERTY(Edit, Serialize, Category = "Debug", Getter = IsDebugGridVisible, Setter = SetDebugGridVisible)
		bool mShowDebugGrid{true};

		Core::TArray<Engine::FEscapeGridCell> mCells{};
		Int32 mCommandCount{};

		Core::TArray<Engine::FEscapeArrowSlot> mArrowSlots{};

		// 미리보기 화살표 슬롯과 칸. 없으면 -1
		Int32 mPreviewSlot{-1};
		Int32 mPreviewCellX{};
		Int32 mPreviewCellY{};

	public:
		float GetScanTopZ() const;
		bool SetScanTopZ(float Z);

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
	};

}
