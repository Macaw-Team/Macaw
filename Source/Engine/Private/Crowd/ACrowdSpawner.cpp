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
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>
#include <sstream>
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

        /**
         * @brief "x y 방향; x y 방향" 형식의 시험용 명령을 칸에 놓습니다. 방향은 n, e, s, w(또는 north …), none입니다.
         * @return 놓은 명령 수입니다.
         */
        Uint32 ApplyTestCommands(Engine::UCrowdSubsystem& Crowd, Core::FString Text) {
            std::replace(Text.begin(), Text.end(), ';', ' ');
            std::replace(Text.begin(), Text.end(), ',', ' ');

            std::istringstream Input{Text};
            Int32 CellX{};
            Int32 CellY{};
            Core::FString Direction{};
            Uint32 Applied{};

            while (Input >> CellX >> CellY >> Direction) {
                Engine::ECrowdCommand Command{Engine::ECrowdCommand::None};

                if (Direction == "e" || Direction == "east") {
                    Command = Engine::ECrowdCommand::East;
                } else if (Direction == "n" || Direction == "north") {
                    Command = Engine::ECrowdCommand::North;
                } else if (Direction == "w" || Direction == "west") {
                    Command = Engine::ECrowdCommand::West;
                } else if (Direction == "s" || Direction == "south") {
                    Command = Engine::ECrowdCommand::South;
                } else if (Direction != "none") {
                    UE_LOG(LogTemp, Warning, "CrowdSpawner: unknown test command '{}' at ({}, {}). Use n, e, s, w or none.", Direction, CellX, CellY);
                    continue;
                }

                if (Crowd.SetCommand(CellX, CellY, Command)) {
                    ++Applied;
                } else {
                    UE_LOG(LogTemp, Warning, "CrowdSpawner: no cell at ({}, {}) for a test command.", CellX, CellY);
                }
            }

            return Applied;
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

        Engine::UWorld* World{GetWorld()};
        Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};

        if (Crowd == nullptr) {
            UE_LOG(LogTemp, Warning, "CrowdSpawner: crowd subsystem is unavailable.");
            return;
        }

        const Engine::ECrowdHeading Heading{HeadingFromForward(GetActorTransform().mRotation.ForwardVector())};
        Core::FString Message{};

        if (!Crowd->Start(mGridPath, static_cast<Uint32>(std::max(mCount, 0)), Heading, Message)) {
            UE_LOG(LogTemp, Warning, "CrowdSpawner: {}", Message);
            return;
        }

        const Uint32 Applied{ApplyTestCommands(*Crowd, mTestCommands)};
        UE_LOG(LogTemp, Log, "CrowdSpawner: {} ({} test commands)", Message, Applied);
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

    const Core::FString& ACrowdSpawner::GetGridPath() const {
        return mGridPath;
    }

    bool ACrowdSpawner::SetGridPath(const Core::FString& Path) {
        if (Path.find('\0') != Core::FString::npos) {
            return false;
        }

        mGridPath = Path;
        return true;
    }

    const Core::FString& ACrowdSpawner::GetTestCommands() const {
        return mTestCommands;
    }

    bool ACrowdSpawner::SetTestCommands(const Core::FString& Commands) {
        if (Commands.find('\0') != Core::FString::npos) {
            return false;
        }

        mTestCommands = Commands;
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
