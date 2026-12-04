/**
 * @file FCrowdSimulation.cpp
 * @brief 군중 데이터, 칸 쪽 질문 창구, 8개 처리 단계, 그리기 연결을 소유하고 한 프레임을 돌립니다.
 * @ingroup Engine
 */

#include "Crowd/FCrowdSimulation.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>

namespace Engine {

    FCrowdSimulation::FCrowdSimulation() {
        // UE Mass의 처리 단계 순서를 흉내 냅니다. 순서가 곧 의존 관계입니다.
        mProcessors.push_back(std::make_unique<Engine::FCrowdSpawnProcessor>());
        mProcessors.push_back(std::make_unique<Engine::FCrowdGridProcessor>());
        mProcessors.push_back(std::make_unique<Engine::FCrowdStateProcessor>());
        mProcessors.push_back(std::make_unique<Engine::FCrowdSteeringProcessor>());
        mProcessors.push_back(std::make_unique<Engine::FCrowdAvoidanceProcessor>());
        mProcessors.push_back(std::make_unique<Engine::FCrowdApplyForceProcessor>());
        mProcessors.push_back(std::make_unique<Engine::FCrowdApplyMovementProcessor>());
        mProcessors.push_back(std::make_unique<Engine::FCrowdDespawnProcessor>());
        mProcessorMilliseconds.assign(mProcessors.size(), 0.0);
    }

    FCrowdSimulation::~FCrowdSimulation() = default;

    bool FCrowdSimulation::Start(Engine::UWorld& World, const std::filesystem::path& GridPath, Uint32 Count, Engine::ECrowdHeading Heading, Core::FString& Message) {
        auto Ground{std::make_unique<Engine::FCrowdGridGround>()};

        if (!Ground->Load(GridPath, Message)) {
            return false;
        }

        Core::TArray<Engine::FCrowdCell> SpawnCells{Ground->GetSpawnCells()};

        if (SpawnCells.empty()) {
            Message = "grid has no spawn (S) cells.";
            return false;
        }

        Stop(World);

        mGround = std::move(Ground);
        mSpawnCells = std::move(SpawnCells);
        mPendingSpawn = std::min(Count, mSettings.mMaxAgents);
        mSpawnHeading = Heading;
        mAgents.Reserve(mPendingSpawn);

        Message = "crowd: spawning " + std::to_string(mPendingSpawn) + " on " + std::to_string(mSpawnCells.size()) + " start cells (" + std::to_string(mGround->GetCellCount()) + " cells, cell size " + std::to_string(mGround->GetCellSize()).substr(0, 4) + " m)";
        return true;
    }

    void FCrowdSimulation::Stop(Engine::UWorld& World) {
        mBoxes.Clear(World);
        Reset();
    }

    void FCrowdSimulation::Reset() {
        mBoxes.Forget();
        mAgents.Clear();
        mGround.reset();
        mSpawnCells.clear();
        mPendingSpawn = 0;
        mStats = {};
        mTotalMilliseconds = 0.0;
        mProcessorMilliseconds.assign(mProcessors.size(), 0.0);
    }

    void FCrowdSimulation::Tick(Engine::UWorld& World, float DeltaTime) {
        if (!IsRunning()) {
            return;
        }

        // 프레임이 크게 튀면(중단점, 로딩) 사람이 벽을 뚫지 않게 시간을 자릅니다.
        const float StepTime{std::min(DeltaTime, 1.0f / 20.0f)};

        Engine::FCrowdContext Context{mAgents, *mGround, mSettings, mNeighbors, mStats, mRandom, mSpawnCells, mPendingSpawn, mSpawnHeading, StepTime};

        using FClock = std::chrono::steady_clock;
        const auto FrameStart{FClock::now()};

        for (std::size_t Index{}; Index < mProcessors.size(); ++Index) {
            const auto StepStart{FClock::now()};
            mProcessors[Index]->Execute(Context);
            const double Milliseconds{std::chrono::duration<double, std::milli>(FClock::now() - StepStart).count()};

            // 숫자가 덜 흔들리게 지수 이동 평균으로 보여 줍니다.
            mProcessorMilliseconds[Index] = mProcessorMilliseconds[Index] * 0.9 + Milliseconds * 0.1;
        }

        const double TotalMilliseconds{std::chrono::duration<double, std::milli>(FClock::now() - FrameStart).count()};
        mTotalMilliseconds = mTotalMilliseconds * 0.9 + TotalMilliseconds * 0.1;

        // 그리기 연결은 처리 단계와 따로 잽니다. 박스 액터 비용이 군중 계산 시간에 섞이지 않게 합니다.
        mBoxes.Sync(World, mAgents, mSettings.mMaxDebugBoxes);
    }

    bool FCrowdSimulation::IsRunning() const {
        return mGround != nullptr;
    }

    bool FCrowdSimulation::SetCommand(Int32 X, Int32 Y, Engine::ECrowdCommand Command) {
        return mGround != nullptr && mGround->SetCommand(X, Y, Command);
    }

    bool FCrowdSimulation::SetBridgeOpen(Int32 X, Int32 Y, bool Open) {
        return mGround != nullptr && mGround->SetBridgeOpen(X, Y, Open);
    }

    Uint32 FCrowdSimulation::CountAgentsInCell(Int32 X, Int32 Y) const {
        Uint32 Count{};

        for (Uint32 Index{}; Index < mAgents.Num(); ++Index) {
            if (mAgents.mCellX[Index] == X && mAgents.mCellY[Index] == Y && mAgents.mState[Index] != Engine::ECrowdAgentState::Fall) {
                ++Count;
            }
        }

        return Count;
    }

    Uint32 FCrowdSimulation::GetAgentCount() const {
        return mAgents.Num();
    }

    const Engine::FCrowdStats& FCrowdSimulation::GetStats() const {
        return mStats;
    }

    Engine::FCrowdSettings& FCrowdSimulation::GetSettings() {
        return mSettings;
    }

    Core::FString FCrowdSimulation::DescribeStatus() const {
        if (!IsRunning()) {
            return "crowd: not running.";
        }

        char Buffer[96]{};
        std::snprintf(Buffer, sizeof(Buffer), "%.3f ms", mTotalMilliseconds);

        Core::FString Text{"crowd: " + std::to_string(mAgents.Num()) + " agents (" + std::to_string(mPendingSpawn) + " pending), arrived " + std::to_string(mStats.mArrived) + ", fell " + std::to_string(mStats.mFell) + ", boxes " + std::to_string(mBoxes.Num()) + ", update " + Buffer + " ["};

        for (std::size_t Index{}; Index < mProcessors.size(); ++Index) {
            std::snprintf(Buffer, sizeof(Buffer), "%s%s %.3f", Index == 0 ? "" : ", ", mProcessors[Index]->GetName(), mProcessorMilliseconds[Index]);
            Text += Buffer;
        }

        return Text + "]";
    }

}
