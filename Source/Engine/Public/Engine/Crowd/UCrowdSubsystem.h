/**
 * @file UCrowdSubsystem.h
 * @brief 월드마다 군중 하나를 소유하고 매 프레임 돌리는 월드 서브시스템을 선언합니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Math/FVector.h"
#include "Core/ReflectionMacros.h"
#include "CoreUObject/TDelegate.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/Crowd/CrowdTypes.h"
#include "Engine/Subsystem/UWorldSubsystem.h"

#include <memory>

#include "UCrowdSubsystem.generated.h"

namespace Engine {

    class AEscapeGrid;
    class FCrowdSimulation;
    struct FCrowdSettings;
    struct FEscapeCellIndex;
    struct FEscapeGridCell;

    /**
     * @brief 월드의 군중을 소유하는 서브시스템입니다. 사람마다 액터를 두지 않고 배열 하나로 모두 돌립니다.
     * @details 맵에 배치한 ACrowdSpawner가 플레이 시작 때 Start()를 부르면 맵의 격자 액터(AEscapeGrid)로 사람을 만듭니다.
     *          명령은 플레이어가 격자에 놓은 것을 그대로 읽습니다.
     */
    UCLASS()
    class UCrowdSubsystem final : public Engine::UWorldSubsystem {
        GENERATED_BODY()

    public:
        UCrowdSubsystem();
        ~UCrowdSubsystem() override;

    public:
        void Deinitialize() override;
        void Tick(float DeltaTime) override;

        /**
         * @brief 맵의 격자 액터(AEscapeGrid)로 군중에 사람을 더합니다. 군중이 없으면 먼저 만듭니다.
         * @details 이미 돌고 있는 군중은 지우지 않습니다. 스포너가 여럿이면 스포너마다 불러 모두 한 군중에 넣습니다.
         *          격자가 칸을 만든 뒤 첫 Tick부터 사람을 만듭니다. 명령은 플레이어가 격자에 놓은 것을 그대로 읽습니다.
         *          골 볼륨(AEscapeGoalVolume) 안의 칸에 들어선 사람은 도착으로 셉니다.
         * @param[in] SpawnLocation 스포너 위치입니다. 이 칸과 반경 안의 같은 높이 칸에서 사람이 생깁니다.
         * @param[in] SpawnRadius 생성 칸을 고르는 수평 반경(m)입니다.
         * @param[in] Count 만들 인원입니다.
         * @param[in] Heading 처음 진행 방향입니다.
         * @param[out] Message 결과 요약 또는 실패 원인입니다.
         * @return 요청을 받았으면 true입니다. 플레이 중(Starting 또는 Playing)인 게임·PIE 월드가 아니거나 생성 칸이 없으면 false입니다.
         */
        bool AddSpawn(const FVector& SpawnLocation, float SpawnRadius, Uint32 Count, Engine::ECrowdHeading Heading, Core::FString& Message);

        /** @brief 군중과 박스를 모두 지웁니다. */
        void Stop();

        /** @brief 군중이 돌고 있으면 true입니다. */
        bool IsRunning() const;

        /** @brief 지금 인원입니다. */
        Uint32 GetAgentCount() const;

        /** @brief 격자 칸(X, Y, 층 Z) 위에 서 있는 인원입니다. 바닥 스위치(AEscapeSwitch) 판정에 씁니다. */
        Uint32 CountAgentsInCell(Int32 CellX, Int32 CellY, Int32 CellZ) const;

        /** @brief 출구에 도착한 누적 인원입니다. */
        Uint32 GetArrivedCount() const;

        /** @brief 떨어진 누적 인원입니다. */
        Uint32 GetFellCount() const;

        /** @brief 조정 변수입니다. 돌고 있는 중에도 바꿀 수 있습니다. */
        Engine::FCrowdSettings& GetSettings();

        /** @brief 인원과 단계별 시간을 한 줄로 돌려줍니다. */
        Core::FString DescribeStatus() const;
         
    private:
        /**
         * @brief 격자의 칸 정보 변경 알림을 구독합니다. 이미 그 격자를 구독 중이면 아무것도 하지 않습니다.
         * @param[in] Grid 구독할 격자입니다. nullptr이면 구독만 풉니다.
         */
        void BindCellInfoChanged(Engine::AEscapeGrid* Grid);

        /**
         * @brief 격자의 칸 정보가 바뀌었을 때 불립니다. 그 칸에 이미 들어와 있는 사람이 다음 Tick에 바뀐 정보를 다시 받게 합니다.
         */
        void HandleCellInfoChanged(Engine::AEscapeGrid* Grid, const Engine::FEscapeCellIndex& Cell, const Engine::FEscapeGridCell& Data);

    private:
        std::unique_ptr<Engine::FCrowdSimulation> mSimulation; ///< 군중 본체. 헤더를 가볍게 하려고 앞 선언으로 둡니다
        CoreUObject::TObjectRef<Engine::AEscapeGrid> mBoundGrid{};      ///< 칸 정보 변경을 구독 중인 격자. 지워지면 비어 보입니다
        CoreUObject::FDelegateHandle mCellInfoChangedHandle{};          ///< 그 구독의 핸들
    };

}
