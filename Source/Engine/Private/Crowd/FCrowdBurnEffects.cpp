/**
 * @file FCrowdBurnEffects.cpp
 * @brief 용암에 빠진 자리에 불꽃·불씨·연기 파티클(P_LavaBurn)을 뿌리는 그리기 연결을 구현합니다.
 * @ingroup Engine
 */

#include "Crowd/FCrowdBurnEffects.h"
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
        constexpr const char* EffectName{"CrowdBurnFx"};

        // 모양(수명·속도·크기·색)은 파티클 에셋에서, 양과 간격과 에셋 경로는 스포너 Settings의 "Crowd Lava"에서 고칩니다.
        // 에셋을 만드는 도구: 프로젝트 파일 crowd-lava-burn/tools/gen_lavaburn.py

        // 에셋의 에미터 순서. 같은 컴포넌트의 에미터는 배열 순서대로 그려지므로 연기를 먼저 그려 불꽃 뒤에 깔리게 합니다.
        constexpr Index_t SmokeEmitter{0};
        constexpr Index_t FlameEmitter{1};
        constexpr Index_t EmberEmitter{2};
        constexpr Index_t RisingEmitter{3};

        // 간격이 0이면 매 프레임 여러 번 돌지 않게 막는 최소 간격(초)
        constexpr float MinInterval{0.01f};

        // 첫 불 자리 뒤 진단 로그를 남기는 시각(초)
        constexpr double HealthCheckDelay{0.5};

        /** @brief 칸 번호 두 개를 해시 키 하나로 묶습니다. */
        Uint64 CellKey(float X, float Y, float CellSize) {
            const auto CellX{static_cast<Uint32>(static_cast<Int32>(std::floor(X / CellSize)))};
            const auto CellY{static_cast<Uint32>(static_cast<Int32>(std::floor(Y / CellSize)))};

            return (static_cast<Uint64>(CellX) << 32) | CellY;
        }

        Engine::UParticleSystemComponent* GetEffect(Engine::AActor* Actor) {
            auto* Particles{CoreUObject::Cast<Engine::AParticleSystemActor>(Actor)};

            return Particles != nullptr ? Particles->GetParticleSystemComponent() : nullptr;
        }
    }

    FCrowdBurnEffects::FCrowdBurnEffects() = default;

    FCrowdBurnEffects::~FCrowdBurnEffects() {
        Forget();
    }

    void FCrowdBurnEffects::Sync(Engine::UWorld& World, const Core::TArray<FVector>& BurnStarts, const Engine::FCrowdSettings& Settings, float DeltaTime) {
        mTime += DeltaTime;

        if (Settings.mBurnEffectMaxActive == 0 || (BurnStarts.empty() && mFires.empty())) {
            return;
        }

        Engine::UParticleSystemComponent* Effect{EnsureEffect(World, Settings.mBurnEffectTemplate)};

        if (Effect == nullptr) {
            return;
        }

        const float CellSize{std::max(Settings.mBurnEffectCellSize, 0.1f)};
        const double Cooldown{std::max(Settings.mBurnEffectCooldown, 0.0f)};
        const float BurnSeconds{std::max(Settings.mBurnDuration, 0.3f)};
        const float FlameInterval{std::max(Settings.mBurnFlameInterval, MinInterval)};
        const float SmokeInterval{std::max(Settings.mBurnSmokeInterval, MinInterval)};
        const float SparkInterval{std::max(Settings.mBurnSparkInterval, MinInterval)};
        const float RisingInterval{std::max(Settings.mBurnRisingInterval, MinInterval)};

        for (const FVector& Start : BurnStarts) {
            // 같은 칸에서 쿨다운 안에 또 빠지면 이미 타는 불 자리가 그 자리를 덮으므로 건너뜁니다.
            const Uint64 Key{CellKey(Start.x, Start.y, CellSize)};
            auto Found{mCellLastFire.find(Key)};

            if (Found != mCellLastFire.end() && mTime - Found->second < Cooldown) {
                continue;
            }

            mCellLastFire[Key] = mTime;

            // 불 자리가 상한이면 가장 먼저 붙은(남은 시간이 가장 짧은) 자리를 끝냅니다.
            if (mFires.size() >= Settings.mBurnEffectMaxActive) {
                auto Oldest{std::min_element(mFires.begin(), mFires.end(), [](const FFire& A, const FFire& B) {
                    return A.mRemaining < B.mRemaining;
                })};
                mFires.erase(Oldest);
            }

            FFire Fire{};
            Fire.mLocation = FVector{Start.x, Start.y, Start.z + Settings.mBurnEffectLift};
            Fire.mRemaining = BurnSeconds;
            Fire.mFlameTimer = FlameInterval;
            Fire.mSmokeTimer = SmokeInterval;
            Fire.mEmberTimer = SparkInterval;
            Fire.mRisingTimer = RisingInterval;
            mFires.push_back(Fire);

            Emit(*Effect, SmokeEmitter, Settings.mBurnSmokeBurst, Fire.mLocation);
            Emit(*Effect, FlameEmitter, Settings.mBurnFlameBurst, Fire.mLocation);
            Emit(*Effect, EmberEmitter, Settings.mBurnSparkBurst, Fire.mLocation);
            Emit(*Effect, RisingEmitter, Settings.mBurnRisingBurst, Fire.mLocation);

            if (mFirstFireTime < 0.0) {
                mFirstFireTime = mTime;
            }
        }

        // 타는 동안 불꽃·연기·불씨를 조금씩 이어서 뿌립니다. 몸이 다 타면(mBurnDuration) 멈춥니다.
        for (FFire& Fire : mFires) {
            Fire.mRemaining -= DeltaTime;
            Fire.mFlameTimer -= DeltaTime;
            Fire.mSmokeTimer -= DeltaTime;
            Fire.mEmberTimer -= DeltaTime;
            Fire.mRisingTimer -= DeltaTime;

            if (Fire.mFlameTimer <= 0.0f) {
                Fire.mFlameTimer += FlameInterval;
                Emit(*Effect, FlameEmitter, Settings.mBurnFlamePuff, Fire.mLocation);
            }

            if (Fire.mSmokeTimer <= 0.0f) {
                Fire.mSmokeTimer += SmokeInterval;
                Emit(*Effect, SmokeEmitter, Settings.mBurnSmokePuff, Fire.mLocation);
            }

            if (Fire.mEmberTimer <= 0.0f) {
                Fire.mEmberTimer += SparkInterval;
                Emit(*Effect, EmberEmitter, Settings.mBurnSparkPuff, Fire.mLocation);
            }

            if (Fire.mRisingTimer <= 0.0f) {
                Fire.mRisingTimer += RisingInterval;
                Emit(*Effect, RisingEmitter, Settings.mBurnRisingPuff, Fire.mLocation);
            }
        }

        std::erase_if(mFires, [](const FFire& Fire) {
            return Fire.mRemaining <= 0.0f;
        });

        // 쿨다운이 지난 칸 기록은 지워 표가 계속 커지지 않게 합니다.
        if (mCellLastFire.size() > 512) {
            std::erase_if(mCellLastFire, [this, Cooldown](const auto& Entry) {
                return mTime - Entry.second >= Cooldown;
            });
        }

        if (!mHealthLogged && mFirstFireTime >= 0.0 && mTime - mFirstFireTime >= HealthCheckDelay) {
            LogHealth(*Effect);
        }
    }

    Engine::UParticleSystemComponent* FCrowdBurnEffects::EnsureEffect(Engine::UWorld& World, const Core::FString& TemplatePath) {
        if (Engine::UParticleSystemComponent* Existing{GetEffect(mActor.Get())}) {
            return Existing;
        }

        if (mFailed) {
            return nullptr;
        }

        if (TemplatePath.empty()) {
            mFailed = true;
            UE_LOG(LogTemp, Log, "CrowdBurnFx: Crowd Lava > BurnEffectTemplate is empty, so no burn particles.");

            return nullptr;
        }

        auto* Actor{CoreUObject::Cast<Engine::AParticleSystemActor>(World.SpawnActor(Engine::AParticleSystemActor::StaticClass()))};
        Engine::UParticleSystemComponent* Effect{Actor != nullptr ? Actor->GetParticleSystemComponent() : nullptr};

        if (Effect == nullptr) {
            mFailed = true;
            UE_LOG(LogTemp, Warning, "CrowdBurnFx: cannot spawn a particle system actor.");

            return nullptr;
        }

        Actor->SetName(EffectName);

        // 파티클은 월드 좌표로 넣으므로 액터 위치는 상관없습니다.
        Effect->SetTemplatePath(TemplatePath);

        if (Effect->GetTemplate() == nullptr || Effect->GetEmitterInstances().size() <= RisingEmitter) {
            mFailed = true;
            UE_LOG(LogTemp, Warning, "CrowdBurnFx: {} is missing or has fewer than 4 emitters (smoke, flames, sparks, rising embers).", TemplatePath);
            World.DestroyActor(CoreUObject::MakeObjectRef<Engine::AActor>(Actor));

            return nullptr;
        }

        mActor = CoreUObject::MakeObjectRef<Engine::AActor>(Actor);

        Effect->ActivateSystem(true);

        UE_LOG(LogTemp, Log, "CrowdBurnFx: effect ready ({}, {} emitters, begun play {}).", TemplatePath, Effect->GetEmitterInstances().size(), Effect->HasBegunPlay() ? "yes" : "no");

        return Effect;
    }

    void FCrowdBurnEffects::Emit(Engine::UParticleSystemComponent& Effect, Index_t Emitter, Uint32 Count, const FVector& Location) const {
        const auto& Instances{Effect.GetEmitterInstances()};

        if (Emitter < Instances.size() && Instances[Emitter] != nullptr) {
            Instances[Emitter]->ForceSpawn(static_cast<Int32>(std::min<Uint32>(Count, 65535u)), Location, FVector{0.0f, 0.0f, 0.0f});
        }
    }

    void FCrowdBurnEffects::LogHealth(Engine::UParticleSystemComponent& Effect) {
        mHealthLogged = true;

        // 파티클 수가 0이면 만들기가 실패한 것이고, 0이 아닌데 화면에 없으면 그리기 쪽 문제입니다.
        UE_LOG(LogTemp, Log, "CrowdBurnFx: 0.5 s after the first fire: {} fires burning, {} particles alive, begun play {}, registered {}.",
               mFires.size(), Effect.GetActiveParticleCount(), Effect.HasBegunPlay() ? "yes" : "no", Effect.IsRegistered() ? "yes" : "no");
    }

    void FCrowdBurnEffects::Clear(Engine::UWorld& World) {
        if (Engine::UParticleSystemComponent* Effect{GetEffect(mActor.Get())}) {
            Effect->ResetParticles();
            World.DestroyActor(mActor);
        }

        Forget();
    }

    void FCrowdBurnEffects::Forget() {
        if (Engine::UParticleSystemComponent* Effect{GetEffect(mActor.Get())}) {
            Effect->ResetParticles();
        }

        mActor = {};
        mFires.clear();
        mCellLastFire.clear();
        mTime = 0.0;
        mFirstFireTime = -1.0;
        mHealthLogged = false;
        mFailed = false;
    }

}
