/**
 * @file FCrowdSimulation.h
 * @brief 군중 데이터, 칸 쪽 질문 창구, 8개 처리 단계, 그리기 연결을 소유하고 한 프레임을 돌립니다.
 * @ingroup Engine
 */

#pragma once

#include "Crowd/FCrowdAgents.h"
#include "Crowd/FCrowdDebugBoxes.h"
#include "Crowd/FCrowdGridGround.h"
#include "Crowd/FCrowdNeighborGrid.h"
#include "Crowd/FCrowdProcessors.h"
#include "Engine/Crowd/FCrowdSettings.h"

#include <filesystem>
#include <memory>
#include <random>

namespace Engine {

    class UWorld;

    /**
     * @brief 군중 하나를 돌리는 본체입니다. UE Mass의 Entity Manager + Processing Phase Manager 자리입니다.
     * @details 처리 단계는 Spawn → Grid → State → Steering → Avoidance → ApplyForce → ApplyMovement → Despawn
     *          순서로 고정합니다. 단계마다 걸린 시간을 재서 상태 문자열로 보여 줍니다.
     */
    class FCrowdSimulation {
    public:
        FCrowdSimulation();
        ~FCrowdSimulation();

        FCrowdSimulation(const FCrowdSimulation&) = delete;
        FCrowdSimulation& operator=(const FCrowdSimulation&) = delete;

        /**
         * @brief 격자 데이터를 읽고 인원을 만들기 시작합니다. 이미 돌고 있으면 지우고 새로 시작합니다.
         * @param[in] World 플레이 중인 월드입니다.
         * @param[in] GridPath 격자 데이터 파일 경로입니다.
         * @param[in] Count 만들 인원입니다.
         * @param[in] Heading 처음 진행 방향입니다.
         * @param[out] Message 결과 요약 또는 실패 원인입니다.
         * @return 시작했으면 true입니다.
         */
        bool Start(Engine::UWorld& World, const std::filesystem::path& GridPath, Uint32 Count, Engine::ECrowdHeading Heading, Core::FString& Message);

        /** @brief 군중과 큐브를 모두 지웁니다. */
        void Stop(Engine::UWorld& World);

        /** @brief 큐브를 지우지 않고 상태만 비웁니다. 월드가 정리 중일 때 씁니다. */
        void Reset();

        /** @brief 한 프레임을 돌립니다. */
        void Tick(Engine::UWorld& World, float DeltaTime);

        /** @brief 군중이 돌고 있으면 true입니다. */
        bool IsRunning() const;

        /** @brief 칸에 명령을 놓거나 지웁니다. */
        bool SetCommand(Int32 X, Int32 Y, Engine::ECrowdCommand Command);

        /** @brief 스위치 다리 칸을 펴거나 접습니다. */
        bool SetBridgeOpen(Int32 X, Int32 Y, bool Open);

        /** @brief 칸 위에 서 있는 인원을 셉니다. (스위치용) */
        Uint32 CountAgentsInCell(Int32 X, Int32 Y) const;

        /** @brief 지금 인원입니다. */
        Uint32 GetAgentCount() const;

        /** @brief 통계입니다. */
        const Engine::FCrowdStats& GetStats() const;

        /** @brief 조정 변수입니다. 돌고 있는 중에도 바꿀 수 있습니다. */
        Engine::FCrowdSettings& GetSettings();

        /** @brief 인원, 도착·낙하 수, 단계별 시간을 한 줄로 만듭니다. */
        Core::FString DescribeStatus() const;

    private:
        Engine::FCrowdSettings mSettings{};                                    ///< 조정 변수
        Engine::FCrowdAgents mAgents{};                                        ///< 군중 데이터
        Engine::FCrowdNeighborGrid mNeighbors{};                               ///< 이웃 찾기 격자
        Engine::FCrowdStats mStats{};                                          ///< 통계
        Engine::FCrowdDebugBoxes mBoxes{};                                     ///< 박스 테스트용 그리기 연결
        std::unique_ptr<Engine::FCrowdGridGround> mGround{};                   ///< 칸 쪽 질문 창구
        Core::TArray<std::unique_ptr<Engine::FCrowdProcessor>> mProcessors{};  ///< 처리 단계 (고정 순서)
        Core::TArray<double> mProcessorMilliseconds{};                         ///< 단계별 걸린 시간(평균)
        Core::TArray<Engine::FCrowdCell> mSpawnCells{};                        ///< 생성할 칸 목록
        double mTotalMilliseconds{};                                           ///< 처리 단계 전체 시간(평균)
        Uint32 mPendingSpawn{};                                                ///< 아직 만들지 않은 인원
        Engine::ECrowdHeading mSpawnHeading{Engine::ECrowdHeading::North};     ///< 새로 만든 사람의 진행 방향
        std::mt19937 mRandom{20261204u};                                       ///< 생성 위치·속도용 난수
    };

}
