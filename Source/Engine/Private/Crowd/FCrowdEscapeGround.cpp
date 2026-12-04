/**
 * @file FCrowdEscapeGround.cpp
 * @brief 팀원의 격자 액터(AEscapeGrid)로 군중의 질문에 답합니다.
 * @ingroup Engine
 */

#include "Crowd/FCrowdEscapeGround.h"
#include "Engine/GameLogic/AEscapeGrid.h"

#include <algorithm>
#include <cmath>

namespace Engine {

    /** @brief 이 파일에서만 쓰는 보조 함수입니다. */
    namespace {

        /** @brief 격자 방향을 군중 방향으로 바꿉니다. 두 쪽 모두 동 = +X, 북 = +Y입니다. */
        bool ToCrowdHeading(Engine::EEscapeDirection Direction, Engine::ECrowdHeading& OutHeading) {
            switch (Direction) {
            case Engine::EEscapeDirection::East:
                OutHeading = Engine::ECrowdHeading::East;
                return true;
            case Engine::EEscapeDirection::North:
                OutHeading = Engine::ECrowdHeading::North;
                return true;
            case Engine::EEscapeDirection::West:
                OutHeading = Engine::ECrowdHeading::West;
                return true;
            case Engine::EEscapeDirection::South:
                OutHeading = Engine::ECrowdHeading::South;
                return true;
            default:
                return false;
            }
        }

        /** @brief 이웃 칸 방향과 그쪽 변 비트입니다. */
        struct FSide {
            Engine::EEscapeNeighbor mNeighbor;
            Uint8 mEdge;
        };

        constexpr FSide Sides[]{
            {Engine::EEscapeNeighbor::East, CrowdEdge::East},
            {Engine::EEscapeNeighbor::North, CrowdEdge::North},
            {Engine::EEscapeNeighbor::West, CrowdEdge::West},
            {Engine::EEscapeNeighbor::South, CrowdEdge::South},
        };

        /** @brief 바닥 중심이 골 범위 안에 있는지 봅니다. 높이는 발이 볼륨 바닥에 살짝 못 미쳐도 받습니다. */
        bool IsInsideGoal(const FVector& Floor, const Engine::FCrowdGoalBox& Goal) {
            constexpr float HeightTolerance{0.5f};
            return Floor.x >= Goal.mMinX && Floor.x <= Goal.mMaxX && Floor.y >= Goal.mMinY && Floor.y <= Goal.mMaxY
                && Floor.z >= Goal.mMinZ - HeightTolerance && Floor.z <= Goal.mMaxZ;
        }
    }

    FCrowdEscapeGround::FCrowdEscapeGround(const FVector& SpawnLocation, float SpawnRadius)
        : mSpawnLocation{SpawnLocation}
        , mSpawnRadius{std::max(SpawnRadius, 0.0f)} {
    }

    bool FCrowdEscapeGround::NeedsPrepare(const Engine::AEscapeGrid* Grid) const {
        if (Grid == nullptr || !Grid->HasCells()) {
            return false;
        }

        // 다른 격자이거나, 같은 격자라도 크기가 바뀌었으면(칸을 다시 만든 경우) 다시 굽습니다.
        return !mReady || Grid != mGrid || Grid->GetGridWidth() != mWidth || Grid->GetGridHeight() != mHeight || Grid->GetGridDepth() != mDepth;
    }

    bool FCrowdEscapeGround::Bind(const Engine::AEscapeGrid* Grid, const Core::TArray<Engine::FCrowdGoalBox>& Goals) {
        if (Grid == nullptr || !Grid->HasCells()) {
            mGrid = Grid;
            mReady = false;
            return false;
        }

        if (!NeedsPrepare(Grid)) {
            return false;
        }

        const bool WasReady{mReady};
        mGrid = Grid;
        Prepare(Goals);
        mReady = true;

        return !WasReady;
    }

    bool FCrowdEscapeGround::IsReady() const {
        return mReady && mGrid != nullptr;
    }

    void FCrowdEscapeGround::Prepare(const Core::TArray<Engine::FCrowdGoalBox>& Goals) {
        mWidth = mGrid->GetGridWidth();
        mHeight = mGrid->GetGridHeight();
        mDepth = mGrid->GetGridDepth();

        const std::size_t Count{static_cast<std::size_t>(mWidth) * static_cast<std::size_t>(mHeight) * static_cast<std::size_t>(mDepth)};
        mBlocked.assign(Count, 0u);
        mExit.assign(Count, 0u);
        mWalkableCount = 0;
        mExitCount = 0;

        for (Int32 Z{}; Z < mDepth; ++Z) {
            for (Int32 Y{}; Y < mHeight; ++Y) {
                for (Int32 X{}; X < mWidth; ++X) {
                    const Engine::FEscapeCellIndex Index{X, Y, Z};
                    const Engine::FEscapeGridCell* Data{mGrid->GetCell(Index)};

                    if (Data == nullptr || !Data->mWalkable) {
                        continue;
                    }

                    ++mWalkableCount;

                    std::size_t Slot{};
                    ToIndex(X, Y, Z, Slot);

                    // 칸 중심 바닥에 선 사람이 보는 네 이웃 중 "벽"인 쪽을 막습니다.
                    // 진행 방향은 현재 칸의 종류에만 쓰이고 이웃 판정에는 쓰이지 않아 아무 방향이나 넘깁니다.
                    const FVector Floor{mGrid->GetCellCenter(Index)};
                    Engine::FEscapeNeighborhood Neighborhood{};

                    if (mGrid->QueryNeighborhood(Floor, Engine::ECrowdHeading::East, Neighborhood)) {
                        for (const FSide& Side : Sides) {
                            if (Neighborhood.Get(Side.mNeighbor).mType == Engine::EEscapeTileType::Wall) {
                                mBlocked[Slot] |= Side.mEdge;
                            }
                        }
                    }

                    for (const Engine::FCrowdGoalBox& Goal : Goals) {
                        if (IsInsideGoal(Floor, Goal)) {
                            mExit[Slot] = 1u;
                            ++mExitCount;
                            break;
                        }
                    }
                }
            }
        }
    }

    bool FCrowdEscapeGround::ToIndex(Int32 X, Int32 Y, Int32 Z, std::size_t& OutIndex) const {
        if (X < 0 || Y < 0 || Z < 0 || X >= mWidth || Y >= mHeight || Z >= mDepth) {
            return false;
        }

        OutIndex = (static_cast<std::size_t>(Z) * static_cast<std::size_t>(mHeight) + static_cast<std::size_t>(Y)) * static_cast<std::size_t>(mWidth) + static_cast<std::size_t>(X);
        return OutIndex < mBlocked.size();
    }

    Engine::FCrowdCell FCrowdEscapeGround::MakeCell(const Engine::FEscapeCellIndex& Index, bool Valid) const {
        const FVector Center{mGrid->GetCellCenter(Index)};
        const Engine::FEscapeGridCell* Data{Valid ? mGrid->GetCell(Index) : nullptr};

        Engine::FCrowdCell Cell{};
        Cell.mX = Index.mX;
        Cell.mY = Index.mY;
        Cell.mZ = Index.mZ;
        Cell.mCenterX = Center.x;
        Cell.mCenterY = Center.y;
        Cell.mCenterZ = Center.z;
        Cell.mHalfSize = mGrid->GetCellSize() * 0.5f;
        Cell.mExists = Data != nullptr && Data->mWalkable;

        // 계단 칸이면 올라가는 방향을 함께 실어 보냅니다. 군중은 이것으로 계단 오르기/내려가기 상태를 고릅니다.
        if (Cell.mExists && Data->mStairs) {
            Cell.mStairs = ToCrowdHeading(Data->mRiseDirection, Cell.mRiseHeading);
        }

        return Cell;
    }

    const Engine::FEscapeGridCell* FCrowdEscapeGround::FindWalkable(const Engine::FCrowdCell& Cell) const {
        if (!IsReady()) {
            return nullptr;
        }

        const Engine::FEscapeGridCell* Data{mGrid->GetCell({Cell.mX, Cell.mY, Cell.mZ})};
        return Data != nullptr && Data->mWalkable ? Data : nullptr;
    }

    Engine::FCrowdCell FCrowdEscapeGround::FindCell(float X, float Y, float Z) const {
        if (!IsReady()) {
            return {};
        }

        // 격자가 발 높이로 층을 고르고, 계단 꼭대기처럼 아래 칸 바닥에 선 경우도 맞춰 줍니다.
        Engine::FEscapeCellIndex Index{};
        const bool Valid{LocateCell(X, Y, Z, Index)};

        return MakeCell(Index, Valid);
    }

    bool FCrowdEscapeGround::IsWalkable(float X, float Y, float Z) const {
        return FindCell(X, Y, Z).mExists;
    }

    float FCrowdEscapeGround::GetGroundHeight(float X, float Y, float Z) const {
        if (!IsReady()) {
            return Z;
        }

        Engine::FEscapeCellIndex Index{};
        LocateCell(X, Y, Z, Index);

        const float Height{mGrid->GetFloorHeight(Index, X, Y)};
        const Engine::FEscapeGridCell* Data{mGrid->GetCell(Index)};

        // 계단 칸은 격자가 칸 중심의 경사로 높이를 이어서, 층진 계단 메시에서는 칸 끝 높이가 옆 칸과 어긋납니다(예: 첫 칸 -0.6~2.0m, 둘째 칸 1.6~4.2m).
        // 그 칸의 층 안(층 바닥 ~ 층 바닥 + 층 높이)으로 묶으면 0~2m, 2~4m로 끊김 없이 이어지고, 발이 층 밖으로 나가 떨어지는 일이 없습니다.
        if (Data != nullptr && Data->mWalkable && Data->mStairs) {
            const float LayerBottom{mGrid->GetGridOrigin().z + static_cast<float>(Index.mZ) * mGrid->GetLayerHeight()};
            return std::clamp(Height, LayerBottom, LayerBottom + mGrid->GetLayerHeight());
        }

        return Height;
    }

    bool FCrowdEscapeGround::LocateCell(float X, float Y, float Z, Engine::FEscapeCellIndex& OutIndex) const {
        const bool Valid{mGrid->WorldToCell(FVector{X, Y, Z}, OutIndex)};
        const Engine::FEscapeGridCell* Data{Valid ? mGrid->GetCell(OutIndex) : nullptr};

        if (Data != nullptr && Data->mWalkable) {
            return Valid;
        }

        // 발이 막힌 칸이나 빈 칸(층 바닥보다 살짝 아래)에 잡혔으면 바로 위 칸을 봅니다.
        // 위 칸 바닥이 발보다 반 층 이내로 높을 때만 올려 줍니다. 벽 속으로 밀린 사람을 벽 위로 올리지 않게 합니다.
        const Engine::FEscapeCellIndex Above{OutIndex.mX, OutIndex.mY, OutIndex.mZ + 1};
        const Engine::FEscapeGridCell* AboveData{mGrid->GetCell(Above)};

        if (AboveData != nullptr && AboveData->mWalkable && mGrid->GetFloorHeight(Above, X, Y) - Z <= mGrid->GetLayerHeight() * 0.5f) {
            OutIndex = Above;
            return true;
        }

        return Valid;
    }

    Uint8 FCrowdEscapeGround::GetBlockedEdges(const Engine::FCrowdCell& Cell) const {
        std::size_t Slot{};
        return IsReady() && ToIndex(Cell.mX, Cell.mY, Cell.mZ, Slot) ? mBlocked[Slot] : Uint8{0};
    }

    Engine::FCrowdCellInfo FCrowdEscapeGround::GetCellInfo(const Engine::FCrowdCell& Cell, Engine::ECrowdHeading Heading) const {
        Engine::FCrowdCellInfo Info{};
        const Engine::FEscapeGridCell* Data{FindWalkable(Cell)};

        if (Data == nullptr) {
            return Info;
        }

        std::size_t Slot{};

        if (ToIndex(Cell.mX, Cell.mY, Cell.mZ, Slot)) {
            Info.mExit = mExit[Slot] != 0u;
        }

        // 플레이어가 놓은 명령이 먼저입니다. 게임 중에 놓고 지우는 것이 다음에 들어서는 사람부터 바로 보입니다.
        switch (Data->mCommand) {
        case Engine::EEscapeCommand::Turn: {
            Engine::ECrowdHeading Next{};

            if (ToCrowdHeading(Data->mDirection, Next)) {
                Info.mCommand = CrowdHeading::ToCommand(Next);
                return Info;
            }

            break;
        }
        case Engine::EEscapeCommand::Jump:
            // 점프: 1칸을 건너뜁니다.
            Info.mCommand = Engine::ECrowdCommand::Jump;
            return Info;
        case Engine::EEscapeCommand::HighJump:
            // 높이 점프: 2칸을 건너뜁니다.
            Info.mCommand = Engine::ECrowdCommand::HighJump;
            return Info;
        default:
            break;
        }

        // 계단은 계단 방향으로만 걷습니다. 옆으로 걷던 사람이 밀려 들어오면 오르는 방향으로 꺾습니다.
        if (Data->mStairs) {
            Engine::ECrowdHeading Rise{};

            if (ToCrowdHeading(Data->mRiseDirection, Rise) && Heading != Rise && Heading != CrowdHeading::Back(Rise)) {
                Info.mCommand = CrowdHeading::ToCommand(Rise);
                return Info;
            }
        }

        // 벽 자동 꺾기: 앞 변이 벽이면 열린 옆 방향의 명령을 줍니다. 낭떠러지는 벽이 아니라 그대로 걸어 나가 떨어집니다.
        const Uint8 Blocked{GetBlockedEdges(Cell)};

        if ((Blocked & CrowdHeading::Edge(Heading)) == 0) {
            // 앞이 열렸어도, 모퉁이 안쪽 차선이면 한 칸 먼저 꺾어서 바깥 차선과 합쳐지지 않게 합니다.
            Engine::ECrowdHeading Early{};

            if (FindEarlyTurn(Cell, Heading, Early)) {
                Info.mCommand = CrowdHeading::ToCommand(Early);
            }

            return Info;
        }

        const bool RightOpen{(Blocked & CrowdHeading::Edge(CrowdHeading::Right(Heading))) == 0};
        const bool LeftOpen{(Blocked & CrowdHeading::Edge(CrowdHeading::Left(Heading))) == 0};

        Engine::ECrowdHeading Next{CrowdHeading::Back(Heading)};

        if (RightOpen && LeftOpen) {
            // 양옆이 다 열렸으면 길이 이어지는 쪽으로 꺾습니다. 2칸 폭 길의 모서리에서 한쪽은 막다른 칸이기 때문입니다.
            // 둘 다 이어지거나 둘 다 막혔을 때만 정해 둔 쪽(오른쪽 우선)을 씁니다.
            const bool RightGoesOn{GoesOn(Cell, CrowdHeading::Right(Heading))};
            const bool LeftGoesOn{GoesOn(Cell, CrowdHeading::Left(Heading))};

            if (RightGoesOn != LeftGoesOn) {
                Next = RightGoesOn ? CrowdHeading::Right(Heading) : CrowdHeading::Left(Heading);
            } else {
                Next = mPreferRight ? CrowdHeading::Right(Heading) : CrowdHeading::Left(Heading);
            }
        } else if (RightOpen) {
            Next = CrowdHeading::Right(Heading);
        } else if (LeftOpen) {
            Next = CrowdHeading::Left(Heading);
        }

        Info.mCommand = CrowdHeading::ToCommand(Next);

        return Info;
    }

    bool FCrowdEscapeGround::GoesOn(const Engine::FCrowdCell& Cell, Engine::ECrowdHeading Direction) const {
        // 옆 칸이 걸을 수 있고, 그 칸에서 같은 방향 변이 벽이 아니면 길이 이어집니다.
        const Int32 X{Cell.mX + static_cast<Int32>(CrowdHeading::DirX(Direction))};
        const Int32 Y{Cell.mY + static_cast<Int32>(CrowdHeading::DirY(Direction))};
        const Engine::FEscapeGridCell* Data{mGrid->GetCell({X, Y, Cell.mZ})};
        std::size_t Slot{};

        return Data != nullptr && Data->mWalkable && ToIndex(X, Y, Cell.mZ, Slot) && (mBlocked[Slot] & CrowdHeading::Edge(Direction)) == 0;
    }

    bool FCrowdEscapeGround::FindEarlyTurn(const Engine::FCrowdCell& Cell, Engine::ECrowdHeading Heading, Engine::ECrowdHeading& OutDirection) const {
        const auto IsWalkableAt{[this](Int32 X, Int32 Y, Int32 Z) {
            const Engine::FEscapeGridCell* Data{mGrid->GetCell({X, Y, Z})};
            return Data != nullptr && Data->mWalkable;
        }};
        const auto BlockedAt{[this](Int32 X, Int32 Y, Int32 Z) {
            std::size_t Slot{};
            return ToIndex(X, Y, Z, Slot) ? mBlocked[Slot] : Uint8{0};
        }};

        const Int32 HeadX{static_cast<Int32>(CrowdHeading::DirX(Heading))};
        const Int32 HeadY{static_cast<Int32>(CrowdHeading::DirY(Heading))};
        const Int32 AheadX{Cell.mX + HeadX};
        const Int32 AheadY{Cell.mY + HeadY};

        // 바로 앞 칸이 같은 층의 걸을 수 있는 칸이고, 그 칸의 앞 변이 벽이어야 합니다(거기서 벽 자동 꺾기가 일어나는 칸).
        if (!IsWalkableAt(AheadX, AheadY, Cell.mZ) || (BlockedAt(AheadX, AheadY, Cell.mZ) & CrowdHeading::Edge(Heading)) == 0) {
            return false;
        }

        const Engine::FCrowdCell AheadCell{MakeCell({AheadX, AheadY, Cell.mZ}, true)};
        const Uint8 AheadBlocked{BlockedAt(AheadX, AheadY, Cell.mZ)};
        const Engine::ECrowdHeading Right{CrowdHeading::Right(Heading)};
        const Engine::ECrowdHeading Left{CrowdHeading::Left(Heading)};
        const bool RightTurn{(AheadBlocked & CrowdHeading::Edge(Right)) == 0 && GoesOn(AheadCell, Right)};
        const bool LeftTurn{(AheadBlocked & CrowdHeading::Edge(Left)) == 0 && GoesOn(AheadCell, Left)};

        // 앞 칸이 한쪽으로만 꺾을 때만 다룹니다. T자 갈림길처럼 양쪽이 다 이어지면 건드리지 않습니다.
        if (RightTurn == LeftTurn) {
            return false;
        }

        const Engine::ECrowdHeading Direction{RightTurn ? Right : Left};
        const Int32 SideX{Cell.mX + static_cast<Int32>(CrowdHeading::DirX(Direction))};
        const Int32 SideY{Cell.mY + static_cast<Int32>(CrowdHeading::DirY(Direction))};

        // 이 칸의 꺾는 쪽 이웃이 걸을 수 있고 그쪽 변이 열려 있어야 합니다.
        if ((GetBlockedEdges(Cell) & CrowdHeading::Edge(Direction)) != 0 || !IsWalkableAt(SideX, SideY, Cell.mZ)) {
            return false;
        }

        // 그 이웃이 들어오는 길의 일부(뒤 칸이 이어진 칸)면 이 칸은 바깥 차선입니다. 안쪽 차선만 미리 꺾습니다.
        const bool SideHasBackWall{(BlockedAt(SideX, SideY, Cell.mZ) & CrowdHeading::Edge(CrowdHeading::Back(Heading))) != 0};
        const bool SideBackWalkable{IsWalkableAt(SideX - HeadX, SideY - HeadY, Cell.mZ)};

        if (!SideHasBackWall && SideBackWalkable) {
            return false;
        }

        OutDirection = Direction;
        return true;
    }

    Core::TArray<Engine::FCrowdCell> FCrowdEscapeGround::GetSpawnCells() const {
        Core::TArray<Engine::FCrowdCell> Result{};

        if (!IsReady()) {
            return Result;
        }

        // 스포너가 선 칸은 반경과 상관없이 넣습니다.
        Engine::FEscapeCellIndex Home{};

        if (mGrid->WorldToCell(mSpawnLocation, Home)) {
            const Engine::FCrowdCell Cell{MakeCell(Home, true)};

            if (Cell.mExists) {
                Result.push_back(Cell);
            }
        }

        if (mSpawnRadius <= 0.0f) {
            return Result;
        }

        // 반경 안에서 스포너와 높이가 비슷한(한 걸음 안) 칸을 더합니다. 다른 층의 칸은 넣지 않습니다.
        const float RadiusSquared{mSpawnRadius * mSpawnRadius};
        const float MaxStep{mGrid->GetMaxStepHeight()};

        for (Int32 Z{}; Z < mDepth; ++Z) {
            for (Int32 Y{}; Y < mHeight; ++Y) {
                for (Int32 X{}; X < mWidth; ++X) {
                    const Engine::FEscapeCellIndex Index{X, Y, Z};

                    if (Index == Home) {
                        continue;
                    }

                    const Engine::FEscapeGridCell* Data{mGrid->GetCell(Index)};

                    if (Data == nullptr || !Data->mWalkable || Data->mStairs) {
                        continue;
                    }

                    const FVector Floor{mGrid->GetCellCenter(Index)};
                    const float DX{Floor.x - mSpawnLocation.x};
                    const float DY{Floor.y - mSpawnLocation.y};

                    if (DX * DX + DY * DY <= RadiusSquared && std::abs(Floor.z - mSpawnLocation.z) <= MaxStep) {
                        Result.push_back(MakeCell(Index, true));
                    }
                }
            }
        }

        return Result;
    }

    float FCrowdEscapeGround::GetLowestHeight() const {
        return IsReady() ? mGrid->GetGridOrigin().z : 0.0f;
    }

    void FCrowdEscapeGround::SetPreferRightTurn(bool PreferRight) {
        mPreferRight = PreferRight;
    }

    Uint32 FCrowdEscapeGround::GetWalkableCount() const {
        return mWalkableCount;
    }

    Uint32 FCrowdEscapeGround::GetExitCount() const {
        return mExitCount;
    }

}
