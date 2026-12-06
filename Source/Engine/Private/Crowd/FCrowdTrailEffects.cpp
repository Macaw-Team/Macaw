/**
 * @file FCrowdTrailEffects.cpp
 * @brief 하늘로 솟거나 로고로 날아가는 사람 뒤에 빛 꼬리 파티클(P_AscendTrail)을 남기는 그리기 연결을 구현합니다.
 * @ingroup Engine
 */

#include "Crowd/FCrowdTrailEffects.h"
#include "Core/Log/Log.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/AParticleSystemActor.h"
#include "Engine/Component/UParticleSystemComponent.h"
#include "Engine/Crowd/FCrowdSettings.h"
#include "Engine/Particles/FParticleEmitterInstance.h"
#include "Engine/Particles/UParticleSystem.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>

namespace Engine {

    /** @brief 이 파일에서만 쓰는 값입니다. */
    namespace {
        constexpr const char* EffectName{"CrowdTrailFx"};

        // 에셋의 꼬리 에미터 번호. 에셋을 만드는 도구: 프로젝트 파일 heaven/tools/gen_heaven_assets.py
        constexpr Index_t TrailEmitter{0};
        constexpr Index_t MoteEmitter{1};  ///< 천천히 떠오르는 금빛 알갱이
        constexpr Index_t HazeEmitter{2};  ///< 크고 옅은 빛 안개(빛줄기 몸통)
        constexpr Index_t BeamEmitter{3};  ///< 사람 몸 전체를 감싸는 빛기둥(짧게 살아 사람을 따라간다)

        // 간격이 0이어도 한 프레임에 여러 번 돌지 않게 막는 최소 간격(초)
        constexpr float MinInterval{0.005f};

        Engine::UParticleSystemComponent* GetEffect(Engine::AActor* Actor) {
            auto* Particles{CoreUObject::Cast<Engine::AParticleSystemActor>(Actor)};

            return Particles != nullptr ? Particles->GetParticleSystemComponent() : nullptr;
        }
    }

    FCrowdTrailEffects::FCrowdTrailEffects() = default;

    FCrowdTrailEffects::~FCrowdTrailEffects() {
        Forget();
    }

    void FCrowdTrailEffects::Sync(Engine::UWorld& World, const Core::TArray<FVector>& Positions, const Engine::FCrowdSettings& Settings, float DeltaTime) {
        if (Positions.empty() || Settings.mAscendTrailMax == 0 || (Settings.mAscendTrailBurst == 0 && Settings.mAscendBeamBurst == 0)) {
            return;
        }

        mTimer -= DeltaTime;

        if (mTimer > 0.0f) {
            return;
        }

        mTimer = std::max(Settings.mAscendTrailInterval, MinInterval);

        Engine::UParticleSystemComponent* Effect{EnsureEffect(World, Settings.mAscendTrailTemplate)};

        if (Effect == nullptr) {
            return;
        }

        const auto& Instances{Effect->GetEmitterInstances()};

        if (TrailEmitter >= Instances.size() || Instances[TrailEmitter] == nullptr) {
            return;
        }

        const Int32 Burst{static_cast<Int32>(std::min<Uint32>(Settings.mAscendTrailBurst, 64u))};
        // 빛기둥 에미터가 없는 예전 에셋이면 꼬리만 뿌립니다
        Engine::FParticleEmitterInstance* Beam{BeamEmitter < Instances.size() ? Instances[BeamEmitter].get() : nullptr};
        const Int32 BeamBurst{static_cast<Int32>(std::min<Uint32>(Settings.mAscendBeamBurst, 64u))};

        for (const FVector& Position : Positions) {
            if (Burst > 0) {
                Instances[TrailEmitter]->ForceSpawn(Burst, Position, FVector{0.0f, 0.0f, 0.0f});
            }

            if (Beam != nullptr && BeamBurst > 0) {
                Beam->ForceSpawn(BeamBurst, Position, FVector{0.0f, 0.0f, 0.0f});
            }
        }
    }

    void FCrowdTrailEffects::SyncColumns(Engine::UWorld& World, const Core::TArray<Engine::FCrowdLightColumn>& Columns, const Engine::FCrowdSettings& Settings, float DeltaTime) {
        if (Columns.empty() || (Settings.mAscendColumnHaze == 0 && Settings.mAscendColumnMotes == 0)) {
            return;
        }

        mColumnTimer -= DeltaTime;

        if (mColumnTimer > 0.0f) {
            return;
        }

        mColumnTimer = std::max(Settings.mAscendColumnInterval, MinInterval);

        Engine::UParticleSystemComponent* Effect{EnsureEffect(World, Settings.mAscendTrailTemplate)};

        if (Effect == nullptr) {
            return;
        }

        const auto& Instances{Effect->GetEmitterInstances()};

        if (Instances.size() <= HazeEmitter || Instances[MoteEmitter] == nullptr || Instances[HazeEmitter] == nullptr) {
            return;
        }

        // 0..1 난수(LCG). 모양만 흩으면 되므로 가볍게 씁니다
        auto Unit{[this]() {
            mSeed = mSeed * 1664525u + 1013904223u;
            return static_cast<float>(mSeed >> 8) / 16777216.0f;
        }};
        constexpr float TwoPi{6.28318530717959f};
        const Uint32 Haze{std::min<Uint32>(Settings.mAscendColumnHaze, 32u)};
        const Uint32 Motes{std::min<Uint32>(Settings.mAscendColumnMotes, 64u)};

        for (const Engine::FCrowdLightColumn& Column : Columns) {
            // 빛 안개: 기둥 안쪽 아무 높이에, 가운데로 몰리게 뿌립니다
            for (Uint32 Index{}; Index < Haze; ++Index) {
                const float Angle{Unit() * TwoPi};
                const float Distance{Unit() * Column.mRadius * 0.6f};
                const FVector Position{Column.mBase.x + std::cos(Angle) * Distance, Column.mBase.y + std::sin(Angle) * Distance, Column.mBase.z + Unit() * Column.mHeight};
                Instances[HazeEmitter]->ForceSpawn(1, Position, FVector{0.0f, 0.0f, 0.0f});
            }

            // 금빛 알갱이: 기둥 전체 굵기로, 아래쪽 절반에서 생겨 위로 떠오릅니다
            for (Uint32 Index{}; Index < Motes; ++Index) {
                const float Angle{Unit() * TwoPi};
                const float Distance{std::sqrt(Unit()) * Column.mRadius};
                const FVector Position{Column.mBase.x + std::cos(Angle) * Distance, Column.mBase.y + std::sin(Angle) * Distance, Column.mBase.z + Unit() * Column.mHeight * 0.5f};
                Instances[MoteEmitter]->ForceSpawn(1, Position, FVector{0.0f, 0.0f, 0.0f});
            }
        }
    }

    Engine::UParticleSystemComponent* FCrowdTrailEffects::EnsureEffect(Engine::UWorld& World, const Core::FString& TemplatePath) {
        if (Engine::UParticleSystemComponent* Existing{GetEffect(mActor.Get())}) {
            return Existing;
        }

        if (mFailed) {
            return nullptr;
        }

        if (TemplatePath.empty()) {
            mFailed = true;
            UE_LOG(LogTemp, Log, "CrowdTrailFx: Crowd Ascend > AscendTrailTemplate is empty, so no light trails.");

            return nullptr;
        }

        auto* Actor{CoreUObject::Cast<Engine::AParticleSystemActor>(World.SpawnActor(Engine::AParticleSystemActor::StaticClass()))};
        Engine::UParticleSystemComponent* Effect{Actor != nullptr ? Actor->GetParticleSystemComponent() : nullptr};

        if (Effect == nullptr) {
            mFailed = true;
            UE_LOG(LogTemp, Warning, "CrowdTrailFx: cannot spawn a particle system actor.");

            return nullptr;
        }

        Actor->SetName(EffectName);

        // 파티클은 월드 좌표로 넣으므로 액터 위치는 상관없습니다.
        Effect->SetTemplatePath(TemplatePath);

        if (Effect->GetTemplate() == nullptr || Effect->GetEmitterInstances().size() <= TrailEmitter) {
            mFailed = true;
            UE_LOG(LogTemp, Warning, "CrowdTrailFx: {} is missing or has no emitter.", TemplatePath);
            World.DestroyActor(CoreUObject::MakeObjectRef<Engine::AActor>(Actor));

            return nullptr;
        }

        mActor = CoreUObject::MakeObjectRef<Engine::AActor>(Actor);
        Effect->ActivateSystem(true);

        UE_LOG(LogTemp, Log, "CrowdTrailFx: effect ready ({}).", TemplatePath);

        return Effect;
    }

    void FCrowdTrailEffects::Clear(Engine::UWorld& World) {
        if (Engine::UParticleSystemComponent* Effect{GetEffect(mActor.Get())}) {
            Effect->ResetParticles();
            World.DestroyActor(mActor);
        }

        Forget();
    }

    void FCrowdTrailEffects::Forget() {
        if (Engine::UParticleSystemComponent* Effect{GetEffect(mActor.Get())}) {
            Effect->ResetParticles();
        }

        mActor = {};
        mTimer = 0.0f;
        mColumnTimer = 0.0f;
        mFailed = false;
    }

}
