/**
 * @file ACrowdSpawner.cpp
 * @brief 맵에 배치해 두면 플레이를 시작할 때 군중을 만드는 액터를 구현합니다.
 * @ingroup Engine
 */

#include "Engine/Crowd/ACrowdSpawner.h"
#include "Core/Log/Log.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FTransform.h"
#include "Core/Math/FVector.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/Component/UArrowComponent.h"
#include "Engine/Component/UPrimitiveComponent.h"
#include "Engine/Component/UStaticMeshComponent.h"
#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Engine/GameLogic/AEscapeGrid.h"
#include "Engine/GameLogic/AEscapeSwitch.h"
#include "Engine/ULevel.h"
#include "PhysicsRuntime/CollisionTypes.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace Engine {

    /** @brief 이 파일에서만 쓰는 보조 함수입니다. */
    namespace {

        /** @brief 화살표 방향을 동서남북 중 가까운 쪽으로 맞춥니다. */
        Engine::ECrowdHeading HeadingFromForward(const FVector& Forward) {
            if (std::abs(Forward.x) >= std::abs(Forward.y)) {
                return Forward.x >= 0.0f ? Engine::ECrowdHeading::East : Engine::ECrowdHeading::West;
            }

            return Forward.y >= 0.0f ? Engine::ECrowdHeading::North : Engine::ECrowdHeading::South;
        }

        // 풀림 연출 시간표(초): 빛기둥이 하늘에서 내려와 땅에 닿는 시간, 닿은 뒤 사람이 나오기까지, 빛기둥이 사라지는 시간
        constexpr float BeamDropTime{0.35f};
        constexpr float CrowdReleaseDelay{0.3f};
        constexpr float BeamFadeTime{1.6f};
        constexpr float FlashGrowTime{0.2f};
        constexpr float FlashFadeTime{0.7f};
        constexpr float FlashSize{6.0f};

        float EaseOutCubic(float T) {
            const float Inverse{1.0f - std::clamp(T, 0.0f, 1.0f)};
            return 1.0f - Inverse * Inverse * Inverse;
        }
    }

    ACrowdSpawner::ACrowdSpawner() = default;

    ACrowdSpawner::~ACrowdSpawner() = default;

    bool ACrowdSpawner::InitializeDefaultComponents() {
        if (!GetComponents().empty()) {
            return false;
        }

        // 에디터에서만 보이는 화살표입니다. 화살표 방향이 군중의 처음 진행 방향입니다.
        std::unique_ptr<Engine::UArrowComponent> Arrow{CoreUObject::NewObject<Engine::UArrowComponent>()};
        Arrow->SetName("ArrowComponent");
        Arrow->SetArrowLength(3.0f);
        Arrow->SetArrowHeadSize(0.6f);
        Arrow->SetHiddenInGame(true);
        Arrow->SetDrawOnlyIfSelected(false);
        Arrow->SetShapeColor({1.0f, 0.55f, 0.20f, 1.0f});

        return AddComponent(std::move(Arrow));
    }

    void ACrowdSpawner::BeginPlay() {
        Engine::AActor::BeginPlay();

        mReleasedBySwitch = false;
        mHoldGroup = 0;
        mWaitingSpawned = 0;
        mReleasing = false;
        mCrowdReleased = false;
        mReleaseTime = 0.0f;
        mGates.clear();

        // 스위치를 기다리는 스포너는 스위치가 눌릴 때 만듭니다.
        // 스위치가 이미 눌린 뒤에 이 스포너가 월드에 들어왔으면 바로 만듭니다.
        if (!mWaitSwitchTag.empty()) {
            if (Engine::AEscapeSwitch::IsTagPressed(GetWorld(), mWaitSwitchTag)) {
                HandleSwitchPressed(mWaitSwitchTag);
                return;
            }

            // 갇힌 모습: 지금 만들어 제자리에 세워 두고, 스위치가 눌리면 풀어 줍니다.
            if (mShowWaitingCrowd) {
                Engine::UWorld* World{GetWorld()};
                Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};

                // 우리 안에 북적일 만큼(WaitingCount)만 미리 세워 두고, 나머지는 풀릴 때 만듭니다.
                // 0 이하이면 Count 전원을 미리 세워 둡니다.
                const Int32 Total{std::max(mCount, 0)};
                const Uint32 Waiting{static_cast<Uint32>(mWaitingCount > 0 ? std::min(mWaitingCount, Total) : Total)};

                if (Crowd != nullptr && Waiting > 0) {
                    mHoldGroup = Crowd->AllocateHoldGroup();
                    mWaitingSpawned = Waiting;

                    if (!SpawnAmount(Waiting, mHoldGroup)) {
                        mHoldGroup = 0;
                        mWaitingSpawned = 0;
                    }
                }
            }

            return;
        }

        // 이벤트로 만드는 스포너는 여기서 아무것도 하지 않습니다.
        if (mSpawnOnBeginPlay) {
            SpawnCrowd();
        }
    }

    bool ACrowdSpawner::HandleSwitchPressed(const Core::FString& SwitchTag) {
        if (mWaitSwitchTag.empty() || mWaitSwitchTag != SwitchTag || mReleasedBySwitch) {
            return false;
        }

        mReleasedBySwitch = true;
        BeginRelease();

        return true;
    }

    void ACrowdSpawner::Tick(float DeltaTime) {
        Engine::AActor::Tick(DeltaTime);

        if (mReleasing) {
            TickRelease(DeltaTime);
        }
    }

    Engine::UStaticMeshComponent* ACrowdSpawner::CreateFxCube(const char* Name) {
        std::unique_ptr<Engine::UStaticMeshComponent> Mesh{CoreUObject::NewObject<Engine::UStaticMeshComponent>()};
        Mesh->SetName(Name);
        Mesh->SetPrimitiveType(Engine::EPrimitiveType::Cube);
        Mesh->SetCollisionEnabled(false);
        Mesh->SetCastShadow(false);
        Mesh->SetMaterialPath(mBeamMaterialPath);
        Mesh->SetHiddenInGame(true);
        Engine::UStaticMeshComponent* MeshPtr{Mesh.get()};

        return AddComponent(std::move(Mesh)) ? MeshPtr : nullptr;
    }

    void ACrowdSpawner::BeginRelease() {
        mReleasing = true;
        mCrowdReleased = false;
        mReleaseTime = 0.0f;
        mGates.clear();

        // 철창 문: 이름이 CageGate_<태그>_ 로 시작하는 액터
        if (Engine::UWorld* World{GetWorld()}; World != nullptr && !mWaitSwitchTag.empty()) {
            const Core::FString Prefix{"CageGate_" + mWaitSwitchTag + "_"};

            for (const Engine::ULevel* Level : World->GetActiveLevels()) {
                if (Level == nullptr) {
                    continue;
                }

                for (const auto& Actor : Level->GetActors()) {
                    if (Actor != nullptr && !Actor->IsPendingDestroy() && Actor->GetName().rfind(Prefix, 0) == 0) {
                        mGates.push_back(FCageGate{CoreUObject::MakeObjectRef(Actor.get()), Actor->GetActorLocation()});
                    }
                }
            }
        }

        if (mReleaseBeam) {
            if (mBeam == nullptr) {
                mBeam = CreateFxCube("ReleaseBeam");
            }

            if (mFlash == nullptr) {
                mFlash = CreateFxCube("ReleaseFlash");
            }
        }

        // 빛기둥을 끄면 기다리지 않고 바로 내보냅니다.
        if (!mReleaseBeam) {
            ReleaseCrowdNow();
        }

        TickRelease(0.0f);
    }

    void ACrowdSpawner::ReleaseCrowdNow() {
        if (mCrowdReleased) {
            return;
        }

        mCrowdReleased = true;
        Engine::UWorld* World{GetWorld()};
        Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};

        if (mHoldGroup != 0 && Crowd != nullptr) {
            const Uint32 Released{Crowd->ReleaseHoldGroup(mHoldGroup)};
            UE_LOG(LogTemp, Log, "CrowdSpawner: {} released {} waiting people.", GetName(), Released);
            mHoldGroup = 0;

            // 미리 세워 둔 인원 밖의 나머지를 이제 만듭니다(빛기둥 자리에서 쏟아져 나옴).
            const Uint32 Total{static_cast<Uint32>(std::max(mCount, 0))};

            if (Total > mWaitingSpawned) {
                SpawnAmount(Total - mWaitingSpawned, 0);
            }

            mWaitingSpawned = 0;
            return;
        }

        SpawnCrowd();
    }

    void ACrowdSpawner::TickRelease(float DeltaTime) {
        mReleaseTime += DeltaTime;
        const float T{mReleaseTime};
        const FVector Base{GetActorLocation()};
        const float Height{std::max(mBeamHeight, 1.0f)};
        const float Width{std::max(mBeamWidth, 0.05f)};
        // 빛기둥이 땅에 닿는 순간부터 철창 문이 내려가고, 조금 뒤 사람이 나옵니다(빛기둥을 끄면 바로).
        const float Impact{mReleaseBeam ? BeamDropTime : 0.0f};
        bool Busy{false};

        // 철창 문이 있으면 다 내려간 뒤에 내보냅니다(문이 아직 서 있는데 사람이 뚫고 지나가 보이지 않게).
        const float ReleaseDelay{!mGates.empty() ? std::max(mGateSinkDuration, 0.0f) : mReleaseBeam ? CrowdReleaseDelay : 0.0f};

        if (T >= Impact + ReleaseDelay) {
            ReleaseCrowdNow();
        } else {
            Busy = true;
        }

        // 빛기둥: 위 끝은 하늘에 두고 아래 끝이 땅까지 빠르게 내려온 뒤, 가늘어지며 사라짐
        if (mBeam != nullptr) {
            if (T < Impact + BeamFadeTime) {
                const float Drop{EaseOutCubic(T / BeamDropTime)};
                const float Bottom{Height * (1.0f - Drop)};
                const float Length{std::max(Height - Bottom, 0.05f)};
                const float Fade{T > Impact ? 1.0f - (T - Impact) / BeamFadeTime : 1.0f};
                const float Thickness{Width * std::max(Fade, 0.0f) * (T < Impact ? 0.6f : 1.0f + 0.5f * Fade)};
                mBeam->SetTransform(FTransform{Base + FVector{0.0f, 0.0f, Bottom + Length * 0.5f}, FQuat{}, FVector{Thickness, Thickness, Length}});
                mBeam->SetHiddenInGame(Thickness <= 0.01f);
                Busy = true;
            } else {
                mBeam->SetHiddenInGame(true);
            }
        }

        // 땅 섬광: 닿는 순간 넓게 퍼졌다가 줄어듦
        if (mFlash != nullptr) {
            const float Since{T - Impact};

            if (Since >= 0.0f && Since < FlashGrowTime + FlashFadeTime) {
                const float Size{Since < FlashGrowTime ? FlashSize * EaseOutCubic(Since / FlashGrowTime) : FlashSize * (1.0f - (Since - FlashGrowTime) / FlashFadeTime)};
                mFlash->SetTransform(FTransform{Base + FVector{0.0f, 0.0f, 0.06f}, FQuat{}, FVector{Size, Size, 0.06f}});
                mFlash->SetHiddenInGame(Size <= 0.01f);
                Busy = true;
            } else {
                mFlash->SetHiddenInGame(true);
                Busy = Busy || Since < 0.0f;
            }
        }

        // 철창 문: 바닥으로 내려간 뒤 숨기고 충돌을 끔
        const float GateTime{std::max(mGateSinkDuration, 0.01f)};
        const float GateAlpha{std::clamp((T - Impact) / GateTime, 0.0f, 1.0f)};

        for (FCageGate& Gate : mGates) {
            Engine::AActor* Actor{Gate.mActor.Get()};

            if (Actor == nullptr) {
                continue;
            }

            if (GateAlpha >= 1.0f) {
                if (Actor->IsVisible()) {
                    Actor->SetActorLocation(Gate.mStart - FVector{0.0f, 0.0f, mGateSinkDepth});
                    Actor->SetVisible(false);

                    for (const auto& Component : Actor->GetComponents()) {
                        if (Engine::UPrimitiveComponent* Primitive{CoreUObject::Cast<Engine::UPrimitiveComponent>(Component.get())}) {
                            Primitive->SetCollisionEnabled(PhysicsRuntime::ECollisionEnabled::NoCollision);
                        }
                    }
                }

                continue;
            }

            // 처음엔 살짝 흔들리다(풀리는 느낌) 가속하며 내려감
            const float Shake{GateAlpha < 0.15f ? std::sin(T * 90.0f) * 0.03f : 0.0f};
            Actor->SetActorLocation(Gate.mStart + FVector{Shake, 0.0f, -mGateSinkDepth * GateAlpha * GateAlpha});
            Busy = true;
        }

        if (!Busy) {
            mReleasing = false;
        }
    }

    const Core::FString& ACrowdSpawner::GetWaitSwitchTag() const {
        return mWaitSwitchTag;
    }

    bool ACrowdSpawner::SetWaitSwitchTag(const Core::FString& Tag) {
        mWaitSwitchTag = Tag;

        return true;
    }

    bool ACrowdSpawner::SpawnCrowd() {
        return SpawnAmount(static_cast<Uint32>(std::max(mCount, 0)), 0);
    }

    bool ACrowdSpawner::SpawnAmount(Uint32 Count, Uint32 HoldGroup) {
        Engine::UWorld* World{GetWorld()};
        Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};

        if (Crowd == nullptr) {
            UE_LOG(LogTemp, Warning, "CrowdSpawner: crowd subsystem is unavailable.");
            return false;
        }

        const Engine::ECrowdHeading Heading{HeadingFromForward(GetActorTransform().mRotation.ForwardVector())};
        Core::FString Message{};

        if (Engine::AEscapeGrid::Find(World) == nullptr) {
            UE_LOG(LogTemp, Warning, "CrowdSpawner: no AEscapeGrid in this map. Place an escape grid actor to run the crowd.");
            return false;
        }

        // 디테일 패널에서 고친 조정 변수를 넘깁니다. 군중을 처음 만드는 스포너의 값만 씁니다.
        // 이미 돌고 있는 군중의 값을 뒤 스포너가 덮으면 먼저 나온 사람들의 움직임이 갑자기 바뀌기 때문입니다.
        if (!Crowd->IsRunning()) {
            Crowd->GetSettings() = mSettings;
        }

        if (!Crowd->AddSpawn(GetActorLocation(), mSpawnRadius, Count, Heading, Message, 0, HoldGroup)) {
            UE_LOG(LogTemp, Warning, "CrowdSpawner: {}", Message);
            return false;
        }

        UE_LOG(LogTemp, Log, "CrowdSpawner: {}", Message);
        return true;
    }

    Int32 ACrowdSpawner::GetCount() const {
        return mCount;
    }

    bool ACrowdSpawner::SetCount(Int32 Count) {
        if (Count < 0) {
            return false;
        }

        mCount = Count;
        return true;
    }

    float ACrowdSpawner::GetSpawnRadius() const {
        return mSpawnRadius;
    }

    bool ACrowdSpawner::SetSpawnRadius(float Radius) {
        if (!std::isfinite(Radius) || Radius < 0.0f) {
            return false;
        }

        mSpawnRadius = Radius;
        return true;
    }

    Engine::UArrowComponent* ACrowdSpawner::GetArrowComponent() const {
        for (const auto& Component : GetComponents()) {
            if (Engine::UArrowComponent* Arrow{CoreUObject::Cast<Engine::UArrowComponent>(Component.get())}) {
                return Arrow;
            }
        }

        return nullptr;
    }

}
