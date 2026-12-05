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
            {"Characters/SK_AdultFemale_Regular_Skirt/SK_AdultFemale_Regular_Skirt.masset", "Characters/BAT/BAT_SK_AdultFemale_Regular_Skirt.masset"},
            {"Characters/SK_ChildMale_Regular_Shorts/SK_ChildMale_Regular_Shorts.masset", "Characters/BAT/BAT_SK_ChildMale_Regular_Shorts.masset"},
            {"Characters/SK_ChildFemale_Regular_Skirt/SK_ChildFemale_Regular_Skirt.masset", "Characters/BAT/BAT_SK_ChildFemale_Regular_Skirt.masset"},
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

            Batch.mIdle = Subsystem->FindClip(Batch.mBatch, "Idle");
            Batch.mWalk = Subsystem->FindClip(Batch.mBatch, "Walk");
            Batch.mRun = Subsystem->FindClip(Batch.mBatch, "Run");
            Batch.mJumpStart = Subsystem->FindClip(Batch.mBatch, "Jump_Start");
            Batch.mJumpLoop = Subsystem->FindClip(Batch.mBatch, "Jump_Loop");
            Batch.mJumpEnd = Subsystem->FindClip(Batch.mBatch, "Jump_End");
            Batch.mFall = Subsystem->FindClip(Batch.mBatch, "Fall");
            Batch.mJumpStartDuration = Subsystem->GetClipDuration(Batch.mBatch, Batch.mJumpStart);
            Batch.mJumpEndDuration = Subsystem->GetClipDuration(Batch.mBatch, Batch.mJumpEnd);

        }

        Core::TArray<Core::TArray<Engine::FBatInstance>> Instances(VariantCount);

        for (auto& List : Instances) {
            List.reserve(Agents.Num() / VariantCount + 1);
        }

        const FVector UpAxis{0.0f, 0.0f, 1.0f};
        const float YawOffset{Settings.mBatYawOffsetDegrees * DegreesToRadians};
        // 애니메이션 시간은 설정의 걷기 속도 기준으로 흐르므로 클립이 한 걸음 걷는 속도로 환산합니다.
        const float ClipScale{Settings.mWalkSpeed / std::max(Settings.mBatWalkNativeSpeed, 0.01f)};
        const float RunScale{Settings.mWalkSpeed / std::max(Settings.mBatRunNativeSpeed, 0.01f)};
        const float Gravity{std::max(Settings.mGravity, 0.1f)};
        // 한 번 재생하는 클립은 마지막 키에서 멈추도록 한 프레임(30fps) 모자란 곳까지만 보냅니다.
        constexpr float OneFrame{1.0f / 30.0f};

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

            const Engine::ECrowdAgentState State{Agents.mState[Index]};
            const float Speed{std::sqrt(Agents.mVelX[Index] * Agents.mVelX[Index] + Agents.mVelY[Index] * Agents.mVelY[Index])};
            const float Ratio{Speed / std::max(Agents.mWalkSpeed[Index], 0.01f)};
            Int32 Clip{-1};
            float Seconds{};


            if (State == Engine::ECrowdAgentState::Jump && Batch.mJumpLoop >= 0) {
                // 점프: 시작 → 반복 → (착지 직전) 끝. 끝 클립은 땅에 닿는 순간에 끝나도록 남은 시간으로 위치를 맞춥니다.
                const float Vz{Agents.mVelZ[Index]};
                const float Height{Agents.mPosZ[Index] - Agents.mJumpLandZ[Index]};
                const float ToLand{(Vz + std::sqrt(std::max(Vz * Vz + 2.0f * Gravity * Height, 0.0f))) / Gravity};
                const float Elapsed{Agents.mJumpTime[Index]};

                if (Batch.mJumpEnd >= 0 && ToLand < Batch.mJumpEndDuration) {
                    Clip = Batch.mJumpEnd;
                    Seconds = std::min(Batch.mJumpEndDuration - ToLand, Batch.mJumpEndDuration - OneFrame);
                } else if (Batch.mJumpStart >= 0 && Elapsed < Batch.mJumpStartDuration) {
                    Clip = Batch.mJumpStart;
                    Seconds = std::min(Elapsed, Batch.mJumpStartDuration - OneFrame);
                } else {
                    Clip = Batch.mJumpLoop;
                    Seconds = Elapsed - (Batch.mJumpStart >= 0 ? Batch.mJumpStartDuration : 0.0f);
                }
            } else if (State == Engine::ECrowdAgentState::Fall && Batch.mFall >= 0) {
                // 낙하는 반복 클립이라 흐르는 시간에 사람별 시작 시점을 더해 박자를 흩뜨립니다.
                Clip = Batch.mFall;
                Seconds = static_cast<float>(mTime) + Agents.mAnimTime[Index];
            } else if ((State == Engine::ECrowdAgentState::Blocked || Ratio < Settings.mBatIdleSpeedRatio) && Batch.mIdle >= 0) {
                // 서 있는 동안은 애니메이션 시간이 멈추므로 흐르는 시간에 사람별 시작 시점을 더해 박자를 흩뜨립니다.
                Clip = Batch.mIdle;
                Seconds = static_cast<float>(mTime) + Agents.mAnimTime[Index];
            } else if (Ratio >= Settings.mBatRunSpeedRatio && Batch.mRun >= 0) {
                Clip = Batch.mRun;
                Seconds = Agents.mAnimTime[Index] * RunScale;
            } else {
                Clip = Batch.mWalk;
                Seconds = Agents.mAnimTime[Index] * ClipScale;
            }

            if (Clip < 0) {
                continue;
            }

            // 용암에서 타는 사람은 Fall 동작(낙하 상태)을 그대로 쓰고, 탄 정도(0..1)만큼 색을 물들이며 용암 속으로 가라앉힙니다.
            // 가라앉는 속도는 처음에 느리고 끝에 빨라지게(제곱) 해서 잠깐 허우적거리다 빨려 들어가게 보입니다.
            const float Burn{Agents.mBurnTime[Index] > 0.0f ? std::clamp(Agents.mBurnTime[Index] / std::max(Settings.mBurnDuration, 0.01f), 0.0f, 1.0f) : 0.0f};
            const float Sink{Burn * Burn * std::max(Settings.mBurnSinkDepth, 0.0f)};
            const FVector Location{Agents.mPosX[Index], Agents.mPosY[Index], Agents.mPosZ[Index] - Sink};
            const FMatrix World4{FTransform{Location, FQuat{UpAxis, Agents.mYaw[Index] + YawOffset}, FVector{1.0f, 1.0f, 1.0f}}.ToMatrix()};
            Engine::FBatInstance Instance{};

            if (Subsystem->MakeInstance(Batch.mBatch, World4, Clip, Seconds, Instance)) {
                Instance.mBurn = Burn;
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
