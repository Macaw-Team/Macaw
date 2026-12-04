/**
 * @file UCrowdSubsystem.h
 * @brief 월드마다 군중 하나를 소유하고 매 프레임 돌리는 월드 서브시스템을 선언합니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/Crowd/CrowdTypes.h"
#include "Engine/Subsystem/UWorldSubsystem.h"

#include <memory>

#include "UCrowdSubsystem.generated.h"

namespace Engine {

    class FCrowdSimulation;
    struct FCrowdSettings;

    /**
     * @brief 월드의 군중을 소유하는 서브시스템입니다. 사람마다 액터를 두지 않고 배열 하나로 모두 돌립니다.
     * @details 맵에 배치한 ACrowdSpawner가 플레이 시작 때 Start()를 부르면 격자 데이터를 읽고 사람을 만듭니다.
     *          게임 로직은 SetCommand()로 칸에 명령을 놓고, CountAgentsInCell()로 스위치 위 인원을 셉니다.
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
         * @brief 격자 데이터를 읽고 사람을 만들기 시작합니다.
         * @param[in] GridPath 프로젝트 Content 폴더 기준 격자 데이터 경로입니다. 예: Maps/Escape.grid.json
         * @param[in] Count 만들 인원입니다.
         * @param[in] Heading 처음 진행 방향입니다.
         * @param[out] Message 결과 요약 또는 실패 원인입니다.
         * @return 시작했으면 true입니다. 플레이 중(Starting 또는 Playing)인 게임·PIE 월드가 아니면 false입니다.
         */
        bool Start(const Core::FString& GridPath, Uint32 Count, Engine::ECrowdHeading Heading, Core::FString& Message);

        /** @brief 군중과 박스를 모두 지웁니다. */
        void Stop();

        /** @brief 군중이 돌고 있으면 true입니다. */
        bool IsRunning() const;

        /**
         * @brief 칸에 명령을 놓거나 지웁니다. 플레이어의 명령 배치가 부릅니다.
         * @return 칸이 있으면 true입니다.
         */
        bool SetCommand(Int32 CellX, Int32 CellY, Engine::ECrowdCommand Command);

        /**
         * @brief 스위치 다리(K) 칸을 펴거나 접습니다.
         * @return 다리 칸이면 true입니다.
         */
        bool SetBridgeOpen(Int32 CellX, Int32 CellY, bool Open);

        /** @brief 칸 위에 서 있는 인원입니다. 스위치 판정에 씁니다. */
        Uint32 CountAgentsInCell(Int32 CellX, Int32 CellY) const;

        /** @brief 지금 인원입니다. */
        Uint32 GetAgentCount() const;

        /** @brief 출구에 도착한 누적 인원입니다. */
        Uint32 GetArrivedCount() const;

        /** @brief 떨어진 누적 인원입니다. */
        Uint32 GetFellCount() const;

        /** @brief 조정 변수입니다. 돌고 있는 중에도 바꿀 수 있습니다. */
        Engine::FCrowdSettings& GetSettings();

        /** @brief 인원과 단계별 시간을 한 줄로 돌려줍니다. */
        Core::FString DescribeStatus() const;
         
    private:
        std::unique_ptr<Engine::FCrowdSimulation> mSimulation; ///< 군중 본체. 헤더를 가볍게 하려고 앞 선언으로 둡니다
    };

}
