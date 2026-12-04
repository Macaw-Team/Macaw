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

    bool FCrowdSimulation::Start(Engine::UWorld& World, const FVector& SpawnLocation, float SpawnRadius, Uint32 Count, Engine::ECrowdHeading Heading, Core::FString& Message) {
        Stop(World);

        auto Ground{std::make_unique<Engine::FCrowdEscapeGround>(SpawnLocation, SpawnRadius)};
        mEscapeGround = Ground.get();
        mGround = std::move(Ground);
        mPendingSpawn = std::min(Count, mSettings.mMaxAgents);
        mSpawnHeading = Heading;
        mAgents.Reserve(mPendingSpawn);

        Message = "crowd: waiting for the escape grid, then spawning " + std::to_string(mPendingSpawn);
        return true;
    }

    bool FCrowdSimulation::UsesEscapeGrid() const {
        return mEscapeGround != nullptr;
    }

    bool FCrowdSimulation::NeedsEscapeGoals(const Engine::AEscapeGrid* Grid) const {
        return mEscapeGround != nullptr && mEscapeGround->NeedsPrepare(Grid);
    }

    void FCrowdSimulation::BindEscapeGrid(const Engine::AEscapeGrid* Grid, const Core::TArray<Engine::FCrowdGoalBox>& Goals, Core::FString& Message) {
        Message.clear();

        if (mEscapeGround == nullptr || !mEscapeGround->Bind(Grid, Goals)) {
            return;
        }

        // 처음 준비된 프레임입니다. 이제야 칸이 있으니 생성 칸을 고릅니다.
        mSpawnCells = mEscapeGround->GetSpawnCells();

        if (mSpawnCells.empty()) {
            Message = "crowd: no walkable grid cell at the spawner. Move the spawner onto a floor inside the escape grid.";
            mPendingSpawn = 0;
            return;
        }

        Message = "crowd: escape grid ready (" + std::to_string(mEscapeGround->GetWalkableCount()) + " walkable cells, " + std::to_string(mEscapeGround->GetExitCount()) + " goal cells), spawning " + std::to_string(mPendingSpawn) + " on " + std::to_string(mSpawnCells.size()) + " cells";
    }

    void FCrowdSimulation::Stop(Engine::UWorld& World) {
        mBoxes.Clear(World);
        mBat.Clear(World);
        Reset();
    }

    void FCrowdSimulation::Reset() {
        mBoxes.Forget();
        mBat.Forget();
        mAgents.Clear();
        mGround.reset();
        mEscapeGround = nullptr;
        mSpawnCells.clear();
        mChangedCells.clear();
        mPendingSpawn = 0;
        mStats = {};
        mTotalMilliseconds = 0.0;
        mProcessorMilliseconds.assign(mProcessors.size(), 0.0);
    }

    void FCrowdSimulation::Tick(Engine::UWorld& World, float DeltaTime) {
        // 격자 액터가 아직 칸을 만들지 않았거나 사라졌으면 기다립니다.
        if (!IsRunning() || (mEscapeGround != nullptr && !mEscapeGround->IsReady())) {
            return;
        }

        // 프레임이 크게 튀면(중단점, 로딩) 사람이 벽을 뚫지 않게 시간을 자릅니다.
        const float StepTime{std::min(DeltaTime, 1.0f / 20.0f)};

        Engine::FCrowdContext Context{mAgents, *mGround, mSettings, mNeighbors, mStats, mRandom, mSpawnCells, mPendingSpawn, mSpawnHeading, StepTime, mChangedCells};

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
        // 렌더 방식은 설정에서 고릅니다. 쓰지 않는 쪽은 올려 둔 것을 내려 두 방식이 겹치지 않게 합니다.
        const Engine::ECrowdRenderMode Mode{mSettings.mRenderMode};

        if (Mode != Engine::ECrowdRenderMode::Bat) {
            mBoxes.Sync(World, mAgents, mSettings.mMaxDebugBoxes);
        } else if (mBoxes.Num() != 0) {
            mBoxes.Clear(World);
        }

        if (Mode != Engine::ECrowdRenderMode::Boxes) {
            mBat.Sync(World, mAgents, mSettings, DeltaTime);
        } else {
            mBat.Clear(World);
        }
    }

    bool FCrowdSimulation::IsRunning() const {
        return mGround != nullptr;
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

    void FCrowdSimulation::NotifyCellChanged(const Engine::FCrowdCell& Cell) {
        if (!IsRunning()) {
            return;
        }

        // 한 프레임에 같은 칸이 여러 번 바뀌어도(전체 지우기 뒤 다시 놓기 등) 한 번만 다시 읽으면 됩니다.
        for (const Engine::FCrowdCell& Pending : mChangedCells) {
            if (Pending.mX == Cell.mX && Pending.mY == Cell.mY && Pending.mZ == Cell.mZ) {
                return;
            }
        }

        mChangedCells.push_back(Cell);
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

        Core::FString Text{"crowd: " + std::to_string(mAgents.Num()) + " agents (" + std::to_string(mPendingSpawn) + " pending), arrived " + std::to_string(mStats.mArrived) + ", fell " + std::to_string(mStats.mFell) + ", boxes " + std::to_string(mBoxes.Num()) + ", bat " + std::to_string(mBat.Num()) + ", update " + Buffer + " ["};

        for (std::size_t Index{}; Index < mProcessors.size(); ++Index) {
            std::snprintf(Buffer, sizeof(Buffer), "%s%s %.3f", Index == 0 ? "" : ", ", mProcessors[Index]->GetName(), mProcessorMilliseconds[Index]);
            Text += Buffer;
        }

        return Text + "]";
    }

}
