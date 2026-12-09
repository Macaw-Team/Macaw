/**
 * @file FCrowdTrailEffects.h
 * @brief 하늘로 솟거나 로고로 날아가는 사람 뒤에 빛 꼬리 파티클(P_AscendTrail)을 남기는 그리기 연결입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Math/FVector.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"

namespace Engine {

    class AActor;
    class UParticleSystemComponent;
    class UWorld;
    struct FCrowdSettings;

    /** @brief 하늘에서 내려오는 빛줄기 하나입니다. */
    struct FCrowdLightColumn {
        FVector mBase{};    ///< 바닥 가운데(월드)
        float mHeight{};    ///< 높이(m)
        float mRadius{};    ///< 반지름(m)
    };

    /**
     * @brief 날아가는 사람 자리마다 빛 알갱이를 조금씩 뿌려 꼬리처럼 보이게 합니다.
     * @details FCrowdBurnEffects와 같은 방식입니다. 파티클 컴포넌트는 하나만 만들고 템플릿으로 에셋(기본 Particles/Heaven/P_AscendTrail)을 겁니다.
     *          에셋의 에미터 0은 스스로 뿜지 않고(Rate 0, 무한 반복), 매 간격(mAscendTrailInterval)마다 넘겨받은 위치들에 ForceSpawn으로 넣습니다.
     *          알갱이는 제자리에 남아 천천히 식고 작아지므로, 사람이 빠르게 움직이면 지나온 길이 빛줄기로 보입니다.
     *          동시에 꼬리를 다는 인원은 mAscendTrailMax로 자릅니다. 위치 목록은 호출하는 쪽이 이미 그 수만큼만 넘깁니다.
     */
    class FCrowdTrailEffects {
    public:
        FCrowdTrailEffects();
        ~FCrowdTrailEffects();

        FCrowdTrailEffects(const FCrowdTrailEffects&) = delete;
        FCrowdTrailEffects& operator=(const FCrowdTrailEffects&) = delete;

        /**
         * @brief 간격이 됐으면 넘겨받은 위치마다 꼬리 알갱이를 뿌립니다.
         * @param[in] World 플레이 중인 월드입니다.
         * @param[in] Positions 이번 프레임에 꼬리를 달 사람의 위치(몸 가운데)입니다. 비어 있으면 아무것도 하지 않습니다.
         * @param[in] Settings 간격, 한 번에 뿌리는 수, 에셋 경로입니다.
         * @param[in] DeltaTime 이번 프레임 시간(초)입니다.
         */
        void Sync(Engine::UWorld& World, const Core::TArray<FVector>& Positions, const Engine::FCrowdSettings& Settings, float DeltaTime);

        /**
         * @brief 간격이 됐으면 빛줄기마다 빛 안개(에미터 2)와 떠오르는 금빛 알갱이(에미터 1)를 뿌립니다.
         * @details 에셋에 에미터가 3개 미만이면 아무것도 하지 않습니다. 수·간격·반지름은 Settings의 AscendColumn 값입니다.
         */
        void SyncColumns(Engine::UWorld& World, const Core::TArray<Engine::FCrowdLightColumn>& Columns, const Engine::FCrowdSettings& Settings, float DeltaTime);

        /** @brief 파티클 액터를 지우고 상태를 비웁니다. */
        void Clear(Engine::UWorld& World);

        /** @brief 액터를 지우지 않고 상태만 비웁니다. 월드가 이미 정리 중일 때 씁니다. */
        void Forget();

    private:
        /** @brief 파티클 컴포넌트가 없으면 액터를 만들고 TemplatePath 에셋을 겁니다. 실패하면 nullptr입니다. */
        Engine::UParticleSystemComponent* EnsureEffect(Engine::UWorld& World, const Core::FString& TemplatePath);

        CoreUObject::TObjectRef<Engine::AActor> mActor{};  ///< 파티클 컴포넌트를 가진 액터
        float mTimer{};                                    ///< 다음 뿌리기까지 남은 시간(초)
        float mColumnTimer{};                              ///< 다음 빛줄기 뿌리기까지 남은 시간(초)
        Uint32 mSeed{20261206u};                           ///< 빛줄기 자리를 흩는 간단한 난수 상태
        bool mFailed{};                                    ///< 액터를 만들지 못했으면 true. 로그를 한 번만 남깁니다
    };

}
