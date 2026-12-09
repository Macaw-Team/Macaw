/**
 * @file UCrowdSubsystem.cpp
 * @brief 월드마다 군중 하나를 소유하고 매 프레임 돌리는 월드 서브시스템을 구현합니다.
 * @ingroup Engine
 */

#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Core/Log/Log.h"
#include "Core/Math/FBox.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Crowd/FCrowdSimulation.h"
#include "Engine/ACharacter.h"
#include "Engine/APlayerController.h"
#include "Engine/Component/UBoxComponent.h"
#include "Engine/GameLogic/AEscapeGoalVolume.h"
#include "Engine/GameLogic/AEscapeGrid.h"
#include "Engine/ULevel.h"
#include "Engine/EWorldPlayState.h"
#include "Engine/EWorldType.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>

namespace Engine {

    /** @brief 이 파일에서만 쓰는 보조 함수입니다. */
    namespace {

        /** @brief 월드의 골 볼륨 범위를 모읍니다. 격자 표를 구울 때 한 번만 부릅니다. */
        Core::TArray<Engine::FCrowdGoalBox> CollectGoals(const Engine::UWorld& World) {
            Core::TArray<Engine::FCrowdGoalBox> Goals{};

            for (const Engine::ULevel* Level : World.GetActiveLevels()) {
                if (Level == nullptr) {
                    continue;
                }

                for (const auto& Actor : Level->GetActors()) {
                    const Engine::AEscapeGoalVolume* Goal{CoreUObject::Cast<Engine::AEscapeGoalVolume>(Actor.get())};

                    if (Goal == nullptr || Goal->IsPendingDestroy() || !Goal->IsGoalEnabled() || Goal->GetTriggerBox() == nullptr) {
                        continue;
                    }

                    const FBox Bounds{Goal->GetTriggerBox()->GetWorldBounds()};
                    Goals.push_back({Bounds.mMinimum.x, Bounds.mMinimum.y, Bounds.mMinimum.z, Bounds.mMaximum.x, Bounds.mMaximum.y, Bounds.mMaximum.z});
                }
            }

            return Goals;
        }
    }

    namespace {

        /**
         * @brief 군중이 피하고 밀려날 플레이어 캡슐을 모읍니다. 매 프레임 부릅니다.
         * @details 군중은 물리를 쓰지 않으므로 캡슐을 수평 원(중심, 반경)과 발 높이, 수평 속도로만 넘깁니다.
         */
        Core::TArray<Engine::FCrowdObstacle> CollectObstacles(const Engine::UWorld& World) {
            Core::TArray<Engine::FCrowdObstacle> Obstacles{};
            const Engine::APlayerController* Controller{World.GetFirstPlayerController()};
            const Engine::ACharacter* Character{Controller != nullptr ? Controller->GetCharacter() : nullptr};

            if (Character == nullptr || Character->IsPendingDestroy()) {
                return Obstacles;
            }

            const Engine::UCapsuleComponent* Capsule{Character->GetCapsuleComponent()};

            if (Capsule == nullptr) {
                return Obstacles;
            }

            const FVector Location{Character->GetActorLocation()};
            const Engine::UCharacterMovementComponent* Movement{Character->GetCharacterMovement()};
            const FVector Velocity{Movement != nullptr ? Movement->GetVelocity() : FVector{}};

            Engine::FCrowdObstacle Obstacle{};
            Obstacle.mX = Location.x;
            Obstacle.mY = Location.y;
            Obstacle.mFootZ = Location.z - Capsule->GetScaledCapsuleHalfHeight().GetBase();
            Obstacle.mVelX = Velocity.x;
            Obstacle.mVelY = Velocity.y;
            Obstacle.mRadius = Capsule->GetScaledCapsuleRadius().GetBase();
            Obstacles.push_back(Obstacle);

            return Obstacles;
        }
    }

    UCrowdSubsystem::UCrowdSubsystem()
        : mSimulation{std::make_unique<Engine::FCrowdSimulation>()} {
    }

    UCrowdSubsystem::~UCrowdSubsystem() = default;

    void UCrowdSubsystem::Deinitialize() {
        // 월드가 정리되는 중이라 큐브 액터는 월드가 지웁니다. 여기서는 목록만 비웁니다.
        BindCellInfoChanged(nullptr);
        mSimulation->Reset();
        Engine::UWorldSubsystem::Deinitialize();
    }

    void UCrowdSubsystem::Tick(float DeltaTime) {
        Engine::UWorld* World{GetWorld()};

        if (World == nullptr) {
            return;
        }

        // 배속 따라잡기(SetCatchUp): 월드 배속 상한을 넘는 몫만큼 군중 시간을 더 흘립니다.
        DeltaTime *= mCatchUpScale;

        // 천국 같은 연출 맵: 격자·플레이어 없이 로고·구만 돌립니다.
        if (mSimulation->IsShowcase() && !mSimulation->IsRunning()) {
            mSimulation->Tick(*World, DeltaTime);
            return;
        }

        if (!mSimulation->IsRunning()) {
            return;
        }

        // 격자는 한 번 찾아 mBoundGrid에 들고 있습니다. mBoundGrid는 격자가 지워지면 비는 참조라 지워진 액터를 붙잡지 않습니다.
        // 비었거나 지워지는 중일 때만 월드의 액터를 훑어 다시 찾습니다(AEscapeCharacter::ResolveGrid와 같은 방식).
        Engine::AEscapeGrid* Grid{mBoundGrid.Get()};

        if (Grid == nullptr || Grid->IsPendingDestroy()) {
            Grid = Engine::AEscapeGrid::Find(World);
        }

        BindCellInfoChanged(Grid);
        const Core::TArray<Engine::FCrowdGoalBox> Goals{mSimulation->NeedsEscapeGoals(Grid) ? CollectGoals(*World) : Core::TArray<Engine::FCrowdGoalBox>{}};
        Core::FString Message{};
        mSimulation->BindEscapeGrid(Grid, Goals, Message);

        if (!Message.empty()) {
            UE_LOG(LogTemp, Log, "CrowdSpawner: {}", Message);
        }

        // 플레이어를 군중이 피하고 밀려나는 움직이는 장애물로 넘깁니다.
        mSimulation->SetObstacles(CollectObstacles(*World));
        mSimulation->Tick(*World, DeltaTime);

        if (!mSimulation->GetStats().mFallDeaths.empty()) {
            ++mFallEventSerial;
        }

        if (!mSimulation->GetStats().mBurnStarts.empty()) {
            ++mBurnEventSerial;
        }
    }

    bool UCrowdSubsystem::AddSpawn(const FVector& SpawnLocation, float SpawnRadius, Uint32 Count, Engine::ECrowdHeading Heading, Core::FString& Message, Uint32 Tag, Uint32 HoldGroup) {
        Engine::UWorld* World{GetWorld()};

        if (World == nullptr) {
            Message = "crowd: world is unavailable.";
            return false;
        }

        // 박스 액터를 만들므로 편집 월드에서는 거부합니다. 장면 파일에 저장될 수 있습니다.
        // 액터의 BeginPlay는 월드가 Starting일 때 불리므로 Starting도 받습니다. 사람과 박스는 격자가 준비된 뒤 Tick부터 만듭니다.
        const bool Playable{World->GetWorldType() == Engine::EWorldType::Game || World->GetWorldType() == Engine::EWorldType::PIE};
        const bool Running{World->GetPlayState() == Engine::EWorldPlayState::Starting || World->GetPlayState() == Engine::EWorldPlayState::Playing};

        if (!Playable || !Running) {
            Message = "crowd needs a playing world (press Play in the editor, or run the standalone game).";
            return false;
        }

        return mSimulation->AddSpawn(SpawnLocation, SpawnRadius, Count, Heading, Message, Tag, HoldGroup);
    }

    Uint32 UCrowdSubsystem::AllocateHoldGroup() {
        if (mNextHoldGroup == 0) {
            mNextHoldGroup = 1;
        }

        return mNextHoldGroup++;
    }

    Uint32 UCrowdSubsystem::ReleaseHoldGroup(Uint32 HoldGroup) {
        return mSimulation != nullptr ? mSimulation->ReleaseHoldGroup(HoldGroup) : 0;
    }

    Uint32 UCrowdSubsystem::HoldAllAgents(Uint32 HoldGroup) {
        return mSimulation != nullptr ? mSimulation->HoldAllAgents(HoldGroup) : 0;
    }

    Uint32 UCrowdSubsystem::CountHeldAgentsInCell(Uint32 HoldGroup, Int32 CellX, Int32 CellY, Int32 CellZ) const {
        return mSimulation != nullptr ? mSimulation->CountHeldAgentsInCell(HoldGroup, CellX, CellY, CellZ) : 0;
    }

    Uint32 UCrowdSubsystem::AllocateAgentTag() {
        // 0은 일반 사람이므로 건너뜁니다.
        if (mNextAgentTag == 0) {
            mNextAgentTag = 1;
        }

        return mNextAgentTag++;
    }

    bool UCrowdSubsystem::FindTaggedAgent(Uint32 Tag, Engine::FCrowdAgentSnapshot& OutAgent) const {
        return mSimulation->FindTaggedAgent(Tag, OutAgent);
    }

    bool UCrowdSubsystem::IsTagPending(Uint32 Tag) const {
        return mSimulation->IsTagPending(Tag);
    }

    void UCrowdSubsystem::Stop() {
        BindCellInfoChanged(nullptr);

        if (Engine::UWorld* World{GetWorld()}) {
            mSimulation->Stop(*World);
        } else {
            mSimulation->Reset();
        }
    }

    bool UCrowdSubsystem::IsRunning() const {
        return mSimulation->IsRunning();
    }

    Uint32 UCrowdSubsystem::CountAgentsInCell(Int32 CellX, Int32 CellY, Int32 CellZ) const {
        return mSimulation->CountAgentsInCell(CellX, CellY, CellZ);
    }

    bool UCrowdSubsystem::FindHeadingInCell(Int32 CellX, Int32 CellY, Int32 CellZ, Engine::ECrowdHeading& OutHeading) const {
        return mSimulation->FindHeadingInCell(CellX, CellY, CellZ, OutHeading);
    }

    Uint32 UCrowdSubsystem::GetAgentCount() const {
        return mSimulation->GetAgentCount();
    }

    Uint32 UCrowdSubsystem::GetArrivedCount() const {
        return mSimulation->GetStats().mArrived;
    }

    Uint32 UCrowdSubsystem::GetFellCount() const {
        return mSimulation->GetStats().mFell;
    }

    const Core::TArray<FVector>& UCrowdSubsystem::GetRecentFallLocations() const {
        return mSimulation->GetStats().mFallDeaths;
    }

    Uint32 UCrowdSubsystem::GetFallEventSerial() const {
        return mFallEventSerial;
    }

    Engine::ECrowdTagOutcome UCrowdSubsystem::FindTagOutcome(Uint32 Tag) const {
        if (Tag == 0) {
            return Engine::ECrowdTagOutcome::None;
        }

        for (const Engine::FCrowdStats::FTagOutcome& Entry : mSimulation->GetStats().mTagOutcomes) {
            if (Entry.mTag == Tag) {
                return Entry.mOutcome;
            }
        }

        return Engine::ECrowdTagOutcome::None;
    }

    Uint32 UCrowdSubsystem::GetBurnedCount() const {
        return mSimulation->GetStats().mBurned;
    }

    const Core::TArray<FVector>& UCrowdSubsystem::GetRecentBurnLocations() const {
        return mSimulation->GetStats().mBurnStarts;
    }

    Uint32 UCrowdSubsystem::GetBurnEventSerial() const {
        return mBurnEventSerial;
    }

    float UCrowdSubsystem::MeasureWalkingLoudness(const FVector& Location, float Radius) const {
        return mSimulation->MeasureWalkingLoudness(Location, Radius);
    }

    void UCrowdSubsystem::SetKillHeight(float Height) {
        mSimulation->SetKillHeight(Height);
    }

    void UCrowdSubsystem::BindCellInfoChanged(Engine::AEscapeGrid* Grid) {
        if (mBoundGrid.Get() == Grid) {
            return;
        }

        // 구독하던 격자가 아직 있으면 풉니다. 이미 지워졌으면 델리게이트도 함께 사라졌으므로 핸들만 잊습니다.
        if (Engine::AEscapeGrid* Old{mBoundGrid.Get()}) {
            Old->GetOnCellInfoChanged().Remove(mCellInfoChangedHandle);
        }

        mBoundGrid = Grid;
        mCellInfoChangedHandle = {};

        if (Grid != nullptr) {
            mCellInfoChangedHandle = Grid->GetOnCellInfoChanged().AddDynamic(this, &Engine::UCrowdSubsystem::HandleCellInfoChanged);
        }
    }

    void UCrowdSubsystem::HandleCellInfoChanged(Engine::AEscapeGrid* Grid, const Engine::FEscapeCellIndex& Cell, const Engine::FEscapeGridCell& Data) {
        if (Grid == nullptr || !mSimulation->IsRunning()) {
            return;
        }

        // 군중 칸 번호는 격자 칸 번호와 같습니다(FCrowdEscapeGround::MakeCell). 사람을 찾을 범위로 칸 중심과 크기를 함께 넘깁니다.
        const FVector Center{Grid->GetCellCenter(Cell)};
        Engine::FCrowdCell Changed{};
        Changed.mX = Cell.mX;
        Changed.mY = Cell.mY;
        Changed.mZ = Cell.mZ;
        Changed.mCenterX = Center.x;
        Changed.mCenterY = Center.y;
        Changed.mCenterZ = Center.z;
        Changed.mHalfSize = Grid->GetCellSize() * 0.5f;
        Changed.mExists = Data.mWalkable;

        mSimulation->NotifyCellChanged(Changed);
    }

    Engine::FCrowdSettings& UCrowdSubsystem::GetSettings() {
        return mSimulation->GetSettings();
    }

    const Engine::FCrowdSettings& UCrowdSubsystem::GetSettings() const {
        return mSimulation->GetSettings();
    }

    bool UCrowdSubsystem::GetOrbitFocus(FVector& OutCenter, float& OutWidth, float& OutHeight, bool& OutLogo) const {
        return (mSimulation->IsRunning() || mSimulation->IsShowcase()) && mSimulation->GetOrbitFocus(OutCenter, OutWidth, OutHeight, OutLogo);
    }

    Core::FString UCrowdSubsystem::DescribeStatus() const {
        return mSimulation->DescribeStatus();
    }

    bool UCrowdSubsystem::StartShowcase(const FVector& Anchor) {
        const Engine::UWorld* World{GetWorld()};

        if (World == nullptr || (World->GetWorldType() != Engine::EWorldType::Game && World->GetWorldType() != Engine::EWorldType::PIE)) {
            return false;
        }

        mSimulation->StartShowcase(Anchor);
        return true;
    }

    void UCrowdSubsystem::QueueShowcaseFlyers(Uint32 Count, const FVector& From, float Radius, float Duration) {
        mSimulation->QueueShowcaseFlyers(Count, From, Radius, Duration);
    }

    Uint32 UCrowdSubsystem::GetPendingShowcaseFlyers() const {
        return mSimulation->GetPendingShowcaseFlyers();
    }

    Uint32 UCrowdSubsystem::GetOrbitCount() const {
        return mSimulation->GetOrbitCount();
    }

    Uint32 UCrowdSubsystem::GetOrbitSeatedCount() const {
        return mSimulation->GetOrbitSeatedCount();
    }

    Uint32 UCrowdSubsystem::GetAscendTotal() const {
        return mSimulation->GetAscendTotal();
    }

    Uint32 UCrowdSubsystem::GetPendingSpawnCount() const {
        return mSimulation->GetPendingSpawnCount();
    }

    Uint32 UCrowdSubsystem::GetFreeCrowdCount() const {
        return mSimulation->GetFreeCrowdCount();
    }

    void UCrowdSubsystem::SetSubstepLimit(Uint32 Limit) {
        mSubstepLimit = std::max(Limit, 1u);
        mSimulation->SetSubstepLimit(std::max(mSubstepLimit, mCatchUpSubsteps));
    }

    void UCrowdSubsystem::SetCatchUp(float Scale, Uint32 Substeps) {
        mCatchUpScale = std::isfinite(Scale) ? std::max(Scale, 1.0f) : 1.0f;
        mCatchUpSubsteps = std::max(Substeps, 1u);
        mSimulation->SetSubstepLimit(std::max(mSubstepLimit, mCatchUpSubsteps));
    }

    void UCrowdSubsystem::AddLightColumn(const FVector& Base, float Height, float Radius) {
        mSimulation->AddLightColumn(Base, Height, Radius);
    }

}
