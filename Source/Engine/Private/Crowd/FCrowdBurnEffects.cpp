/**
 * @file FCrowdBurnEffects.cpp
 * @brief 용암에 빠진 자리에 불꽃·불씨·연기 이펙트를 터뜨리는 그리기 연결을 구현합니다.
 * @ingroup Engine
 */

#include "Crowd/FCrowdBurnEffects.h"
#include "Core/Log/Log.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FTransform.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/AParticleSystemActor.h"
#include "Engine/Component/UParticleSystemComponent.h"
#include "Engine/Crowd/FCrowdSettings.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace Engine {

    /** @brief 이 파일에서만 쓰는 값입니다. */
    namespace {
        constexpr const char* EffectPath{"Particles/LavaBurn/P_LavaBurn.masset"}; ///< 불꽃·불씨·검은 연기 파티클 시스템
        constexpr const char* EffectPrefix{"CrowdBurnFx_"};
        constexpr double EffectLifetime{3.0}; ///< 이펙트 하나가 끝나는 데 걸리는 넉넉한 시간(초). 이보다 오래된 액터는 다시 씁니다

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

    void FCrowdBurnEffects::Sync(Engine::UWorld& World, const Core::TArray<FVector>& BurnStarts, const Engine::FCrowdSettings& Settings, float DeltaTime) {
        mTime += DeltaTime;

        if (Settings.mBurnEffectMaxActive == 0 || BurnStarts.empty()) {
            return;
        }

        const float CellSize{std::max(Settings.mBurnEffectCellSize, 0.1f)};
        const double Cooldown{std::max(Settings.mBurnEffectCooldown, 0.0f)};

        for (const FVector& Location : BurnStarts) {
            // 같은 칸에서 쿨다운 안에 또 빠지면 이미 터진 이펙트가 그 자리를 덮으므로 건너뜁니다.
            const Uint64 Key{CellKey(Location.x, Location.y, CellSize)};
            auto Found{mCellLastFire.find(Key)};

            if (Found != mCellLastFire.end() && mTime - Found->second < Cooldown) {
                continue;
            }

            mCellLastFire[Key] = mTime;
            Fire(World, Location, Settings.mBurnEffectMaxActive);
        }

        // 쿨다운이 지난 칸 기록은 지워 표가 계속 커지지 않게 합니다.
        if (mCellLastFire.size() > 512) {
            std::erase_if(mCellLastFire, [this, Cooldown](const auto& Entry) {
                return mTime - Entry.second >= Cooldown;
            });
        }
    }

    void FCrowdBurnEffects::Fire(Engine::UWorld& World, const FVector& Location, Uint32 MaxActive) {
        FSlot* Chosen{};

        // 1) 끝난(또는 한 번도 안 쓴) 액터를 찾습니다. 2) 없으면 하나 더 만듭니다. 3) 상한이면 가장 오래된 것을 다시 씁니다.
        for (FSlot& Slot : mSlots) {
            Engine::UParticleSystemComponent* Effect{GetEffect(Slot.mActor.Get())};

            if (Effect == nullptr) {
                continue;
            }

            if (Slot.mStartTime < 0.0 || mTime - Slot.mStartTime > EffectLifetime || Effect->HasCompleted()) {
                Chosen = &Slot;
                break;
            }
        }

        if (Chosen == nullptr && mSlots.size() < MaxActive && !mFailed) {
            auto* Actor{CoreUObject::Cast<Engine::AParticleSystemActor>(World.SpawnActor(Engine::AParticleSystemActor::StaticClass()))};
            Engine::UParticleSystemComponent* Effect{Actor != nullptr ? Actor->GetParticleSystemComponent() : nullptr};

            if (Effect == nullptr) {
                mFailed = true;
                UE_LOG(LogTemp, Warning, "CrowdBurnFx: cannot spawn a particle system actor.");
            } else {
                // 템플릿을 넣는 순간 자동 재생되지 않게 먼저 끕니다. 재생은 아래 ActivateSystem이 합니다.
                Actor->SetName(std::string{EffectPrefix} + std::to_string(++mSerial));
                Effect->SetAutoActivate(false);
                Effect->SetTemplatePath(EffectPath);
                mSlots.push_back({CoreUObject::MakeObjectRef<Engine::AActor>(Actor), -1.0});
                Chosen = &mSlots.back();
            }
        }

        if (Chosen == nullptr) {
            for (FSlot& Slot : mSlots) {
                if (GetEffect(Slot.mActor.Get()) != nullptr && (Chosen == nullptr || Slot.mStartTime < Chosen->mStartTime)) {
                    Chosen = &Slot;
                }
            }
        }

        Engine::AActor* Actor{Chosen != nullptr ? Chosen->mActor.Get() : nullptr};
        Engine::UParticleSystemComponent* Effect{GetEffect(Actor)};

        if (Effect == nullptr) {
            return;
        }

        Actor->SetActorTransform(FTransform{Location, FQuat{FVector{0.0f, 0.0f, 1.0f}, 0.0f}, FVector{1.0f, 1.0f, 1.0f}});
        Effect->ActivateSystem(true);
        Chosen->mStartTime = mTime;
    }

    void FCrowdBurnEffects::Clear(Engine::UWorld& World) {
        for (const FSlot& Slot : mSlots) {
            World.DestroyActor(Slot.mActor);
        }

        Forget();
    }

    void FCrowdBurnEffects::Forget() {
        mSlots.clear();
        mCellLastFire.clear();
        mTime = 0.0;
        mFailed = false;
    }

}
