/**
 * @file FCrowdBench.cpp
 * @brief 군중 렌더링 측정용 더미 액터를 격자로 배치하고 제거합니다.
 * @ingroup Engine
 */

#include "Engine/FCrowdBench.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FTransform.h"
#include "Core/Math/FVector.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/AActor.h"
#include "Engine/ASkeletalMeshActor.h"
#include "Engine/AStaticMeshActor.h"
#include "Engine/Component/UCameraComponent.h"
#include "Engine/Component/USkeletalMeshComponent.h"
#include "Engine/Component/UStaticMeshComponent.h"
#include "Engine/EPrimitiveType.h"
#include "Engine/EWorldPlayState.h"
#include "Engine/EWorldType.h"
#include "Engine/Bat/UBatRenderSubsystem.h"
#include "Engine/ULevel.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <string>

namespace Engine {

    /**
     * @brief 이 파일에서 사용하는 내부 보조 기능과 상태를 묶습니다.
     */
    namespace {
        constexpr const char* MeshPath{"Characters/SK_AdultMale_Regular_Pants/SK_AdultMale_Regular_Pants.masset"};
        constexpr const char* SkeletonPath{"Characters/SK_AdultMale_Regular_Pants/SK_AdultMale_Regular_Pants_Skeleton.masset"};
        constexpr const char* WalkPath{"Characters/SK_AdultMale_Regular_Pants/Animations/SK_AdultMale_Regular_Pants_Anim_Walk.masset"};

        /**
         * @brief 삭제 대기 중이 아닌 측정용 액터의 핸들을 모읍니다.
         * @param[in] World 대상 월드입니다.
         * @return 측정용 액터 핸들 목록입니다.
         */
        Core::TArray<CoreUObject::TObjectRef<Engine::AActor>> CollectBenchActors(const Engine::UWorld& World) {
            Core::TArray<CoreUObject::TObjectRef<Engine::AActor>> Handles{};
            const Core::FString Prefix{Engine::FCrowdBench::ActorPrefix};

            for (const Engine::ULevel* Level : World.GetActiveLevels()) {
                if (Level == nullptr) {
                    continue;
                }

                for (const auto& Actor : Level->GetActors()) {
                    if (Actor != nullptr && !Actor->IsPendingDestroy() && Actor->GetName().compare(0, Prefix.size(), Prefix) == 0) {
                        Handles.push_back(CoreUObject::MakeObjectRef(Actor));
                    }
                }
            }

            return Handles;
        }

        /**
         * @brief 활성 카메라 앞쪽 격자 중심의 XY 위치와 격자 축을 계산합니다.
         * @param[in] World 대상 월드입니다.
         * @param[in] Depth 격자의 앞뒤 길이(미터)입니다.
         * @param[out] Center 격자 중심의 XY 위치입니다. Z는 사용하지 않습니다.
         * @param[out] Forward 카메라 앞쪽을 XY 평면에 투영한 단위 벡터입니다.
         * @param[out] Right Forward에 수직인 XY 평면의 단위 벡터입니다.
         */
        void ComputeLayoutFrame(const Engine::UWorld& World, float Depth, FVector& Center, FVector& Forward, FVector& Right) {
            FVector Origin{};
            Forward = FVector{1.0f, 0.0f, 0.0f};

            if (const Engine::UCameraComponent* Camera{World.GetActiveCamera()}; Camera != nullptr && Camera->GetOwner() != nullptr) {
                const FTransform CameraTransform{Camera->GetOwner()->GetActorTransform()};
                const FVector Direction{CameraTransform.mRotation.ForwardVector()};
                const FVector Flat{Direction.x, Direction.y, 0.0f};

                Origin = CameraTransform.mLocation;

                if (Flat.Length() > 0.001f) {
                    Forward = Flat.Normalized();
                }
            }

            Right = FVector{-Forward.y, Forward.x, 0.0f};

            // 카메라에서 4m 떨어진 곳부터 Depth만큼 앞으로 이어지게 놓습니다.
            const float Offset{4.0f + Depth * 0.5f};
            Center = FVector{Origin.x + Forward.x * Offset, Origin.y + Forward.y * Offset, 0.0f};
        }
    }

    /**
     * @brief 기존 측정용 액터를 지우고 새로 격자 배치합니다.
     */
    bool Engine::FCrowdBench::Spawn(Engine::UWorld& World, Uint32 Count, Engine::ECrowdBenchMode Mode, float Spacing, float GroundZ, Core::FString& Message) {
        const bool Playable{World.GetWorldType() == Engine::EWorldType::Game || World.GetWorldType() == Engine::EWorldType::PIE};

        if (!Playable || World.GetPlayState() != Engine::EWorldPlayState::Playing) {
            Message = "crowdbench needs a playing world (start Play in the editor, or run the standalone game).";

            return false;
        }

        if (Count == 0 || Count > MaxCount) {
            Message = "count must be between 1 and " + std::to_string(MaxCount) + ".";

            return false;
        }

        if (!std::isfinite(Spacing) || Spacing < 0.2f || Spacing > 20.0f || !std::isfinite(GroundZ)) {
            Message = "spacing must be between 0.2 and 20, and z must be finite.";

            return false;
        }

        // BAT 인스턴스와 액터를 함께 둘 수 있도록(나란히 비교) 서로를 지우지 않습니다. 전체 정리는 clear가 합니다.
        if (Mode != Engine::ECrowdBenchMode::Bat) {
            for (const auto& Handle : CollectBenchActors(World)) {
                World.DestroyActor(Handle);
            }
        }

        if (Mode == Engine::ECrowdBenchMode::Bat) {
            auto* Subsystem{World.GetSubsystem<Engine::UBatRenderSubsystem>()};

            if (Subsystem == nullptr) {
                Message = "crowdbench: BAT subsystem is unavailable.";

                return false;
            }

            const Uint32 BatColumns{static_cast<Uint32>(std::ceil(std::sqrt(static_cast<float>(Count))))};
            const Uint32 BatRows{(Count + BatColumns - 1) / BatColumns};
            FVector BatCenter{};
            FVector BatForward{};
            FVector BatRight{};
            ComputeLayoutFrame(World, static_cast<float>(BatRows) * Spacing, BatCenter, BatForward, BatRight);

            // 액터와 함께 배치할 때는 겹치지 않도록 한 칸 옆으로 비킵니다.
            if (!CollectBenchActors(World).empty()) {
                BatCenter = FVector{BatCenter.x + BatRight.x * Spacing * 1.5f, BatCenter.y + BatRight.y * Spacing * 1.5f, BatCenter.z};
            }

            Core::TArray<FVector> Locations{};
            Locations.reserve(Count);

            for (Uint32 Index{}; Index < Count; ++Index) {
                const float Column{static_cast<float>(Index % BatColumns) - static_cast<float>(BatColumns - 1) * 0.5f};
                const float Row{static_cast<float>(Index / BatColumns) - static_cast<float>(BatRows - 1) * 0.5f};

                Locations.push_back(FVector{BatCenter.x + BatRight.x * Column * Spacing + BatForward.x * Row * Spacing, BatCenter.y + BatRight.y * Column * Spacing + BatForward.y * Row * Spacing, GroundZ});
            }

            Core::FString Detail{};
            const bool Started{Subsystem->StartBench(Locations, Detail)};

            Message = "crowdbench: " + Detail;

            return Started;
        }

        // 삭제는 안전한 경계에서 처리되므로 같은 이름이 남아 있을 수 있어 묶음마다 번호를 붙입니다.
        static Uint32 BatchSerial{};
        const std::string Batch{std::to_string(++BatchSerial)};

        const Uint32 Columns{static_cast<Uint32>(std::ceil(std::sqrt(static_cast<float>(Count))))};
        const Uint32 Rows{(Count + Columns - 1) / Columns};

        FVector Center{};
        FVector Forward{};
        FVector Right{};
        ComputeLayoutFrame(World, static_cast<float>(Rows) * Spacing, Center, Forward, Right);

        std::mt19937 Random{12345u};
        std::uniform_real_distribution<float> Rate{0.85f, 1.15f};

        Uint32 Created{};
        Uint32 Failed{};

        for (Uint32 Index{}; Index < Count; ++Index) {
            const float Column{static_cast<float>(Index % Columns) - static_cast<float>(Columns - 1) * 0.5f};
            const float Row{static_cast<float>(Index / Columns) - static_cast<float>(Rows - 1) * 0.5f};
            const FVector Location{
                Center.x + Right.x * Column * Spacing + Forward.x * Row * Spacing,
                Center.y + Right.y * Column * Spacing + Forward.y * Row * Spacing,
                GroundZ
            };
            const Core::FString Name{std::string{ActorPrefix} + Batch + "_" + std::to_string(Index)};
            bool Success{false};

            if (Mode == Engine::ECrowdBenchMode::Primitive) {
                if (Engine::AStaticMeshActor* Actor{World.SpawnPrimitive(Engine::EPrimitiveType::Sphere)}) {
                    const auto Handle{CoreUObject::MakeObjectRef<Engine::AActor>(Actor)};
                    FTransform Transform{Actor->GetActorTransform()};
                    Transform.mLocation = FVector{Location.x, Location.y, Location.z + 0.5f};
                    Actor->GetStaticMeshComponent()->SetCollisionEnabled(false);
                    Success = Actor->SetName(Name) && Actor->SetActorTransform(Transform);

                    if (!Success) {
                        World.DestroyActor(Handle);
                    }
                }
            } else if (auto* Actor{CoreUObject::Cast<Engine::ASkeletalMeshActor>(World.SpawnActor(Engine::ASkeletalMeshActor::StaticClass()))}) {
                const auto Handle{CoreUObject::MakeObjectRef<Engine::AActor>(Actor)};
                Engine::USkeletalMeshComponent* Mesh{Actor->GetSkeletalMeshComponent()};
                FTransform Transform{Actor->GetActorTransform()};
                Transform.mLocation = Location;

                // 물리 바디가 비용에 섞이지 않게 메시를 지정하기 전에 충돌을 끕니다.
                Mesh->SetCollisionEnabled(false);
                Success = Actor->SetName(Name) && Actor->SetActorTransform(Transform) && Mesh->SetMeshPath(MeshPath) && Mesh->SetSkeletonPath(SkeletonPath);

                if (Success && Mode == Engine::ECrowdBenchMode::Walk) {
                    Mesh->SetLooping(true);
                    Mesh->SetPlayRate(Rate(Random));
                    Success = Mesh->SetAnimationPath(WalkPath);
                }

                if (!Success) {
                    World.DestroyActor(Handle);
                }
            }

            if (Success) {
                ++Created;
            } else {
                ++Failed;
            }
        }

        const char* ModeName{Mode == Engine::ECrowdBenchMode::Walk ? "walk" : Mode == Engine::ECrowdBenchMode::Still ? "still" : "prim"};
        Message = "crowdbench: spawned " + std::to_string(Created) + " (" + ModeName + ", " + std::to_string(Columns) + "x" + std::to_string(Rows) + " grid, spacing " + std::to_string(Spacing).substr(0, 4) + " m)";

        if (Failed != 0) {
            Message += ", " + std::to_string(Failed) + " failed";
        }

        return Created != 0;
    }

    /**
     * @brief 측정용 액터를 모두 지웁니다.
     */
    Uint32 Engine::FCrowdBench::Clear(Engine::UWorld& World) {
        const auto Handles{CollectBenchActors(World)};
        Uint32 Requested{};

        if (auto* Subsystem{World.GetSubsystem<Engine::UBatRenderSubsystem>()}) {
            Requested += Subsystem->GetBenchCount();
            Subsystem->StopBench();
        }

        for (const auto& Handle : Handles) {
            if (World.DestroyActor(Handle)) {
                ++Requested;
            }
        }

        return Requested;
    }

    /**
     * @brief 월드에 있는 측정용 액터 수를 셉니다.
     */
    Uint32 Engine::FCrowdBench::Count(const Engine::UWorld& World) {
        const auto* Subsystem{World.GetSubsystem<Engine::UBatRenderSubsystem>()};

        return static_cast<Uint32>(CollectBenchActors(World).size()) + (Subsystem != nullptr ? Subsystem->GetBenchCount() : 0u);
    }

    /**
     * @brief 모드 이름 문자열을 해석합니다.
     */
    bool Engine::FCrowdBench::ParseMode(std::string_view Text, Engine::ECrowdBenchMode& Mode) {
        if (Text == "walk") {
            Mode = Engine::ECrowdBenchMode::Walk;
        } else if (Text == "still") {
            Mode = Engine::ECrowdBenchMode::Still;
        } else if (Text == "prim") {
            Mode = Engine::ECrowdBenchMode::Primitive;
        } else if (Text == "bat") {
            Mode = Engine::ECrowdBenchMode::Bat;
        } else {
            return false;
        }

        return true;
    }

}
