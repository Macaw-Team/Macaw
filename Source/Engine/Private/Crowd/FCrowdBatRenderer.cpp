/**
 * @file FCrowdBatRenderer.cpp
 * @brief 군중 데이터를 BAT 인스턴스로 바꿔 렌더 장면에 넘깁니다.
 * @ingroup Engine
 */

#include "Crowd/FCrowdBatRenderer.h"
#include "Core/Log/Log.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FTransform.h"
#include "Core/Math/FVector.h"
#include "Crowd/FCrowdAgents.h"
#include "Engine/Bat/UBatRenderSubsystem.h"
#include "Engine/Crowd/FCrowdSettings.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Engine {

    /** @brief 이 파일에서만 쓰는 값입니다. */
    namespace {

        /**
         * @brief 캐릭터 종류 하나가 쓰는 메시와 BAT 경로입니다. 종류 번호는 이 표의 순서입니다.
         * @note 체형별 BAT 창이 생기면 이 표를 데이터로 옮깁니다.
         */
        struct FVariantSource {
            const char* mMesh;
            const char* mBat;
        };

        constexpr FVariantSource Variants[]{
            {"Characters/SK_AdultMale_Regular_Pants/SK_AdultMale_Regular_Pants.masset", "Characters/BAT/BAT_SK_AdultMale_Regular_Pants.masset"},
        };

        constexpr Uint32 VariantTableSize{static_cast<Uint32>(std::size(Variants))};
        constexpr float DegreesToRadians{3.14159265358979f / 180.0f};
    }

    void FCrowdBatRenderer::Sync(Engine::UWorld& World, const Engine::FCrowdAgents& Agents, const Engine::FCrowdSettings& Settings, float DeltaTime) {
        auto* Subsystem{World.GetSubsystem<Engine::UBatRenderSubsystem>()};

        if (Subsystem == nullptr) {
            return;
        }

        mTime += DeltaTime;

        const Uint32 VariantCount{std::clamp(Settings.mVariantCount, 1u, VariantTableSize)};

        if (mVariants.size() < VariantCount) {
            mVariants.resize(VariantCount);
        }

        // 종류별 배치는 처음 쓸 때 한 번 만듭니다. 실패한 종류는 다시 시도하지 않고 건너뜁니다.
        for (Uint32 Variant{}; Variant < VariantCount; ++Variant) {
            FVariantBatch& Batch{mVariants[Variant]};

            if (Batch.mBatch != InvalidIndex || Batch.mFailed) {
                continue;
            }

            Core::FString Error{};
            Batch.mBatch = Subsystem->AcquireBatch(Variants[Variant].mMesh, Variants[Variant].mBat, Error);

            if (Batch.mBatch == InvalidIndex) {
                Batch.mFailed = true;
                UE_LOG(LogTemp, Warning, "CrowdBat: variant {} unavailable: {}", Variant, Error);

                continue;
            }

            Batch.mWalk = Subsystem->FindClip(Batch.mBatch, "Walk");
            Batch.mIdle = Subsystem->FindClip(Batch.mBatch, "Idle");
        }

        Core::TArray<Core::TArray<Engine::FBatInstance>> Instances(VariantCount);

        for (auto& List : Instances) {
            List.reserve(Agents.Num() / VariantCount + 1);
        }

        const FVector UpAxis{0.0f, 0.0f, 1.0f};
        const float YawOffset{Settings.mBatYawOffsetDegrees * DegreesToRadians};
        // 애니메이션 시간은 설정의 걷기 속도 기준으로 흐르므로 클립이 한 걸음 걷는 속도로 환산합니다.
        const float ClipScale{Settings.mWalkSpeed / std::max(Settings.mBatWalkNativeSpeed, 0.01f)};

        for (Uint32 Index{}; Index < Agents.Num(); ++Index) {
            // 표식이 붙은 사람(VIP)은 그 액터가 자기 모델로 그립니다.
            if (Agents.mTag[Index] != 0) {
                continue;
            }

            const Uint32 Variant{std::min<Uint32>(Agents.mVariant[Index], VariantCount - 1)};
            const FVariantBatch& Batch{mVariants[Variant]};

            if (Batch.mBatch == InvalidIndex) {
                continue;
            }

            // 막혀서 멈춘 사람은 서 있는 동작을, 나머지는 걷는 동작을 씁니다.
            // 점프와 낙하 클립은 아직 없어 걷는 동작으로 대신합니다.
            const bool Standing{Agents.mState[Index] == Engine::ECrowdAgentState::Blocked && Batch.mIdle >= 0};
            const Int32 Clip{Standing ? Batch.mIdle : Batch.mWalk};

            if (Clip < 0) {
                continue;
            }

            // 서 있는 동안은 애니메이션 시간이 멈추므로 흐르는 시간에 사람별 시작 시점을 더해 박자를 흩뜨립니다.
            const float Seconds{Standing ? static_cast<float>(mTime) + Agents.mAnimTime[Index] : Agents.mAnimTime[Index] * ClipScale};
            const FVector Location{Agents.mPosX[Index], Agents.mPosY[Index], Agents.mPosZ[Index]};
            const FMatrix World4{FTransform{Location, FQuat{UpAxis, Agents.mYaw[Index] + YawOffset}, FVector{1.0f, 1.0f, 1.0f}}.ToMatrix()};
            Engine::FBatInstance Instance{};

            if (Subsystem->MakeInstance(Batch.mBatch, World4, Clip, Seconds, Instance)) {
                Instances[Variant].push_back(Instance);
            }
        }

        Uint32 Total{};

        for (Uint32 Variant{}; Variant < VariantCount; ++Variant) {
            if (mVariants[Variant].mBatch != InvalidIndex) {
                Total += static_cast<Uint32>(Instances[Variant].size());
                Subsystem->SetInstances(mVariants[Variant].mBatch, std::move(Instances[Variant]));
            }
        }

        mLastCount = Total;
    }

    void FCrowdBatRenderer::Clear(Engine::UWorld& World) {
        if (mLastCount != 0) {
            if (auto* Subsystem{World.GetSubsystem<Engine::UBatRenderSubsystem>()}) {
                for (const FVariantBatch& Batch : mVariants) {
                    if (Batch.mBatch != InvalidIndex) {
                        Subsystem->SetInstances(Batch.mBatch, {});
                    }
                }
            }
        }

        mLastCount = 0;
    }

    void FCrowdBatRenderer::Forget() {
        mVariants.clear();
        mLastCount = 0;
        mTime = 0.0;
    }

    Uint32 FCrowdBatRenderer::Num() const {
        return mLastCount;
    }

}
