/**
 * @file FCrowdAscend.h
 * @brief 출구에 도착한 사람이 흰빛으로 밝아지며 하늘로 솟아올라 사라지는 "승천"입니다.
 * @ingroup Engine
 */

#pragma once

#include "Crowd/FCrowdProcessors.h"
#include "Engine/Crowd/FCrowdSettings.h"

#include <algorithm>
#include <cmath>

namespace Engine {

    /**
     * @brief 출구에 도착해 하늘로 솟는 사람들입니다. 걷기 군중(FCrowdAgents)과 따로 들고 있습니다.
     * @details 도착한 사람은 군중에서 지우고(도착 수는 그대로 셉니다) 여기로 옮깁니다. 걷기 단계를 받지 않고
     *          웅크림(mAscendCrouchTime) → 처음 속도로 튀어오름 → 가속하며 상승 → mAscendVanishHeight 위에서 사라짐 순서로만 움직입니다.
     *          빛 세기(0..1)는 도착한 순간부터 mAscendGlowTime 동안 0에서 1로 올라갑니다. 그리기는 FCrowdBatRenderer가 Fall 클립으로 합니다.
     */
    struct FCrowdAscend {
        Core::TArray<float> mX{};        ///< 발 위치 X
        Core::TArray<float> mY{};        ///< 발 위치 Y
        Core::TArray<float> mZ{};        ///< 발 위치 Z (웅크림 깊이는 그릴 때 뺍니다)
        Core::TArray<float> mBaseZ{};    ///< 도착한 출구 바닥 높이. 사라지는 높이의 기준입니다
        Core::TArray<float> mVelZ{};     ///< 상승 속도(m/s)
        Core::TArray<float> mAge{};      ///< 도착한 뒤 흐른 시간(초)
        Core::TArray<float> mYaw{};      ///< 바라보던 방향(라디안)
        Core::TArray<float> mAnimTime{}; ///< 애니메이션 시작 시점
        Core::TArray<Uint8> mVariant{};  ///< 캐릭터 종류 번호
        Uint32 mTotal{};                 ///< 지금까지 들어온 누적 인원

        /** @brief 지금 솟고 있는 인원입니다. */
        Uint32 Num() const {
            return static_cast<Uint32>(mX.size());
        }

        /** @brief 모두 비웁니다. */
        void Clear() {
            *this = FCrowdAscend{};
        }

        /** @brief 출구에 도착한 사람 하나를 넣습니다. */
        void Add(const Engine::FCrowdStats::FArrival& Arrival) {
            mX.push_back(Arrival.mPosition.x);
            mY.push_back(Arrival.mPosition.y);
            mZ.push_back(Arrival.mPosition.z);
            mBaseZ.push_back(Arrival.mExitCenter.z);
            mVelZ.push_back(0.0f);
            mAge.push_back(0.0f);
            mYaw.push_back(Arrival.mYaw);
            mAnimTime.push_back(Arrival.mAnimTime);
            mVariant.push_back(Arrival.mVariant);
            ++mTotal;
        }

        /** @brief 웅크림이 끝난 사람을 위로 가속시키고, 충분히 올라간 사람을 지웁니다. */
        void Update(const Engine::FCrowdSettings& Settings, float DeltaTime) {
            const float Crouch{std::max(Settings.mAscendCrouchTime, 0.0f)};
            const float Accel{std::max(Settings.mAscendAcceleration, 0.0f)};
            const float MaxSpeed{std::max(Settings.mAscendMaxSpeed, 0.1f)};
            const float Vanish{std::max(Settings.mAscendVanishHeight, 1.0f)};

            Uint32 Write{};

            for (Uint32 Index{}; Index < Num(); ++Index) {
                const float Before{mAge[Index]};
                mAge[Index] += DeltaTime;

                // 웅크림이 이번 프레임에 끝났으면 처음 속도로 튀어오릅니다.
                if (Before < Crouch && mAge[Index] >= Crouch) {
                    mVelZ[Index] = std::max(Settings.mAscendStartSpeed, 0.0f);
                }

                if (mAge[Index] >= Crouch) {
                    mVelZ[Index] = std::min(mVelZ[Index] + Accel * DeltaTime, MaxSpeed);
                    mZ[Index] += mVelZ[Index] * DeltaTime;
                }

                if (mZ[Index] - mBaseZ[Index] > Vanish) {
                    continue;
                }

                if (Write != Index) {
                    mX[Write] = mX[Index];
                    mY[Write] = mY[Index];
                    mZ[Write] = mZ[Index];
                    mBaseZ[Write] = mBaseZ[Index];
                    mVelZ[Write] = mVelZ[Index];
                    mAge[Write] = mAge[Index];
                    mYaw[Write] = mYaw[Index];
                    mAnimTime[Write] = mAnimTime[Index];
                    mVariant[Write] = mVariant[Index];
                }

                ++Write;
            }

            mX.resize(Write);
            mY.resize(Write);
            mZ.resize(Write);
            mBaseZ.resize(Write);
            mVelZ.resize(Write);
            mAge.resize(Write);
            mYaw.resize(Write);
            mAnimTime.resize(Write);
            mVariant.resize(Write);
        }

        /** @brief Index번째 사람의 빛 세기(0..1)입니다. */
        float Glow(Uint32 Index, const Engine::FCrowdSettings& Settings) const {
            const float Time{std::max(Settings.mAscendGlowTime, 0.01f)};
            return std::clamp(mAge[Index] / Time, 0.0f, 1.0f) * std::clamp(Settings.mAscendGlow, 0.0f, 1.0f);
        }

        /** @brief Index번째 사람을 그릴 발 높이입니다. 웅크리는 동안 조금 내려갑니다. */
        float DrawZ(Uint32 Index, const Engine::FCrowdSettings& Settings) const {
            const float Crouch{std::max(Settings.mAscendCrouchTime, 0.0f)};

            if (Crouch <= 0.0f || mAge[Index] >= Crouch) {
                return mZ[Index];
            }

            // 웅크림: 0 → 깊이 → 0 으로 한 번 내려갔다 올라옵니다.
            const float T{mAge[Index] / Crouch};
            return mZ[Index] - std::sin(T * 3.14159265f) * std::max(Settings.mAscendCrouchDepth, 0.0f);
        }
    };

}
