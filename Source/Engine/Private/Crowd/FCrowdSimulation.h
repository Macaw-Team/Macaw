/**
 * @file FCrowdSimulation.h
 * @brief 군중 데이터, 칸 쪽 질문 창구, 8개 처리 단계, 그리기 연결을 소유하고 한 프레임을 돌립니다.
 * @ingroup Engine
 */

#pragma once

#include "Crowd/FCrowdAgents.h"
#include "Crowd/FCrowdAscend.h"
#include "Crowd/FCrowdBatRenderer.h"
#include "Crowd/FCrowdBurnEffects.h"
#include "Crowd/FCrowdDebugBoxes.h"
#include "Crowd/FCrowdEscapeGround.h"
#include "Crowd/FCrowdNeighborGrid.h"
#include "Crowd/FCrowdOrbit.h"
#include "Crowd/FCrowdProcessors.h"
#include "Crowd/FCrowdTrailEffects.h"
#include "Engine/Crowd/FCrowdSettings.h"

#include <limits>
#include <memory>
#include <random>

namespace Engine {

    class AEscapeGrid;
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
         * @brief 스포너 하나의 생성 요청을 군중에 더합니다. 군중이 아직 없으면 먼저 만듭니다.
         * @details 이미 돌고 있는 군중은 지우지 않습니다. 스포너가 여럿이거나 같은 스포너가 여러 번 불러도 모두 한 군중에 들어갑니다.
         *          격자가 아직 칸을 만들기 전이면 요청을 받아 두었다가, BindEscapeGrid()로 칸이 있는 격자를 처음 받은 프레임에 생성 칸을 고릅니다.
         * @param[in] SpawnLocation 스포너 위치입니다.
         * @param[in] SpawnRadius 사람을 만들 칸을 고르는 수평 반경(m)입니다.
         * @param[in] Count 만들 인원입니다.
         * @param[in] Heading 이 요청으로 만든 사람의 처음 진행 방향입니다.
         * @param[out] Message 결과 요약입니다.
         * @return 요청을 받았으면 true입니다. 생성 칸이 없으면 false입니다.
         */
        bool AddSpawn(const FVector& SpawnLocation, float SpawnRadius, Uint32 Count, Engine::ECrowdHeading Heading, Core::FString& Message, Uint32 Tag = 0, Uint32 HoldGroup = 0);

        /** @brief 대기 무리(HoldGroup) 번호가 붙은 사람을 모두 풀어 걷게 합니다. 아직 생성 대기 중인 인원도 풀린 채로 나옵니다. @return 풀어 준 인원입니다. */
        Uint32 ReleaseHoldGroup(Uint32 HoldGroup);

        /** @brief 지금 걷고 있는 사람(대기 무리가 아닌 일반 사람)과 아직 생성 대기 중인 인원을 모두 HoldGroup 대기 무리로 묶어 제자리에 세웁니다. 표식이 붙은 사람은 뺍니다. @return 묶은 인원입니다. */
        Uint32 HoldAllAgents(Uint32 HoldGroup);

        /** @brief 격자 칸(X, Y, 층 Z)에 서 있는 HoldGroup 대기 무리의 인원입니다. 떨어지는 사람과 지울 사람은 뺍니다. */
        Uint32 CountHeldAgentsInCell(Uint32 HoldGroup, Int32 X, Int32 Y, Int32 Z) const;

        /** @brief 이번 프레임에 골 볼륨 범위가 필요한지 봅니다. 표를 구울 때만 필요합니다. */
        bool NeedsEscapeGoals(const Engine::AEscapeGrid* Grid) const;

        /**
         * @brief 이번 프레임의 격자 액터를 붙입니다. Tick() 전에 부릅니다.
         * @param[in] Grid 월드의 격자 액터입니다. 없으면 nullptr이고, 그동안 군중은 멈춰 있습니다.
         * @param[in] Goals 골 볼륨 범위입니다. NeedsEscapeGoals()가 false면 비워도 됩니다.
         * @param[out] Message 처음 준비된 프레임에 결과 요약이 들어갑니다. 아니면 비어 있습니다.
         */
        void BindEscapeGrid(const Engine::AEscapeGrid* Grid, const Core::TArray<Engine::FCrowdGoalBox>& Goals, Core::FString& Message);

        /** @brief 군중과 큐브를 모두 지웁니다. */
        void Stop(Engine::UWorld& World);

        /** @brief 큐브를 지우지 않고 상태만 비웁니다. 월드가 정리 중일 때 씁니다. */
        void Reset();

        /** @brief 한 프레임을 돌립니다. */
        void Tick(Engine::UWorld& World, float DeltaTime);

        /** @brief 군중이 돌고 있으면 true입니다. */
        bool IsRunning() const;

        /**
         * @brief 걷는 군중 없이 구·로고만 보여 주는 연출을 시작합니다(천국 맵). 격자가 없어도 Tick이 구·로고를 돌리고 그립니다.
         * @param[in] Anchor 모양의 기준점(로고 맨 아래 줄 가운데 아래, mOrbitLift만큼 띄우기 전)입니다.
         */
        void StartShowcase(const FVector& Anchor);

        /** @brief 연출(StartShowcase) 중이면 true입니다. */
        bool IsShowcase() const;

        /**
         * @brief 연출 중에 Count명을 Duration초 동안 고르게 내보내 구·로고 자리로 날아가게 합니다.
         * @param[in] Count 내보낼 인원입니다.
         * @param[in] From 사람들이 나타나는 원의 가운데(월드)입니다.
         * @param[in] Radius 나타나는 원의 반경(m)입니다.
         * @param[in] Duration 모두 내보내는 데 걸리는 시간(초)입니다.
         */
        void QueueShowcaseFlyers(Uint32 Count, const FVector& From, float Radius, float Duration);

        /** @brief 아직 내보내지 않은 연출 인원입니다. */
        Uint32 GetPendingShowcaseFlyers() const;

        /** @brief 구·로고에 들어 있는 인원입니다. */
        Uint32 GetOrbitCount() const;

        /** @brief 구·로고 자리에 박힌 누적 인원입니다. */
        Uint32 GetOrbitSeatedCount() const;

        /** @brief 하늘로 솟은 누적 인원입니다. */
        Uint32 GetAscendTotal() const;

        /** @brief 아직 만들지 않은 인원(모든 스포너 요청의 합)입니다. */
        Uint32 GetPendingSpawnCount() const;

        /**
         * @brief 한 프레임에 군중을 나눠 돌리는 최대 횟수를 정합니다. 1이면 예전처럼 한 번(최대 0.05초)만 돌립니다.
         * @details 천국 전환이 흰 화면 뒤에서 남은 게임을 배속으로 끝낼 때 올립니다. 그래야 월드 시간이 빨리 흘러도 군중이 같은 빠르기로 걷습니다.
         */
        void SetSubstepLimit(Uint32 Limit);

        /**
         * @brief 칸 정보(명령)가 바뀐 칸을 받아 둡니다. 다음 Tick의 State 단계에서 이미 그 칸에 있는 사람이 바뀐 정보를 다시 받습니다.
         * @details 바로 처리하지 않는 까닭: 이웃 격자에 담긴 사람 번호는 Despawn 단계가 사람을 지우며 번호를 당기면 맞지 않습니다.
         *          다음 Tick에서 이웃 격자를 새로 만든 직후에 처리해야 번호가 맞습니다.
         * @param[in] Cell 바뀐 칸의 번호, 중심, 크기입니다.
         */
        void NotifyCellChanged(const Engine::FCrowdCell& Cell);

        /**
         * @brief 이번 프레임의 움직이는 장애물(플레이어)을 받아 둡니다. Tick() 전에 부릅니다.
         * @param[in] Obstacles 장애물 목록입니다. 플레이어가 없으면 비어 있습니다.
         */
        void SetObstacles(Core::TArray<Engine::FCrowdObstacle> Obstacles);

        /**
         * @brief 용암 표면 높이를 받아 둡니다. 발이 이보다 낮은 사람은 다음 Tick의 Despawn 단계에서 용암에 빠진 것으로 지웁니다.
         * @param[in] Height 용암 표면의 월드 Z입니다. 용암이 없으면 -무한대(처음 값)를 넘깁니다.
         */
        void SetKillHeight(float Height);

        /** @brief 지금 인원입니다. */
        Uint32 GetAgentCount() const;

        /** @brief 우리에 갇히지 않은(mHold 0) 인원과 갇히지 않은 채 생길 인원의 합입니다. 스위치를 밟을 수 있는 군중이 남았는지 볼 때 씁니다. */
        Uint32 GetFreeCrowdCount() const;

        /** @brief 격자 칸(X, Y, 층 Z)에 마지막으로 들어선 뒤 아직 그 칸에 있는 인원입니다. 떨어지는 사람과 지울 사람은 뺍니다. (스위치용) */
        Uint32 CountAgentsInCell(Int32 X, Int32 Y, Int32 Z) const;

        /** @brief Location 둘레 Radius 안에서 걷는 사람들의 발소리 크기입니다. UCrowdSubsystem::MeasureWalkingLoudness를 봅니다. */
        float MeasureWalkingLoudness(const FVector& Location, float Radius) const;

        /** @brief 격자 칸(X, Y, 층 Z)에 있는 사람 한 명의 진행 방향입니다. 떨어지는 사람과 지울 사람은 뺍니다. 아무도 없으면 false입니다. (합류 인원용) */
        bool FindHeadingInCell(Int32 X, Int32 Y, Int32 Z, Engine::ECrowdHeading& OutHeading) const;

        /** @brief 표식(Tag)이 붙은 사람을 찾습니다. 지울 사람은 뺍니다. 없으면 false입니다. */
        bool FindTaggedAgent(Uint32 Tag, Engine::FCrowdAgentSnapshot& OutAgent) const;

        /** @brief 표식(Tag)을 붙일 사람이 아직 생성 대기 중이면 true입니다. */
        bool IsTagPending(Uint32 Tag) const;

        /** @brief 통계입니다. */
        const Engine::FCrowdStats& GetStats() const;

        /**
         * @brief 클리어 카메라가 볼 인간 구·로고의 가운데(월드)와 너비·높이(m)입니다.
         * @return 구·로고(mOrbitEnabled)와 클리어 카메라 연동(mShowcaseEnabled)이 켜져 있고 한 명이라도 들어 있으면 true입니다.
         */
        bool GetOrbitFocus(FVector& OutCenter, float& OutWidth, float& OutHeight, bool& OutLogo) const;

        /**
         * @brief 하늘에서 내려오는 빛줄기(빛 안개 + 떠오르는 금빛 알갱이)를 하나 둡니다. 지울 때까지(Reset/Stop) 계속 뿌립니다.
         * @details 가로로 1.5 m 안에 이미 빛줄기가 있으면 새로 만들지 않습니다. 출구에서 사람이 솟을 때 자동으로 부르고, 천국 연출도 부릅니다.
         * @param[in] Base 빛줄기 바닥 가운데(월드)입니다.
         * @param[in] Height 빛줄기 높이(m)입니다.
         * @param[in] Radius 빛줄기 반지름(m)입니다.
         */
        void AddLightColumn(const FVector& Base, float Height, float Radius);

        /** @brief 조정 변수입니다. 돌고 있는 중에도 바꿀 수 있습니다. */
        Engine::FCrowdSettings& GetSettings();

        /** @brief 인원, 도착·낙하 수, 단계별 시간을 한 줄로 만듭니다. */
        Core::FString DescribeStatus() const;

    private:
        /** @brief 스포너 하나의 생성 요청입니다. */
        struct FSpawnRequest {
            FVector mLocation{};                                               ///< 스포너 위치
            float mRadius{};                                                   ///< 생성 칸 반경(m)
            Uint32 mPending{};                                                 ///< 아직 만들지 않은 인원
            Engine::ECrowdHeading mHeading{Engine::ECrowdHeading::North};      ///< 처음 진행 방향
            Core::TArray<Engine::FCrowdCell> mCells{};                         ///< 생성 칸 (격자가 준비된 뒤 고름)
            bool mResolved{};                                                  ///< 생성 칸을 골랐으면 true
            float mSpawnCarry{};                                               ///< 초당 생성 인원을 프레임으로 나눌 때 남은 소수점 인원
            Uint32 mTag{};                                                     ///< 만든 사람에게 붙일 표식. 0이면 일반 사람
            Uint32 mHold{};                                                    ///< 만든 사람을 묶어 둘 대기 무리 번호. 0이면 바로 걷습니다
        };

        /** @brief 요청의 생성 칸을 고릅니다. 칸이 없으면 인원을 0으로 만들고 Message에 원인을 남깁니다. */
        bool ResolveSpawn(FSpawnRequest& Request, Core::FString& Message) const;

        /** @brief 모든 요청의 남은 인원 합입니다. */
        Uint32 GetPendingSpawn() const;

        /** @brief 연출(천국) 프레임 하나: 날아갈 사람을 내보내고 구·로고를 돌려 그립니다. */
        void TickShowcase(Engine::UWorld& World, float DeltaTime);

        /** @brief 꼬리를 달 사람 위치를 모아 꼬리 파티클을 뿌립니다. */
        void SyncTrails(Engine::UWorld& World, float DeltaTime);

    private:
        Engine::FCrowdSettings mSettings{};                                    ///< 조정 변수
        Engine::FCrowdAgents mAgents{};                                        ///< 군중 데이터
        Engine::FCrowdNeighborGrid mNeighbors{};                               ///< 이웃 찾기 격자
        Engine::FCrowdStats mStats{};                                          ///< 통계
        Engine::FCrowdDebugBoxes mBoxes{};                                     ///< 박스 테스트용 그리기 연결
    Engine::FCrowdBatRenderer mBat{};                                      ///< BAT 인스턴싱 그리기 연결
        Engine::FCrowdBurnEffects mBurnEffects{};                              ///< 용암에 빠진 자리의 불꽃·연기 이펙트
        Engine::FCrowdOrbit mOrbit{};                                          ///< 출구에 도착한 사람들로 이루어진 인간 구 (mOrbitEnabled일 때만 참)
        Engine::FCrowdAscend mAscend{};                                        ///< 출구에 도착해 하늘로 솟는 사람들 (mAscendEnabled일 때만 참)
        Engine::FCrowdTrailEffects mTrails{};                                  ///< 솟는·날아가는 사람 뒤의 빛 꼬리
        Core::TArray<Engine::FCrowdLightColumn> mColumns{};                    ///< 하늘에서 내려오는 빛줄기들
        bool mShowcase{};                                                      ///< 걷는 군중 없이 구·로고만 보여 주는 연출 중이면 true
        Uint32 mShowcasePending{};                                             ///< 아직 내보내지 않은 연출 인원
        float mShowcaseRate{};                                                 ///< 연출 인원을 내보내는 빠르기(명/초)
        float mShowcaseCarry{};                                                ///< 프레임으로 나눌 때 남은 소수점 인원
        FVector mShowcaseFrom{};                                               ///< 연출 인원이 나타나는 원의 가운데
        float mShowcaseRadius{};                                               ///< 그 원의 반경(m)
        Uint32 mSubstepLimit{1};                                               ///< 한 프레임에 군중을 나눠 돌리는 최대 횟수
        std::unique_ptr<Engine::FCrowdEscapeGround> mGround{};                 ///< 칸 쪽 질문 창구(격자 액터). 돌고 있는 동안만 있습니다
        Core::TArray<std::unique_ptr<Engine::FCrowdProcessor>> mProcessors{};  ///< 처리 단계 (고정 순서)
        Core::TArray<double> mProcessorMilliseconds{};                         ///< 단계별 걸린 시간(평균)
        Core::TArray<FSpawnRequest> mSpawnRequests{};                          ///< 스포너별 생성 요청. 다 만들면 지웁니다
        double mTotalMilliseconds{};                                           ///< 처리 단계 전체 시간(평균)
        Core::TArray<Engine::FCrowdCell> mChangedCells{};                      ///< 다음 State 단계에서 다시 읽게 할 바뀐 칸
        Core::TArray<Engine::FCrowdObstacle> mObstacles{};                     ///< 이번 프레임의 움직이는 장애물(플레이어)
        float mKillHeight{-std::numeric_limits<float>::infinity()};            ///< 용암 표면 높이(월드 Z). 용암이 없으면 -무한대
        std::mt19937 mRandom{20261204u};                                       ///< 생성 위치·속도용 난수
    };

}
