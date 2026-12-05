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
#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Engine/GameLogic/AEscapeGrid.h"
#include "Engine/GameLogic/AEscapeSwitch.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>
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

        // 스위치를 기다리는 스포너는 스위치가 눌릴 때 만듭니다.
        // 스위치가 이미 눌린 뒤에 이 스포너가 월드에 들어왔으면 바로 만듭니다.
        if (!mWaitSwitchTag.empty()) {
            if (Engine::AEscapeSwitch::IsTagPressed(GetWorld(), mWaitSwitchTag)) {
                HandleSwitchPressed(mWaitSwitchTag);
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

        return SpawnCrowd();
    }

    const Core::FString& ACrowdSpawner::GetWaitSwitchTag() const {
        return mWaitSwitchTag;
    }

    bool ACrowdSpawner::SetWaitSwitchTag(const Core::FString& Tag) {
        mWaitSwitchTag = Tag;

        return true;
    }

    bool ACrowdSpawner::SpawnCrowd() {
        Engine::UWorld* World{GetWorld()};
        Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};

        if (Crowd == nullptr) {
            UE_LOG(LogTemp, Warning, "CrowdSpawner: crowd subsystem is unavailable.");
            return false;
        }

        const Engine::ECrowdHeading Heading{HeadingFromForward(GetActorTransform().mRotation.ForwardVector())};
        const Uint32 Count{static_cast<Uint32>(std::max(mCount, 0))};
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

        if (!Crowd->AddSpawn(GetActorLocation(), mSpawnRadius, Count, Heading, Message)) {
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
