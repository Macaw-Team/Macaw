/**
 * @file FCrowdBurnEffects.h
 * @brief 용암에 빠진 자리에 불꽃·불씨·연기 이펙트를 터뜨리는 그리기 연결입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Math/FVector.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"

#include <unordered_map>

namespace Engine {

    class AActor;
    class UWorld;
    struct FCrowdSettings;

    /**
     * @brief 용암에 빠진 위치마다 파티클 이펙트(P_LavaBurn)를 터뜨립니다.
     * @details 수천 명이 한꺼번에 빠질 수 있으므로 사람마다 이펙트를 만들지 않습니다.
     *          바닥을 mBurnEffectCellSize 칸으로 나눠 같은 칸에서는 mBurnEffectCooldown 안에 한 번만 터뜨리고,
     *          파티클 액터는 최대 mBurnEffectMaxActive개를 미리 만들어 돌려 씁니다(다 쓰고 있으면 가장 오래된 것을 다시 씀).
     *          군중 시뮬레이션은 이 클래스를 모릅니다. 타기 시작한 위치(FCrowdStats::mBurnStarts)만 넘겨받습니다.
     */
    class FCrowdBurnEffects {
    public:
        /**
         * @brief 이번 Tick에 타기 시작한 위치들로 이펙트를 터뜨립니다.
         * @param[in] World 플레이 중인 월드입니다.
         * @param[in] BurnStarts 이번 Tick에 용암에 빠진 사람의 위치(용암 표면)입니다.
         * @param[in] Settings 칸 크기, 쿨다운, 최대 개수 설정입니다.
         * @param[in] DeltaTime 이번 프레임 시간(초)입니다.
         */
        void Sync(Engine::UWorld& World, const Core::TArray<FVector>& BurnStarts, const Engine::FCrowdSettings& Settings, float DeltaTime);

        /**
         * @brief 만든 파티클 액터를 모두 지웁니다.
         * @param[in] World 액터를 만든 월드입니다.
         */
        void Clear(Engine::UWorld& World);

        /**
         * @brief 액터를 지우지 않고 목록만 비웁니다. 월드가 이미 정리 중일 때 씁니다.
         */
        void Forget();

    private:
        /** @brief 돌려 쓰는 파티클 액터 하나입니다. */
        struct FSlot {
            CoreUObject::TObjectRef<Engine::AActor> mActor{}; ///< 파티클 시스템 액터
            double mStartTime{-1.0};                          ///< 마지막으로 터뜨린 시각(mTime 기준). 음수면 아직 안 씀
        };

        /**
         * @brief 한 자리에서 이펙트를 터뜨립니다. 빈 액터가 없으면 새로 만들거나 가장 오래된 것을 다시 씁니다.
         */
        void Fire(Engine::UWorld& World, const FVector& Location, Uint32 MaxActive);

        Core::TArray<FSlot> mSlots{};                          ///< 파티클 액터 목록
        std::unordered_map<Uint64, double> mCellLastFire{};     ///< 칸 번호 → 마지막으로 터뜨린 시각
        double mTime{};                                        ///< 흐른 시간(초)
        Uint32 mSerial{};                                      ///< 액터 이름 일련번호
        bool mFailed{};                                        ///< 액터를 만들지 못했으면 true. 로그를 한 번만 남깁니다
    };

}
