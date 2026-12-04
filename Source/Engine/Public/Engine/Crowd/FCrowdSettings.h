/**
 * @file FCrowdSettings.h
 * @brief 군중 움직임의 조정 변수를 모읍니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Types.h"

namespace Engine {

    /**
     * @brief 군중 움직임의 조정 변수입니다. 값은 코드에 박지 않고 여기서 바꿉니다.
     * @note 기본값은 박스 테스트용 초안입니다. 플레이하면서 맞춥니다.
     */
    struct FCrowdSettings {
        Uint32 mMaxAgents{5000};            ///< 최대 인원
        Uint32 mSpawnPerFrame{250};         ///< 한 프레임에 만드는 최대 인원

        float mAgentRadius{0.3f};           ///< 몸 반경(m). 캐릭터 캡슐과 같습니다
        float mPersonalSpace{0.7f};         ///< 이보다 가까우면 서로 밀어내는 중심 간 거리(m)
        float mWalkSpeed{1.4f};             ///< 걷기 속도(m/s)
        float mWalkSpeedJitter{0.15f};      ///< 사람마다 걷기 속도를 이 비율만큼 다르게 줍니다
        float mTurnRateDegrees{270.0f};     ///< 회전 속도 상한(도/초). 꺾을 때 곡선을 만듭니다

        float mNeighborCellSize{1.0f};      ///< 이웃 찾기용 격자 칸 크기(m). 맵 칸과 따로 둡니다
        Uint32 mMaxNeighbors{12};           ///< 한 사람이 보는 이웃 수 상한
        float mPushStrength{4.0f};          ///< 겹친 거리 1m당 밀어내는 속도(1/s)
        float mMaxPushSpeed{2.0f};          ///< 밀어내는 속도의 상한(m/s)
        float mLookAhead{1.0f};             ///< 앞사람을 보고 감속하기 시작하는 거리(m)
        float mBlockedThreshold{0.15f};     ///< 속도 비율이 이보다 낮으면 막힘 대기로 봅니다
        bool mAllowPushOffEdges{false};     ///< 이웃에게 밀려서도 가장자리 밖으로 떨어질 수 있는지. 끄면 스스로 걸어 나갈 때만 떨어집니다
        float mMinSpeedScale{0.15f};        ///< 막혀도 이 비율만큼은 앞으로 밉니다. 0이면 마주 선 사람끼리 영영 멈춥니다

        float mGravity{9.8f};               ///< 낙하·점프 중력(m/s²)
        float mFallRemoveDepth{20.0f};      ///< 가장 낮은 바닥보다 이만큼 떨어지면 지웁니다(m)

        float mJumpDistanceCells{2.0f};     ///< 점프 수평 거리(칸). 다음 단계에서 씁니다
        float mJumpHeight{1.5f};            ///< 점프 최고 높이(m). 다음 단계에서 씁니다

        Uint32 mMaxDebugBoxes{1000};        ///< 디버그 박스로 그릴 최대 인원. 그 이상은 시간만 잽니다
    };

}
