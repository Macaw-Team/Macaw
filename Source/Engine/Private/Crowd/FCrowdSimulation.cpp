/**
 * @file FCrowdSimulation.cpp
 * @brief 군중 데이터, 칸 쪽 질문 창구, 8개 처리 단계, 그리기 연결을 소유하고 한 프레임을 돌립니다.
 * @ingroup Engine
 */

#include "Crowd/FCrowdSimulation.h"
#include "Engine/EngineStats.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>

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

    bool FCrowdSimulation::AddSpawn(const FVector& SpawnLocation, float SpawnRadius, Uint32 Count, Engine::ECrowdHeading Heading, Core::FString& Message, Uint32 Tag) {
        // 군중이 없으면 만듭니다. 생성 위치는 요청마다 따로 들고 있으므로 칸 창구에는 넘기지 않습니다.
        if (mGround == nullptr) {
            mGround = std::make_unique<Engine::FCrowdEscapeGround>(FVector{}, 0.0f);
        }

        FSpawnRequest Request{};
        Request.mLocation = SpawnLocation;
        Request.mRadius = SpawnRadius;
        Request.mPending = std::min(Count, mSettings.mMaxAgents);
        Request.mHeading = Heading;
        Request.mTag = Tag;

        // 격자가 이미 준비됐으면(게임 중 이벤트로 부른 경우) 바로 칸을 고르고, 아니면 BindEscapeGrid()가 처음 준비될 때 고릅니다.
        bool Accepted{true};

        if (mGround->IsReady()) {
            Accepted = ResolveSpawn(Request, Message);
        } else {
            Message = "crowd: waiting for the escape grid, then spawning " + std::to_string(Request.mPending);
        }

        if (Accepted) {
            mSpawnRequests.push_back(std::move(Request));
            mAgents.Reserve(std::min(mAgents.Num() + GetPendingSpawn(), mSettings.mMaxAgents));
        }

        return Accepted;
    }

    bool FCrowdSimulation::ResolveSpawn(FSpawnRequest& Request, Core::FString& Message) const {
        Request.mCells = mGround->GetSpawnCellsAt(Request.mLocation, Request.mRadius);
        Request.mResolved = true;

        const Core::FString At{"(" + std::to_string(Request.mLocation.x) + ", " + std::to_string(Request.mLocation.y) + ", " + std::to_string(Request.mLocation.z) + ")"};

        if (Request.mCells.empty()) {
            Request.mPending = 0;
            Message = "crowd: no walkable grid cell at the spawner " + At + ". Move the spawner onto a floor inside the escape grid.";
            return false;
        }

        Message = "crowd: spawning " + std::to_string(Request.mPending) + " at " + At + " on " + std::to_string(Request.mCells.size()) + " cells";
        return true;
    }

    Uint32 FCrowdSimulation::GetPendingSpawn() const {
        Uint32 Pending{};

        for (const FSpawnRequest& Request : mSpawnRequests) {
            Pending += Request.mPending;
        }

        return Pending;
    }

    bool FCrowdSimulation::NeedsEscapeGoals(const Engine::AEscapeGrid* Grid) const {
        return mGround != nullptr && mGround->NeedsPrepare(Grid);
    }

    void FCrowdSimulation::BindEscapeGrid(const Engine::AEscapeGrid* Grid, const Core::TArray<Engine::FCrowdGoalBox>& Goals, Core::FString& Message) {
        Message.clear();

        if (mGround == nullptr || !mGround->Bind(Grid, Goals)) {
            return;
        }

        // 처음 준비된 프레임입니다. 이제야 칸이 있으니 기다리던 요청마다 생성 칸을 고릅니다.
        Message = "crowd: escape grid ready (" + std::to_string(mGround->GetWalkableCount()) + " walkable cells, " + std::to_string(mGround->GetExitCount()) + " goal cells)";

        for (FSpawnRequest& Request : mSpawnRequests) {
            if (Request.mResolved) {
                continue;
            }

            Core::FString Result{};
            ResolveSpawn(Request, Result);
            Message += "\n" + Result;
        }
    }

    void FCrowdSimulation::SetObstacles(Core::TArray<Engine::FCrowdObstacle> Obstacles) {
        mObstacles = std::move(Obstacles);
    }

    void FCrowdSimulation::SetKillHeight(float Height) {
        mKillHeight = Height;
    }

    void FCrowdSimulation::Stop(Engine::UWorld& World) {
        mBoxes.Clear(World);
        mBat.Clear(World);
        mBurnEffects.Clear(World);
        Reset();
    }

    void FCrowdSimulation::Reset() {
        mBoxes.Forget();
        mBat.Forget();
        mBurnEffects.Forget();
        mOrbit.Clear();
        mAgents.Clear();
        mGround.reset();
        mSpawnRequests.clear();
        mChangedCells.clear();
        mObstacles.clear();
        mStats = {};
        mTotalMilliseconds = 0.0;
        mProcessorMilliseconds.assign(mProcessors.size(), 0.0);
    }

    void FCrowdSimulation::Tick(Engine::UWorld& World, float DeltaTime) {
        // 떨어져 죽은 사람·타기 시작한 위치는 이번 Tick 것만 남깁니다.
        mStats.mFallDeaths.clear();
        mStats.mBurnStarts.clear();
        mStats.mArrivals.clear();

        // 격자 액터가 아직 칸을 만들지 않았거나 사라졌으면 기다립니다.
        if (!IsRunning() || !mGround->IsReady()) {
            return;
        }

        // 프레임이 비정상적으로 튀면(중단점, 로딩) 사람이 벽을 뚫지 않게 시간을 자릅니다.
        // 배속(최대 16배)의 정상 프레임은 넘지 않도록 넉넉하게 둡니다.
        const float StepTime{std::min(DeltaTime, 0.5f)};

        using FClock = std::chrono::steady_clock;
        const auto FrameStart{FClock::now()};

        // 1단계 Spawn은 요청(스포너)마다 따로 돌립니다. 요청마다 생성 칸, 남은 인원, 처음 진행 방향이 다르기 때문입니다.
        // 초당 생성 인원(mSpawnPerSecond)은 요청마다 적용됩니다.
        {
            const auto StepStart{FClock::now()};

            for (FSpawnRequest& Request : mSpawnRequests) {
                if (Request.mPending == 0 || Request.mCells.empty()) {
                    continue;
                }

                Engine::FCrowdContext SpawnContext{mAgents, *mGround, mSettings, mNeighbors, mStats, mRandom, Request.mCells, Request.mPending, Request.mHeading, StepTime, mChangedCells, &Request.mSpawnCarry};
                SpawnContext.mSpawnTag = Request.mTag;
                mProcessors[0]->Execute(SpawnContext);
            }

            // 다 만든 요청은 지웁니다. 아직 칸을 못 고른(격자 준비 전) 요청은 남깁니다.
            mSpawnRequests.erase(std::remove_if(mSpawnRequests.begin(), mSpawnRequests.end(), [](const FSpawnRequest& Request) {
                return Request.mResolved && Request.mPending == 0;
            }), mSpawnRequests.end());

            const double Milliseconds{std::chrono::duration<double, std::milli>(FClock::now() - StepStart).count()};
            mProcessorMilliseconds[0] = mProcessorMilliseconds[0] * 0.9 + Milliseconds * 0.1;
        }

        // 나머지 단계는 생성 정보가 필요 없으므로 빈 값을 넘깁니다.
        const Core::TArray<Engine::FCrowdCell> NoSpawnCells{};
        Uint32 NoPendingSpawn{};
        Engine::FCrowdContext Context{mAgents, *mGround, mSettings, mNeighbors, mStats, mRandom, NoSpawnCells, NoPendingSpawn, Engine::ECrowdHeading::North, StepTime, mChangedCells, nullptr, &mObstacles};
        Context.mKillHeight = mKillHeight;

        for (std::size_t Index{1}; Index < mProcessors.size(); ++Index) {
            const auto StepStart{FClock::now()};
            mProcessors[Index]->Execute(Context);
            const double Milliseconds{std::chrono::duration<double, std::milli>(FClock::now() - StepStart).count()};

            // 숫자가 덜 흔들리게 지수 이동 평균으로 보여 줍니다.
            mProcessorMilliseconds[Index] = mProcessorMilliseconds[Index] * 0.9 + Milliseconds * 0.1;
        }

        // 인간 구: 이번 Tick에 도착한 사람을 구에 넣고 구를 돌립니다. 걷기 군중과 따로라 처리 단계를 거치지 않습니다.
        for (const Engine::FCrowdStats::FArrival& Arrival : mStats.mArrivals) {
            mOrbit.Add(Arrival, mSettings);
        }

        mOrbit.Update(mSettings, StepTime);

        const double TotalMilliseconds{std::chrono::duration<double, std::milli>(FClock::now() - FrameStart).count()};
        mTotalMilliseconds = mTotalMilliseconds * 0.9 + TotalMilliseconds * 0.1;
        Engine::EngineStats::CrowdSimulation.Add(TotalMilliseconds);
        Engine::EngineStats::CrowdAgents.Set(static_cast<double>(mAgents.Num()));

        // 그리기 연결은 처리 단계와 따로 잽니다. 박스 액터 비용이 군중 계산 시간에 섞이지 않게 합니다.
        // 렌더 방식은 설정에서 고릅니다. 쓰지 않는 쪽은 올려 둔 것을 내려 두 방식이 겹치지 않게 합니다.
        const Engine::ECrowdRenderMode Mode{mSettings.mRenderMode};

        if (Mode != Engine::ECrowdRenderMode::Bat) {
            mBoxes.Sync(World, mAgents, mSettings.mMaxDebugBoxes);
        } else if (mBoxes.Num() != 0) {
            mBoxes.Clear(World);
        }

        if (Mode != Engine::ECrowdRenderMode::Boxes) {
            const Core::FScopedStatTimer StatTimer{Engine::EngineStats::BatSync};
            mBat.Sync(World, mAgents, mOrbit, mSettings, DeltaTime);
        } else {
            mBat.Clear(World);
        }

        // 용암에 빠진 자리에 불꽃·불씨·연기를 칸·시간 단위로 묶어 터뜨립니다.
        mBurnEffects.Sync(World, mStats.mBurnStarts, mSettings, DeltaTime);

    }

    bool FCrowdSimulation::GetOrbitFocus(FVector& OutCenter, float& OutWidth, float& OutHeight, bool& OutLogo) const {
        // 구·로고를 켠 맵에서만 답합니다. 다른 맵에서는 클리어 카메라가 원래대로 맵 전체를 봅니다.
        if (!mSettings.mOrbitEnabled || !mSettings.mShowcaseEnabled) {
            return false;
        }

        if (!mOrbit.GetFocus(mSettings, OutCenter.x, OutCenter.y, OutCenter.z, OutWidth, OutHeight)) {
            return false;
        }

        OutLogo = mOrbit.IsLogo(mSettings);
        return true;
    }

    bool FCrowdSimulation::IsRunning() const {
        return mGround != nullptr;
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

    Uint32 FCrowdSimulation::CountAgentsInCell(Int32 X, Int32 Y, Int32 Z) const {
        Uint32 Count{};

        for (Uint32 Index{}; Index < mAgents.Num(); ++Index) {
            if (mAgents.mCellX[Index] == X && mAgents.mCellY[Index] == Y && mAgents.mCellZ[Index] == Z
                && mAgents.mState[Index] != Engine::ECrowdAgentState::Fall && mAgents.mRemove[Index] == Engine::ECrowdRemoveReason::None) {
                ++Count;
            }
        }

        return Count;
    }

    float FCrowdSimulation::MeasureWalkingLoudness(const FVector& Location, float Radius) const {
        if (!(Radius > 0.0f)) {
            return 0.0f;
        }

        const float RadiusSquared{Radius * Radius};
        float Loudness{};

        for (Uint32 Index{}; Index < mAgents.Num(); ++Index) {
            const Engine::ECrowdAgentState State{mAgents.mState[Index]};
            const bool Walking{State == Engine::ECrowdAgentState::Walk || State == Engine::ECrowdAgentState::StairsUp || State == Engine::ECrowdAgentState::StairsDown};

            if (!Walking || mAgents.mRemove[Index] != Engine::ECrowdRemoveReason::None) {
                continue;
            }

            const float DX{mAgents.mPosX[Index] - Location.x};
            const float DY{mAgents.mPosY[Index] - Location.y};
            const float DZ{mAgents.mPosZ[Index] - Location.z};
            const float DistanceSquared{DX * DX + DY * DY + DZ * DZ};

            if (DistanceSquared >= RadiusSquared) {
                continue;
            }

            const float Near{1.0f - std::sqrt(DistanceSquared) / Radius};
            Loudness += Near * Near;
        }

        return Loudness;
    }

    bool FCrowdSimulation::FindHeadingInCell(Int32 X, Int32 Y, Int32 Z, Engine::ECrowdHeading& OutHeading) const {
        for (Uint32 Index{}; Index < mAgents.Num(); ++Index) {
            if (mAgents.mCellX[Index] == X && mAgents.mCellY[Index] == Y && mAgents.mCellZ[Index] == Z
                && mAgents.mState[Index] != Engine::ECrowdAgentState::Fall && mAgents.mRemove[Index] == Engine::ECrowdRemoveReason::None) {
                OutHeading = mAgents.mHeading[Index];
                return true;
            }
        }

        return false;
    }

    bool FCrowdSimulation::FindTaggedAgent(Uint32 Tag, Engine::FCrowdAgentSnapshot& OutAgent) const {
        if (Tag == 0) {
            return false;
        }

        for (Uint32 Index{}; Index < mAgents.Num(); ++Index) {
            if (mAgents.mTag[Index] != Tag || mAgents.mRemove[Index] != Engine::ECrowdRemoveReason::None) {
                continue;
            }

            OutAgent.mX = mAgents.mPosX[Index];
            OutAgent.mY = mAgents.mPosY[Index];
            OutAgent.mZ = mAgents.mPosZ[Index];
            OutAgent.mYaw = mAgents.mYaw[Index];
            OutAgent.mSpeed = std::sqrt(mAgents.mVelX[Index] * mAgents.mVelX[Index] + mAgents.mVelY[Index] * mAgents.mVelY[Index]);
            OutAgent.mState = mAgents.mState[Index];
            return true;
        }

        return false;
    }

    bool FCrowdSimulation::IsTagPending(Uint32 Tag) const {
        if (Tag == 0) {
            return false;
        }

        for (const FSpawnRequest& Request : mSpawnRequests) {
            if (Request.mTag == Tag && Request.mPending > 0) {
                return true;
            }
        }

        return false;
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

        Core::FString Text{"crowd: " + std::to_string(mAgents.Num()) + " agents (" + std::to_string(GetPendingSpawn()) + " pending), arrived " + std::to_string(mStats.mArrived) + ", fell " + std::to_string(mStats.mFell) + ", burned " + std::to_string(mStats.mBurned) + ", orbit " + std::to_string(mOrbit.Num()) + ", boxes " + std::to_string(mBoxes.Num()) + ", bat " + std::to_string(mBat.Num()) + ", update " + Buffer + " ["};


        for (std::size_t Index{}; Index < mProcessors.size(); ++Index) {
            std::snprintf(Buffer, sizeof(Buffer), "%s%s %.3f", Index == 0 ? "" : ", ", mProcessors[Index]->GetName(), mProcessorMilliseconds[Index]);
            Text += Buffer;
        }

        return Text + "]";
    }

}
