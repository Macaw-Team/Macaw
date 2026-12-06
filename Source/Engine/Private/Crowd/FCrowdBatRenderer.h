/**
 * @file FCrowdBatRenderer.h
 * @brief 군중 데이터를 BAT 인스턴스로 바꿔 렌더 장면에 넘깁니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Types.h"

namespace Engine {

    class UWorld;
    struct FCrowdAgents;
    struct FCrowdAscend;
    struct FCrowdOrbit;
    struct FCrowdSettings;

    /**
     * @brief 사람마다 상태에 맞는 클립과 시간을 골라 종류별 배치에 인스턴스를 넘깁니다.
     * @details 군중 시뮬레이션은 이 클래스를 읽기만 합니다. 박스(FCrowdDebugBoxes)와 서로를 모릅니다.
     */
    class FCrowdBatRenderer {
    public:
        /**
         * @brief 이번 프레임의 사람 상태를 BAT 인스턴스로 올립니다.
         * @param[in] World 인스턴스를 올릴 월드입니다.
         * @param[in,out] Agents 군중 데이터입니다. 시뮬레이션 값은 읽기만 하고, 클립 고르기용 mSmoothSpeed만 갱신합니다.
         * @param[in] Orbit 출구에 도착해 구·로고를 이룬 사람들입니다. 모두 Fall 클립으로 그립니다.
         * @param[in] Ascend 출구에 도착해 하늘로 솟는 사람들입니다. Fall 클립으로 그리고 흰빛으로 물들입니다.
         * @param[in] Settings 렌더 설정과 걷기 속도 기준입니다.
         * @param[in] DeltaTime 이번 프레임 시간(초)입니다. 멈춰 선 사람의 대기 동작에 씁니다.
         */
        void Sync(Engine::UWorld& World, Engine::FCrowdAgents& Agents, const Engine::FCrowdOrbit& Orbit, const Engine::FCrowdAscend& Ascend, const Engine::FCrowdSettings& Settings, float DeltaTime);

        /**
         * @brief 올린 인스턴스를 모두 내립니다. 박스로 바꾸거나 군중이 끝날 때 부릅니다.
         */
        void Clear(Engine::UWorld& World);

        /**
         * @brief 월드가 없어지는 중이라 장면을 건드리지 않고 상태만 잊습니다.
         */
        void Forget();

        /**
         * @brief 마지막으로 올린 인스턴스 수입니다.
         */
        Uint32 Num() const;

    private:
        struct FVariantBatch {
            Index_t mBatch{InvalidIndex};
            Int32 mIdle{-1};
            Int32 mWalk{-1};
            Int32 mRun{-1};
            Int32 mJumpStart{-1};
            Int32 mJumpLoop{-1};
            Int32 mJumpEnd{-1};
            Int32 mFall{-1};
            Int32 mFallEnd{-1};    ///< 낙하 착지 클립. Fall_End가 없으면 Jump_End를 씁니다
            float mFallEndDuration{};
            float mJumpStartDuration{};
            float mJumpEndDuration{};
            bool mFailed{};
        };

        Core::TArray<FVariantBatch> mVariants{};
        Uint32 mLastCount{};
        double mTime{};
    };

}
