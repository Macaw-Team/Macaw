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
#include "Engine/EngineStats.h"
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

        /** @brief 사람마다 기억하는 클립 종류입니다. FCrowdAgents::mClipKind에는 이 번호가 들어갑니다. */
        enum class EClipKind : Uint8 {
            Idle,
            Walk,
            Run,
            JumpStart,
            JumpLoop,
            JumpEnd,
            Fall,
            LandEnd
        };

        constexpr Uint8 NoKind{255};

        constexpr Uint32 VariantTableSize{static_cast<Uint32>(std::size(Variants))};
        constexpr float DegreesToRadians{3.14159265358979f / 180.0f};
    }

    void FCrowdBatRenderer::Sync(Engine::UWorld& World, Engine::FCrowdAgents& Agents, const Engine::FCrowdSettings& Settings, float DeltaTime) {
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
            Batch.mFallEnd = Subsystem->FindClip(Batch.mBatch, "Fall_End");

            if (Batch.mFallEnd < 0) {
                Batch.mFallEnd = Batch.mJumpEnd;
            }

            Batch.mFallEndDuration = Subsystem->GetClipDuration(Batch.mBatch, Batch.mFallEnd);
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
        const float BlendTime{std::max(Settings.mBatBlendTime, 0.0f)};
        const float SmoothTime{std::max(Settings.mBatSpeedSmoothing, 0.0f)};
        const float SmoothBlend{SmoothTime > 0.0001f ? 1.0f - std::exp(-DeltaTime / SmoothTime) : 1.0f};

        Uint32 Blending{};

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
            // 병목에서는 속도가 프레임마다 요동치므로 속도 비율을 시간으로 부드럽게 한 값으로 클립을 고릅니다(시간 상수 mBatSpeedSmoothing).
            // 그래도 문턱을 넘나드는 순간만 전환되고, 한 프레임짜리 요동에는 반응하지 않습니다.
            const float Instant{Speed / std::max(Agents.mWalkSpeed[Index], 0.01f)};
            Agents.mSmoothSpeed[Index] += (Instant - Agents.mSmoothSpeed[Index]) * SmoothBlend;
            const float Ratio{Agents.mSmoothSpeed[Index]};
            // 클립 종류를 먼저 고르고, 종류마다 (클립 번호, 클립 시간)을 계산합니다. 전환 중에는 이전 종류도 같은 방식으로 계속 재생합니다.
            const float Elapsed{Agents.mJumpTime[Index]};
            const float Vz{Agents.mVelZ[Index]};
            const float AirHeight{Agents.mPosZ[Index] - Agents.mJumpLandZ[Index]};
            const float ToLand{(Vz + std::sqrt(std::max(Vz * Vz + 2.0f * Gravity * AirHeight, 0.0f))) / Gravity};

            const auto Evaluate{[&](EClipKind Kind, Int32& Clip, float& Seconds) {
                switch (Kind) {
                case EClipKind::Idle:
                    // 서 있는 동안은 애니메이션 시간이 멈추므로 흐르는 시간에 사람별 시작 시점을 더해 박자를 흩뜨립니다.
                    Clip = Batch.mIdle;
                    Seconds = static_cast<float>(mTime) + Agents.mAnimTime[Index];
                    break;
                case EClipKind::Run:
                    Clip = Batch.mRun;
                    Seconds = Agents.mAnimTime[Index] * RunScale;
                    break;
                case EClipKind::JumpStart:
                    Clip = Batch.mJumpStart;
                    Seconds = std::min(Elapsed, Batch.mJumpStartDuration - OneFrame);
                    break;
                case EClipKind::JumpLoop:
                    Clip = Batch.mJumpLoop;
                    Seconds = Elapsed - (Batch.mJumpStart >= 0 ? Batch.mJumpStartDuration : 0.0f);
                    break;
                case EClipKind::JumpEnd:
                    // 끝 클립은 땅에 닿는 순간에 끝나도록 착지까지 남은 시간으로 위치를 맞춥니다.
                    Clip = Batch.mJumpEnd;

                    if (State == Engine::ECrowdAgentState::Jump) {
                        // 공중: 착지 mJumpEndLeadTime 전에 시작해 발이 닿는 순간 클립의 접촉 프레임이 되도록 맞춥니다.
                        Seconds = std::max(Settings.mJumpEndLeadTime - ToLand, 0.0f);
                    } else {
                        // 착지 후: 접촉 프레임 이후 나머지를 mLandTime이 줄어드는 만큼 재생합니다.
                        const float Tail{std::max(Settings.mJumpEndTailDuration, 0.01f)};
                        Seconds = Settings.mJumpEndLeadTime + std::clamp(1.0f - Agents.mLandTime[Index] / Tail, 0.0f, 1.0f) * Tail;
                    }

                    Seconds = std::min(Seconds, Batch.mJumpEndDuration - OneFrame);
                    break;
                case EClipKind::Fall:
                    // 낙하는 반복 클립이라 흐르는 시간에 사람별 시작 시점을 더해 박자를 흩뜨립니다.
                    Clip = Batch.mFall;
                    Seconds = static_cast<float>(mTime) + Agents.mAnimTime[Index];
                    break;
                case EClipKind::LandEnd: {
                    // 낙하 착지: 착지 후 멈춰 있는 시간(mLandPauseDuration) 동안 클립이 한 번 재생되도록 길이를 맞춥니다.
                    const float Pause{std::max(Settings.mLandPauseDuration, 0.01f)};
                    const float Progress{std::clamp(1.0f - Agents.mLandTime[Index] / Pause, 0.0f, 1.0f)};
                    Clip = Batch.mFallEnd;
                    Seconds = std::min(Progress * Batch.mFallEndDuration, Batch.mFallEndDuration - OneFrame);
                    break;
                }
                default:
                    Clip = Batch.mWalk;
                    Seconds = Agents.mAnimTime[Index] * ClipScale;
                    break;
                }
            }};

            EClipKind Kind{EClipKind::Walk};

            if (State == Engine::ECrowdAgentState::Jump && Batch.mJumpLoop >= 0) {
                // 점프: 시작 → 반복 → (착지 직전) 끝.
                if (Batch.mJumpEnd >= 0 && ToLand < Settings.mJumpEndLeadTime) {
                    Kind = EClipKind::JumpEnd;
                } else if (Batch.mJumpStart >= 0 && Elapsed < Batch.mJumpStartDuration) {
                    Kind = EClipKind::JumpStart;
                } else {
                    Kind = EClipKind::JumpLoop;
                }
            } else if (State == Engine::ECrowdAgentState::Fall && Batch.mFall >= 0) {
                Kind = EClipKind::Fall;
            } else if (State == Engine::ECrowdAgentState::Walk && Agents.mLandTime[Index] > 0.0f && Batch.mJumpEnd >= 0 &&
                       Agents.mClipKind[Index] == static_cast<Uint8>(EClipKind::JumpEnd)) {
                // 점프 착지 직후: JumpEnd의 접촉 이후 구간을 이어서 재생합니다(속도는 mJumpLandSpeedScale배).
                Kind = EClipKind::JumpEnd;
            } else if (State == Engine::ECrowdAgentState::Walk && Agents.mLandTime[Index] > 0.0f && Batch.mFallEnd >= 0 &&
                       (Agents.mClipKind[Index] == static_cast<Uint8>(EClipKind::Fall) || Agents.mClipKind[Index] == static_cast<Uint8>(EClipKind::LandEnd))) {
                // 직전에 Fall을 그렸던 사람만 착지 클립을 씁니다. Jump 착지는 JumpEnd가 이미 땅에 닿는 순간에 끝나므로 여기로 오지 않습니다.
                Kind = EClipKind::LandEnd;
            } else if (Ratio < Settings.mBatIdleSpeedRatio && Batch.mIdle >= 0) {
                // 서 있는 동작은 정말 멈췄을 때만 씁니다. 막힘 상태(Blocked)만으로는 쓰지 않아, 병목에서 멈췄다 걷기를 반복하지 않습니다.
                Kind = EClipKind::Idle;
            } else if (Ratio >= Settings.mBatRunSpeedRatio && Batch.mRun >= 0) {
                Kind = EClipKind::Run;
            }

            // 종류가 바뀌면 이전 종류를 기억하고 mBlendTime 동안 섞습니다. 처음 그리는 사람은 섞지 않습니다.
            const Uint8 KindCode{static_cast<Uint8>(Kind)};

            if (Agents.mClipKind[Index] != KindCode) {
                Agents.mPrevKind[Index] = (Agents.mClipKind[Index] != NoKind && BlendTime > 0.0f) ? Agents.mClipKind[Index] : NoKind;
                Agents.mBlend[Index] = 0.0f;
                Agents.mClipKind[Index] = KindCode;
            } else if (Agents.mPrevKind[Index] != NoKind) {
                Agents.mBlend[Index] += DeltaTime / std::max(BlendTime, 0.0001f);

                if (Agents.mBlend[Index] >= 1.0f) {
                    Agents.mPrevKind[Index] = NoKind;
                }
            }

            Int32 Clip{-1};
            float Seconds{};
            Evaluate(Kind, Clip, Seconds);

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

            if (!Subsystem->MakeInstance(Batch.mBatch, World4, Clip, Seconds, Instance)) {
                continue;
            }

            Instance.mBurn = Burn;

            if (Agents.mPrevKind[Index] != NoKind) {
                Int32 PrevClip{-1};
                float PrevSeconds{};
                Evaluate(static_cast<EClipKind>(Agents.mPrevKind[Index]), PrevClip, PrevSeconds);

                // 부드럽게 넘어가도록 가중치를 smoothstep으로 줄입니다(1 → 0).
                const float T{std::clamp(Agents.mBlend[Index], 0.0f, 1.0f)};
                Subsystem->SetBlendFrom(Batch.mBatch, PrevClip, PrevSeconds, 1.0f - T * T * (3.0f - 2.0f * T), Instance);
            }

            Blending += Instance.mBlend > 0.0f ? 1u : 0u;
            Instances[Variant].push_back(Instance);
        }

        Engine::EngineStats::BatBlending.Set(static_cast<double>(Blending));

        Uint32 Total{};
        Uint32 UsedBatches{};

        for (Uint32 Variant{}; Variant < VariantCount; ++Variant) {
            if (mVariants[Variant].mBatch != InvalidIndex) {
                Total += static_cast<Uint32>(Instances[Variant].size());
                UsedBatches += Instances[Variant].empty() ? 0u : 1u;
                Subsystem->SetInstances(mVariants[Variant].mBatch, std::move(Instances[Variant]));
            }
        }

        mLastCount = Total;
        Engine::EngineStats::BatAgents.Set(static_cast<double>(Total));
        Engine::EngineStats::BatBatches.Set(static_cast<double>(UsedBatches));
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
        Engine::EngineStats::BatAgents.Set(0.0);
        Engine::EngineStats::BatBatches.Set(0.0);
        Engine::EngineStats::BatBlending.Set(0.0);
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
