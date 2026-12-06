/**
 * @file FCrowdProcessors.h
 * @brief 군중의 한 프레임을 이루는 8개 처리 단계를 선언합니다. UE Mass의 Processor를 흉내 냅니다.
 * @ingroup Engine
 */

#pragma once

#include "Crowd/FCrowdAgents.h"
#include "Crowd/FCrowdNeighborGrid.h"
#include "Engine/Crowd/FCrowdSettings.h"
#include "Engine/Crowd/ICrowdGround.h"
#include "Core/Math/FVector.h"

#include <limits>
#include <random>

namespace Engine {

    /**
     * @brief 군중 통계입니다.
     */
    struct FCrowdStats {
        Uint32 mArrived{};  ///< 출구에 도착한 누적 인원
        Uint32 mFell{};     ///< 떨어진 누적 인원
        Core::TArray<FVector> mFallDeaths{}; ///< 이번 Tick에 떨어져 죽은(바닥에 닿지 못하고 지워진) 사람이 떨어지기 시작한 위치. 매 Tick 처음에 비웁니다 (HUD의 추락 방향 표시용)

        /** @brief 표식이 붙은 사람 하나가 사라진 결과입니다. */
        struct FTagOutcome {
            Uint32 mTag{};
            Engine::ECrowdTagOutcome mOutcome{Engine::ECrowdTagOutcome::None};
        };

        Core::TArray<FTagOutcome> mTagOutcomes{}; ///< 표식이 붙은 사람(VIP)이 사라진 결과. 누적이며 군중을 지울 때만 비웁니다
        Uint32 mBurned{};   ///< 용암에 빠져 다 타고 사라진 누적 인원
        Core::TArray<FVector> mBurnStarts{}; ///< 이번 Tick에 용암에 빠져 타기 시작한 사람의 위치(용암 표면). 매 Tick 처음에 비웁니다 (불꽃·연기 이펙트용)

        /** @brief 출구에 도착한 사람 하나입니다. 인간 구(FCrowdOrbit)가 받아 갑니다. */
        struct FArrival {
            FVector mPosition{};    ///< 도착한 발 위치
            FVector mExitCenter{};  ///< 들어선 출구 칸 중심(바닥 높이)
            float mYaw{};           ///< 바라보던 방향(라디안)
            float mAnimTime{};      ///< 애니메이션 시작 시점
            Uint8 mVariant{};       ///< 캐릭터 종류 번호
        };

        Core::TArray<FArrival> mArrivals{}; ///< 이번 Tick에 출구에 도착한 사람(mOrbitEnabled 또는 mAscendEnabled이고 표식 없는 사람만). 매 Tick 처음에 비웁니다
    };

    /**
     * @brief 군중이 피하고 밀려나는 움직이는 장애물입니다. 지금은 플레이어 하나입니다.
     * @details 군중은 물리를 쓰지 않으므로 플레이어 캡슐을 수평 원 하나로 봅니다. UCrowdSubsystem이 매 프레임 채웁니다.
     */
    struct FCrowdObstacle {
        float mX{};        ///< 중심 월드 X
        float mY{};        ///< 중심 월드 Y
        float mFootZ{};    ///< 발 높이(월드 Z). 다른 층의 사람은 밀지 않습니다
        float mVelX{};     ///< 수평 속도 X(m/s)
        float mVelY{};     ///< 수평 속도 Y(m/s)
        float mRadius{};   ///< 캡슐 반경(m)
    };

    /**
     * @brief 처리 단계가 한 프레임 동안 함께 쓰는 데이터입니다.
     */
    struct FCrowdContext {
        Engine::FCrowdAgents& mAgents;                         ///< 군중 데이터
        const Engine::ICrowdGround& mGround;                   ///< 칸 쪽 질문 창구
        const Engine::FCrowdSettings& mSettings;               ///< 조정 변수
        Engine::FCrowdNeighborGrid& mNeighbors;                ///< 이웃 찾기 격자
        Engine::FCrowdStats& mStats;                           ///< 통계
        std::mt19937& mRandom;                                 ///< 생성 위치·속도용 난수
        const Core::TArray<Engine::FCrowdCell>& mSpawnCells;   ///< 생성할 칸 목록
        Uint32& mPendingSpawn;                                 ///< 아직 만들지 않은 인원
        Engine::ECrowdHeading mSpawnHeading{};                 ///< 새로 만든 사람의 진행 방향
        float mDeltaTime{};                                    ///< 이번 프레임 시간(초)
        Core::TArray<Engine::FCrowdCell>& mChangedCells;       ///< 지난 Tick 뒤로 칸 정보(명령)가 바뀐 칸. State 단계가 처리하고 비웁니다
        float* mSpawnCarry{};                                  ///< 생성 요청이 지난 프레임에서 넘겨받은 소수점 인원. Spawn 단계만 씁니다 (없으면 nullptr)
        const Core::TArray<Engine::FCrowdObstacle>* mObstacles{}; ///< 플레이어 같은 움직이는 장애물. Avoidance·ApplyMovement가 씁니다 (없으면 nullptr)
        Uint32 mSpawnTag{};                                    ///< 새로 만든 사람에게 붙일 표식(FCrowdAgents::mTag). Spawn 단계만 씁니다
        float mKillHeight{-std::numeric_limits<float>::infinity()}; ///< 용암 표면 높이(월드 Z). 발이 이보다 낮은 사람은 Despawn 단계가 타는 상태로 바꾸고, 다 타면 지웁니다 (용암이 없으면 -무한대)
    };

    /**
     * @brief 처리 단계 하나입니다. 모든 사람에게 같은 일을 합니다.
     */
    class FCrowdProcessor {
    public:
        virtual ~FCrowdProcessor() = default;

        /** @brief 통계 표시에 쓰는 단계 이름입니다. */
        virtual const char* GetName() const = 0;

        /** @brief 모든 사람에게 이 단계의 일을 합니다. */
        virtual void Execute(Engine::FCrowdContext& Context) = 0;
    };

    /** @brief 1. Spawn: 시작 칸에 사람을 만듭니다. */
    class FCrowdSpawnProcessor final : public Engine::FCrowdProcessor {
    public:
        const char* GetName() const override { return "Spawn"; }
        void Execute(Engine::FCrowdContext& Context) override;
    };

    /** @brief 2. Grid: 이웃 찾기 격자를 다시 짭니다. */
    class FCrowdGridProcessor final : public Engine::FCrowdProcessor {
    public:
        const char* GetName() const override { return "Grid"; }
        void Execute(Engine::FCrowdContext& Context) override;
    };

    /** @brief 3. State: 발밑 칸을 읽고 상태를 바꿉니다. 칸에 들어선 순간 명령을 한 번 받습니다. */
    class FCrowdStateProcessor final : public Engine::FCrowdProcessor {
    public:
        const char* GetName() const override { return "State"; }
        void Execute(Engine::FCrowdContext& Context) override;
    };

    /** @brief 4. Steering: 진행 방향으로 가고 싶은 속도를 정합니다. 회전 속도 상한이 곡선을 만듭니다. */
    class FCrowdSteeringProcessor final : public Engine::FCrowdProcessor {
    public:
        const char* GetName() const override { return "Steering"; }
        void Execute(Engine::FCrowdContext& Context) override;
    };

    /** @brief 5. Avoidance: 주변 이웃에게서 밀려나는 속도와 앞이 막힌 정도를 구합니다. */
    class FCrowdAvoidanceProcessor final : public Engine::FCrowdProcessor {
    public:
        const char* GetName() const override { return "Avoidance"; }
        void Execute(Engine::FCrowdContext& Context) override;
    };

    /** @brief 6. ApplyForce: 막힌 만큼 감속하고 밀려나는 속도를 더합니다. */
    class FCrowdApplyForceProcessor final : public Engine::FCrowdProcessor {
    public:
        const char* GetName() const override { return "ApplyForce"; }
        void Execute(Engine::FCrowdContext& Context) override;
    };

    /** @brief 7. ApplyMovement: 위치를 옮기고, 막힌 변을 따라 미끄러지게 하고, 바닥 높이에 맞춥니다. */
    class FCrowdApplyMovementProcessor final : public Engine::FCrowdProcessor {
    public:
        const char* GetName() const override { return "ApplyMovement"; }
        void Execute(Engine::FCrowdContext& Context) override;
    };

    /** @brief 8. Despawn: 출구에 도착하거나 떨어지거나 용암에 빠진 사람을 지우고 수를 셉니다. */
    class FCrowdDespawnProcessor final : public Engine::FCrowdProcessor {
    public:
        const char* GetName() const override { return "Despawn"; }
        void Execute(Engine::FCrowdContext& Context) override;
    };

}
