/**
 * @file UCrowdSubsystem.cpp
 * @brief 월드마다 군중 하나를 소유하고 매 프레임 돌리는 월드 서브시스템을 구현합니다.
 * @ingroup Engine
 */

#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Crowd/FCrowdSimulation.h"
#include "Engine/EWorldPlayState.h"
#include "Engine/EWorldType.h"
#include "Engine/FProject.h"
#include "Engine/UWorld.h"

namespace Engine {

    UCrowdSubsystem::UCrowdSubsystem()
        : mSimulation{std::make_unique<Engine::FCrowdSimulation>()} {
    }

    UCrowdSubsystem::~UCrowdSubsystem() = default;

    void UCrowdSubsystem::Deinitialize() {
        // 월드가 정리되는 중이라 큐브 액터는 월드가 지웁니다. 여기서는 목록만 비웁니다.
        mSimulation->Reset();
        Engine::UWorldSubsystem::Deinitialize();
    }

    void UCrowdSubsystem::Tick(float DeltaTime) {
        Engine::UWorld* World{GetWorld()};

        if (World != nullptr && mSimulation->IsRunning()) {
            mSimulation->Tick(*World, DeltaTime);
        }
    }

    bool UCrowdSubsystem::Start(const Core::FString& GridPath, Uint32 Count, Engine::ECrowdHeading Heading, Core::FString& Message) {
        Engine::UWorld* World{GetWorld()};

        if (World == nullptr) {
            Message = "crowd: world is unavailable.";
            return false;
        }

        // 박스 액터를 만들므로 편집 월드에서는 거부합니다. 장면 파일에 저장될 수 있습니다.
        // 액터의 BeginPlay는 월드가 Starting일 때 불리므로 Starting도 받습니다. 사람과 박스는 첫 Tick부터 만듭니다.
        const bool Playable{World->GetWorldType() == Engine::EWorldType::Game || World->GetWorldType() == Engine::EWorldType::PIE};
        const bool Running{World->GetPlayState() == Engine::EWorldPlayState::Starting || World->GetPlayState() == Engine::EWorldPlayState::Playing};

        if (!Playable || !Running) {
            Message = "crowd needs a playing world (press Play in the editor, or run the standalone game).";
            return false;
        }

        const Engine::FProject* Project{World->GetProject()};

        if (Project == nullptr) {
            Message = "crowd: project is unavailable, cannot resolve " + GridPath + ".";
            return false;
        }

        return mSimulation->Start(*World, Project->GetRootPath() / "Content" / GridPath, Count, Heading, Message);
    }

    void UCrowdSubsystem::Stop() {
        if (Engine::UWorld* World{GetWorld()}) {
            mSimulation->Stop(*World);
        } else {
            mSimulation->Reset();
        }
    }

    bool UCrowdSubsystem::IsRunning() const {
        return mSimulation->IsRunning();
    }

    bool UCrowdSubsystem::SetCommand(Int32 CellX, Int32 CellY, Engine::ECrowdCommand Command) {
        return mSimulation->SetCommand(CellX, CellY, Command);
    }

    bool UCrowdSubsystem::SetBridgeOpen(Int32 CellX, Int32 CellY, bool Open) {
        return mSimulation->SetBridgeOpen(CellX, CellY, Open);
    }

    Uint32 UCrowdSubsystem::CountAgentsInCell(Int32 CellX, Int32 CellY) const {
        return mSimulation->CountAgentsInCell(CellX, CellY);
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

    Engine::FCrowdSettings& UCrowdSubsystem::GetSettings() {
        return mSimulation->GetSettings();
    }

    Core::FString UCrowdSubsystem::DescribeStatus() const {
        return mSimulation->DescribeStatus();
    }

}
