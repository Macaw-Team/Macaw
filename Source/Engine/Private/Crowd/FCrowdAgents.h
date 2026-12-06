/**
 * @file FCrowdAgents.h
 * @brief 군중 전체를 속성별 배열(SoA)로 담는 저장소입니다.
 * @ingroup Engine
 */

#pragma once

#include "Engine/Crowd/CrowdTypes.h"

#include <limits>

namespace Engine {

    /**
     * @brief 사람을 지울 이유입니다.
     */
    enum class ECrowdRemoveReason : Uint8 {
        None,     ///< 지우지 않음
        Arrived,  ///< 출구에 도착
        Fell,     ///< 떨어짐
        Burned    ///< 용암에 빠짐
    };

    /**
     * @brief 군중 전체의 데이터입니다. 사람 한 명 = 모든 배열의 같은 번호입니다.
     * @details UE Mass의 Fragment처럼 속성마다 배열을 따로 둡니다. 처리 단계는 필요한 배열만 읽습니다.
     *          사람별 액터는 없습니다.
     */
    struct FCrowdAgents {
        /** @brief 아직 어떤 칸에도 들어서지 않았음을 나타내는 칸 번호입니다. 첫 프레임에 "칸에 들어섬"을 일으킵니다. */
        static constexpr Int32 NoCell{std::numeric_limits<Int32>::min()};

        Core::TArray<float> mPosX{};        ///< 위치 X
        Core::TArray<float> mPosY{};        ///< 위치 Y
        Core::TArray<float> mPosZ{};        ///< 위치 Z (발바닥)
        Core::TArray<float> mVelX{};        ///< 속도 X
        Core::TArray<float> mVelY{};        ///< 속도 Y
        Core::TArray<float> mVelZ{};        ///< 속도 Z (낙하·점프에만 씀)
        Core::TArray<float> mForceX{};      ///< 이웃이 밀어내는 속도 X (Avoidance가 채움)
        Core::TArray<float> mForceY{};      ///< 이웃이 밀어내는 속도 Y
        Core::TArray<Uint8> mPlayerPushed{}; ///< 이번 프레임에 플레이어에게 밀렸으면 1 (Avoidance가 채움). 가장자리 밖으로 밀려 떨어질지 가릅니다
        Core::TArray<float> mKnockX{};      ///< 넉백 처음 속도 X(m/s). 남은 시간 비율만큼 걷기 속도에 더해집니다
        Core::TArray<float> mKnockY{};      ///< 넉백 처음 속도 Y(m/s)
        Core::TArray<float> mKnockTime{};   ///< 넉백 남은 시간(초). 0이면 넉백 없음
        Core::TArray<float> mLandTime{};    ///< 착지 후 착지 구간 남은 시간(초). 0보다 크면 mLandSpeedScale배 속도로만 움직입니다(착지 애니메이션 구간)
        Core::TArray<float> mLandSpeedScale{}; ///< 착지 구간의 속도 배율. 낙하 착지는 0(정지), 점프 착지는 mJumpLandSpeedScale
        Core::TArray<float> mBurnTime{};    ///< 용암에 빠진 뒤 흐른 시간(초). 0이면 타고 있지 않습니다. mBurnDuration에 닿으면 지웁니다
        Core::TArray<float> mYaw{};         ///< 바라보는 방향(라디안). 회전 속도 상한을 받으며 진행 방향을 따라갑니다
        Core::TArray<float> mWalkSpeed{};   ///< 사람마다 다른 걷기 속도
        Core::TArray<float> mTurnRate{};    ///< 사람마다 다른 회전 속도 상한(라디안/초)
        Core::TArray<float> mSpeedScale{};  ///< 앞이 막힌 정도에 따른 속도 비율 (1 = 자유, 0 = 막힘)
        Core::TArray<float> mTurnPoint{};   ///< 대기 중인 회전을 실행할 지점 (옛 방향 축 위의 월드 좌표)
        Core::TArray<float> mAnimTime{};    ///< 애니메이션 클립 시간
        Core::TArray<Uint8> mClipKind{};    ///< 지금 그리는 클립 종류(FCrowdBatRenderer의 EClipKind). 255는 아직 정하지 않음
        Core::TArray<Uint8> mPrevKind{};    ///< 크로스페이드 중인 이전 클립 종류. 255면 섞지 않음
        Core::TArray<float> mBlend{};       ///< 이전 클립에서 현재 클립으로 넘어간 진행(0..1). 1이면 끝
        Core::TArray<float> mSmoothSpeed{}; ///< 걷기 속도 대비 현재 속도 비율을 시간으로 부드럽게 한 값. 클립(Idle/Walk/Run) 고르기에만 씁니다(FCrowdBatRenderer가 갱신)
        Core::TArray<Int32> mCellX{};       ///< 마지막으로 들어선 칸 X
        Core::TArray<Int32> mCellY{};       ///< 마지막으로 들어선 칸 Y
        Core::TArray<Int32> mCellZ{};       ///< 마지막으로 들어선 칸 층
        Core::TArray<Engine::ECrowdHeading> mHeading{};         ///< 진행 방향
        Core::TArray<Engine::ECrowdHeading> mPendingHeading{};  ///< 회전 지점에 닿으면 바꿀 방향
        Core::TArray<Uint8> mHasPendingTurn{};                  ///< 대기 중인 회전이 있으면 1
        Core::TArray<float> mJumpPoint{};                       ///< 대기 중인 점프를 뛸 지점 (진행 방향 축 위의 월드 좌표)
        Core::TArray<float> mJumpLandZ{};                       ///< 점프 중 내려앉을 바닥 높이
        Core::TArray<Uint8> mJumpIsHigh{};                      ///< 대기 중인 점프가 높이 점프면 1
        Core::TArray<float> mJumpTime{};                        ///< 점프를 시작한 뒤 흐른 시간(초). 점프 시작·반복·착지 클립 고르기에 씁니다
        Core::TArray<Uint8> mHasPendingJump{};                  ///< 대기 중인 점프가 있으면 1
        Core::TArray<float> mFallOriginX{};                     ///< 마지막으로 떨어지기 시작한 위치 X (실제로 떨어져 죽을 때 HUD에 알리는 위치)
        Core::TArray<float> mFallOriginY{};                     ///< 마지막으로 떨어지기 시작한 위치 Y
        Core::TArray<float> mFallOriginZ{};                     ///< 마지막으로 떨어지기 시작한 위치 Z
        Core::TArray<Engine::ECrowdAgentState> mState{};        ///< 상태
        Core::TArray<Engine::ECrowdRemoveReason> mRemove{};     ///< 이번 프레임 끝에 지울 이유
        Core::TArray<Uint8> mVariant{};                         ///< 캐릭터 종류 번호. 생성할 때 한 번 정합니다. 순서가 바뀌는 RemoveSwap에도 사람과 함께 움직입니다
        Core::TArray<Uint32> mHold{};                           ///< 0이면 자유. 0이 아니면 그 번호의 대기 무리(갇혀 있는 사람)라 풀려날 때까지 제자리에 서 있습니다(ACrowdSpawner ShowWaitingCrowd)
        Core::TArray<Uint32> mTag{};                            ///< 0이면 일반 사람. 0이 아니면 액터가 따로 그리는 사람(VIP 합류 인원)이라 BAT 그리기에서 뺍니다. 번호로 그 사람을 찾습니다

        /** @brief 사람 수입니다. */
        Uint32 Num() const {
            return static_cast<Uint32>(mPosX.size());
        }

        /** @brief 모든 배열에 같은 함수를 적용합니다. 배열을 늘리거나 지울 때 빠뜨리지 않게 한곳에 모읍니다. */
        template <typename FFunction>
        void ForEachArray(FFunction&& Function) {
            Function(mPosX); Function(mPosY); Function(mPosZ);
            Function(mVelX); Function(mVelY); Function(mVelZ);
            Function(mForceX); Function(mForceY); Function(mPlayerPushed);
            Function(mKnockX); Function(mKnockY); Function(mKnockTime); Function(mLandTime); Function(mLandSpeedScale); Function(mBurnTime);
            Function(mYaw); Function(mWalkSpeed); Function(mTurnRate); Function(mSpeedScale); Function(mTurnPoint); Function(mAnimTime); Function(mSmoothSpeed); Function(mClipKind); Function(mPrevKind); Function(mBlend);
            Function(mCellX); Function(mCellY); Function(mCellZ);
            Function(mHeading); Function(mPendingHeading); Function(mHasPendingTurn);
            Function(mJumpPoint); Function(mJumpLandZ); Function(mJumpIsHigh); Function(mHasPendingJump); Function(mJumpTime);
            Function(mFallOriginX); Function(mFallOriginY); Function(mFallOriginZ);
            Function(mState); Function(mRemove); Function(mVariant); Function(mHold); Function(mTag);
        }

        /** @brief 미리 공간을 잡습니다. */
        void Reserve(Uint32 Count) {
            ForEachArray([Count](auto& Array) { Array.reserve(Count); });
        }

        /** @brief 모두 지웁니다. */
        void Clear() {
            ForEachArray([](auto& Array) { Array.clear(); });
        }

        /**
         * @brief 사람 한 명을 추가합니다.
         * @return 추가한 사람의 번호입니다.
         */
        Uint32 Add(float X, float Y, float Z, Engine::ECrowdHeading Heading, float WalkSpeed, float TurnRate, float AnimTime, Uint8 Variant = 0, Uint32 Tag = 0) {
            mPosX.push_back(X); mPosY.push_back(Y); mPosZ.push_back(Z);
            mVelX.push_back(0.0f); mVelY.push_back(0.0f); mVelZ.push_back(0.0f);
            mForceX.push_back(0.0f); mForceY.push_back(0.0f); mPlayerPushed.push_back(0);
            mKnockX.push_back(0.0f); mKnockY.push_back(0.0f); mKnockTime.push_back(0.0f); mLandTime.push_back(0.0f); mLandSpeedScale.push_back(0.0f); mBurnTime.push_back(0.0f);
            mYaw.push_back(CrowdHeading::Yaw(Heading));
            mWalkSpeed.push_back(WalkSpeed);
            mTurnRate.push_back(TurnRate);
            mSpeedScale.push_back(1.0f);
            mTurnPoint.push_back(0.0f);
            mAnimTime.push_back(AnimTime);
            mSmoothSpeed.push_back(1.0f);
            mClipKind.push_back(255);
            mPrevKind.push_back(255);
            mBlend.push_back(1.0f);
            mCellX.push_back(NoCell); mCellY.push_back(NoCell); mCellZ.push_back(NoCell);
            mHeading.push_back(Heading);
            mPendingHeading.push_back(Heading);
            mHasPendingTurn.push_back(0);
            mJumpPoint.push_back(0.0f);
            mJumpLandZ.push_back(Z);
            mJumpIsHigh.push_back(0);
            mHasPendingJump.push_back(0);
            mJumpTime.push_back(0.0f);
            mFallOriginX.push_back(X); mFallOriginY.push_back(Y); mFallOriginZ.push_back(Z);
            mState.push_back(Engine::ECrowdAgentState::Walk);
            mRemove.push_back(Engine::ECrowdRemoveReason::None);
            mVariant.push_back(Variant);
            mHold.push_back(0);
            mTag.push_back(Tag);

            return Num() - 1;
        }

        /**
         * @brief 사람 한 명을 지웁니다. 배열 끝 사람을 그 자리로 옮겨서 지웁니다.
         * @note 반복문 안에서 부르면 옮겨 온 사람을 건너뜁니다. 그래서 Despawn 단계에서 뒤에서부터만 부릅니다.
         */
        void RemoveSwap(Uint32 Index) {
            ForEachArray([Index](auto& Array) {
                Array[Index] = Array.back();
                Array.pop_back();
            });
        }
    };

}
