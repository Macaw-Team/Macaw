/**
 * @file FCrowdBurnEffects.h
 * @brief 용암에 빠진 자리에 불꽃·불씨·연기 파티클(P_LavaBurn)을 뿌리는 그리기 연결입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Math/FVector.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"

#include <unordered_map>

namespace Engine {

    class AActor;
    class UParticleSystemComponent;
    class UWorld;
    struct FCrowdSettings;

    /**
     * @brief 용암에 빠진 위치마다 불꽃·불씨·검은 연기 파티클을 뿌립니다.
     * @details 파티클 컴포넌트는 하나만 만들고 템플릿으로 에셋 Particles/LavaBurn/P_LavaBurn을 겁니다.
     *          에셋의 에미터 네 개(0 연기, 1 불꽃, 2 불씨, 3 떠오르는 불똥)는 스스로 뿜지 않고(Rate 0, 무한 반복),
     *          사람이 빠질 때마다 그 자리에 ForceSpawn으로 파티클을 직접 넣습니다. 그래서 이펙트를 몇 군데에서 동시에
     *          피워도 액터·컴포넌트 수는 늘지 않고, 파티클 수만 MaxActiveParticles 상한 안에서 늘어납니다.
     *          모양(수명, 속도, 크기, 색)은 에셋에서, 에셋 경로와 뿌리는 양·간격은 스포너 Settings의 "Crowd Lava"(FCrowdSettings)에서 고칩니다.
     *          수천 명이 한꺼번에 빠질 수 있으므로 바닥을 mBurnEffectCellSize 칸으로 나눠 같은 칸에서는
     *          mBurnEffectCooldown 안에 한 번만 불 자리를 만들고, 불 자리는 최대 mBurnEffectMaxActive개만 유지합니다.
     *          군중 시뮬레이션은 이 클래스를 모릅니다. 타기 시작한 위치(FCrowdStats::mBurnStarts)만 넘겨받습니다.
     */
    class FCrowdBurnEffects {
    public:
        FCrowdBurnEffects();
        ~FCrowdBurnEffects();

        FCrowdBurnEffects(const FCrowdBurnEffects&) = delete;
        FCrowdBurnEffects& operator=(const FCrowdBurnEffects&) = delete;

        /**
         * @brief 이번 Tick에 타기 시작한 위치에 불 자리를 만들고, 타고 있는 자리마다 파티클을 뿌립니다.
         * @param[in] World 플레이 중인 월드입니다.
         * @param[in] BurnStarts 이번 Tick에 용암에 빠진 사람의 위치(용암 표면)입니다.
         * @param[in] Settings 칸 크기, 쿨다운, 최대 불 자리 수, 타는 시간 설정입니다.
         * @param[in] DeltaTime 이번 프레임 시간(초)입니다.
         */
        void Sync(Engine::UWorld& World, const Core::TArray<FVector>& BurnStarts, const Engine::FCrowdSettings& Settings, float DeltaTime);

        /**
         * @brief 파티클 액터를 지우고 상태를 비웁니다.
         * @param[in] World 액터를 만든 월드입니다.
         */
        void Clear(Engine::UWorld& World);

        /**
         * @brief 액터를 지우지 않고 상태만 비웁니다. 월드가 이미 정리 중일 때 씁니다.
         */
        void Forget();

    private:
        /** @brief 지금 타고 있는 자리 하나입니다. */
        struct FFire {
            FVector mLocation{};    ///< 불 자리(용암 표면)
            float mRemaining{};     ///< 남은 시간(초)
            float mFlameTimer{};    ///< 다음 불꽃까지 남은 시간(초)
            float mSmokeTimer{};    ///< 다음 연기까지 남은 시간(초)
            float mEmberTimer{};    ///< 다음 불씨까지 남은 시간(초)
            float mRisingTimer{};   ///< 다음 떠오르는 불똥까지 남은 시간(초)
        };

        /** @brief 파티클 컴포넌트가 없으면 액터를 만들고 TemplatePath 에셋을 겁니다. 실패하면 nullptr입니다. */
        Engine::UParticleSystemComponent* EnsureEffect(Engine::UWorld& World, const Core::FString& TemplatePath);

        /** @brief Index번째 에미터에 Count개를 Location에서 만듭니다. */
        void Emit(Engine::UParticleSystemComponent& Effect, Index_t Emitter, Uint32 Count, const FVector& Location) const;

        /** @brief 첫 불 자리 0.5초 뒤 한 번, 컴포넌트가 살아서 파티클을 갖고 있는지 로그로 남깁니다. */
        void LogHealth(Engine::UParticleSystemComponent& Effect);

        CoreUObject::TObjectRef<Engine::AActor> mActor{};           ///< 파티클 컴포넌트를 가진 액터
        Core::TArray<FFire> mFires{};                               ///< 타고 있는 자리
        std::unordered_map<Uint64, double> mCellLastFire{};         ///< 칸 번호 → 마지막으로 불 자리를 만든 시각
        double mTime{};                                             ///< 흐른 시간(초)
        double mFirstFireTime{-1.0};                                ///< 첫 불 자리 시각. 음수면 아직 없음
        bool mHealthLogged{};                                       ///< 진단 로그를 남겼으면 true
        bool mFailed{};                                             ///< 액터를 만들지 못했으면 true. 로그를 한 번만 남깁니다
    };

}
