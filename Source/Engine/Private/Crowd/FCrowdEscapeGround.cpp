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

    /** @brief 격자의 칸 찾기를 구운 표로 옮길 때 쓰는 값입니다. */
    namespace {
        // AEscapeGrid.cpp의 LayerTolerance, FootSnapRatio와 같은 값이어야 합니다. 격자가 이 값을 바꾸면 여기도 바꿉니다.
        constexpr float GridLayerTolerance{0.1f};   ///< 발이 바닥면에 딱 붙어 있어도 아래층으로 내려가지 않게 더하는 여유(m)
        constexpr float GridFootSnapRatio{0.25f};   ///< 빈 칸에 있는 발을 바로 아래 칸 바닥에 선 것으로 볼 최대 높이 차(층 높이 비율)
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
        mCells.assign(Count, FCellData{});
        mOriginX = mGrid->GetGridOrigin().x;
        mOriginY = mGrid->GetGridOrigin().y;
        mOriginZ = mGrid->GetGridOrigin().z;
        mCellSize = mGrid->GetCellSize();
        mLayerHeight = mGrid->GetLayerHeight();
        mWalkableCount = 0;
        mExitCount = 0;

        for (Int32 Z{}; Z < mDepth; ++Z) {
            for (Int32 Y{}; Y < mHeight; ++Y) {
                for (Int32 X{}; X < mWidth; ++X) {
                    const Engine::FEscapeCellIndex Index{X, Y, Z};
                    const Engine::FEscapeGridCell* Data{mGrid->GetCell(Index)};

                    std::size_t Slot{};
                    ToIndex(X, Y, Z, Slot);

                    // 바닥 모양을 굽습니다. 걸을 수 없는 칸도 막힌 칸(mSolid)인지는 칸 찾기에 쓰이므로 담습니다.
                    FCellData& Baked{mCells[Slot]};
                    Baked.mHeight = GetLayerBottom(Z);

                    if (Data != nullptr) {
                        Baked.mSolid = Data->mSolid;
                        Baked.mWalkable = Data->mWalkable;

                        if (Data->mWalkable) {
                            const FVector Rise{Engine::EscapeDirection::ToVector(Data->mRiseDirection)};
                            Baked.mHeight = Data->mHeight;
                            Baked.mStairs = Data->mStairs;
                            Baked.mRise = Data->mRise;
                            Baked.mRiseX = Rise.x;
                            Baked.mRiseY = Rise.y;
                            Baked.mFlowX = Data->mFlow.x;
                            Baked.mFlowY = Data->mFlow.y;
                            Baked.mCrowdStairs = Data->mStairs && ToCrowdHeading(Data->mRiseDirection, Baked.mRiseHeading);
                        }
                    }

                    if (Data == nullptr || !Data->mWalkable) {
                        continue;
                    }

                    ++mWalkableCount;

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
        // 격자의 GetCellCenter와 같은 계산입니다. 격자 밖 칸도 번호와 중심은 채웁니다.
        const FCellData* Data{GetCellData(Index)};
        const FCellData* Walkable{Valid && Data != nullptr && Data->mWalkable ? Data : nullptr};

        Engine::FCrowdCell Cell{};
        Cell.mX = Index.mX;
        Cell.mY = Index.mY;
        Cell.mZ = Index.mZ;
        Cell.mCenterX = mOriginX + (static_cast<float>(Index.mX) + 0.5f) * mCellSize;
        Cell.mCenterY = mOriginY + (static_cast<float>(Index.mY) + 0.5f) * mCellSize;
        Cell.mCenterZ = Data != nullptr ? Data->mHeight : GetLayerBottom(Index.mZ);
        Cell.mHalfSize = mCellSize * 0.5f;
        Cell.mExists = Walkable != nullptr;

        if (Walkable != nullptr) {
            // 계단 칸이면 올라가는 방향을 함께 실어 보냅니다. 군중은 이것으로 계단 오르기/내려가기 상태를 고릅니다.
            Cell.mStairs = Walkable->mCrowdStairs;
            Cell.mRiseHeading = Walkable->mRiseHeading;
            // 컨베이어 흐름. 격자가 게임 시작 때 AEscapeConveyor가 덮는 칸마다 mFlow를 적어 둡니다.
            Cell.mFlowX = Walkable->mFlowX;
            Cell.mFlowY = Walkable->mFlowY;
        }

        return Cell;
    }

    const FCrowdEscapeGround::FCellData* FCrowdEscapeGround::GetCellData(const Engine::FEscapeCellIndex& Index) const {
        std::size_t Slot{};
        return ToIndex(Index.mX, Index.mY, Index.mZ, Slot) && Slot < mCells.size() ? &mCells[Slot] : nullptr;
    }

    float FCrowdEscapeGround::GetLayerBottom(Int32 Z) const {
        return mOriginZ + static_cast<float>(Z) * mLayerHeight;
    }

    float FCrowdEscapeGround::GetFloorHeight(const Engine::FEscapeCellIndex& Index, float X, float Y) const {
        const FCellData* Data{GetCellData(Index)};

        if (Data == nullptr || !Data->mWalkable) {
            return GetLayerBottom(Index.mZ);
        }

        if (!Data->mStairs) {
            return Data->mHeight;
        }

        // 올라가는 방향 축으로 칸 중심에서 떨어진 비율(-0.5 ~ 0.5)만큼 오릅니다.
        const float CenterX{mOriginX + (static_cast<float>(Index.mX) + 0.5f) * mCellSize};
        const float CenterY{mOriginY + (static_cast<float>(Index.mY) + 0.5f) * mCellSize};
        const float Ratio{std::clamp(((X - CenterX) * Data->mRiseX + (Y - CenterY) * Data->mRiseY) / mCellSize, -0.5f, 0.5f)};

        return Data->mHeight + Data->mRise * Ratio;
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
        if (!IsReady()) {
            return false;
        }

        // FindCell(...).mExists와 같은 답입니다. 칸 모양을 만들지 않고 걸을 수 있는지만 봅니다.
        Engine::FEscapeCellIndex Index{};
        const bool Valid{LocateCell(X, Y, Z, Index)};
        const FCellData* Data{Valid ? GetCellData(Index) : nullptr};

        return Data != nullptr && Data->mWalkable;
    }

    float FCrowdEscapeGround::GetGroundHeight(float X, float Y, float Z) const {
        if (!IsReady()) {
            return Z;
        }

        Engine::FEscapeCellIndex Index{};
        LocateCell(X, Y, Z, Index);

        const float Height{GetFloorHeight(Index, X, Y)};
        const FCellData* Data{GetCellData(Index)};

        // 계단 칸은 격자가 칸 중심의 경사로 높이를 이어서, 층진 계단 메시에서는 칸 끝 높이가 옆 칸과 어긋납니다(예: 첫 칸 -0.6~2.0m, 둘째 칸 1.6~4.2m).
        // 그 칸의 층 안(층 바닥 ~ 층 바닥 + 층 높이)으로 묶으면 0~2m, 2~4m로 끊김 없이 이어지고, 발이 층 밖으로 나가 떨어지는 일이 없습니다.
        if (Data != nullptr && Data->mWalkable && Data->mStairs) {
            const float LayerBottom{GetLayerBottom(Index.mZ)};
            return std::clamp(Height, LayerBottom, LayerBottom + mLayerHeight);
        }

        return Height;
    }

    bool FCrowdEscapeGround::LocateCell(float X, float Y, float Z, Engine::FEscapeCellIndex& OutIndex) const {
        // 격자의 WorldToCell과 같은 계산을 구운 표로 합니다. 발이 바닥면에 딱 붙어 있어도 아래층으로 내려가지 않도록 여유를 더합니다.
        OutIndex.mX = static_cast<Int32>(std::floor((X - mOriginX) / mCellSize));
        OutIndex.mY = static_cast<Int32>(std::floor((Y - mOriginY) / mCellSize));
        OutIndex.mZ = static_cast<Int32>(std::floor((Z - mOriginZ + GridLayerTolerance) / mLayerHeight));

        const FCellData* Data{GetCellData(OutIndex)};

        // 바닥 없는 칸이면 바로 아래 칸 바닥에 서 있는지 봅니다(계단 꼭대기 근처는 발이 위층 칸에 걸침).
        if (Data == nullptr || (!Data->mSolid && !Data->mWalkable)) {
            const Engine::FEscapeCellIndex Below{OutIndex.mX, OutIndex.mY, OutIndex.mZ - 1};
            const FCellData* BelowData{GetCellData(Below)};

            if (BelowData != nullptr && BelowData->mWalkable && Z - GetFloorHeight(Below, X, Y) <= mLayerHeight * GridFootSnapRatio) {
                OutIndex = Below;
                Data = BelowData;
            }
        }

        const bool Valid{Data != nullptr};

        if (Valid && Data->mWalkable) {
            return true;
        }

        // 발이 막힌 칸이나 빈 칸(층 바닥보다 살짝 아래)에 잡혔으면 바로 위 칸을 봅니다.
        // 위 칸 바닥이 발보다 반 층 이내로 높을 때만 올려 줍니다. 벽 속으로 밀린 사람을 벽 위로 올리지 않게 합니다.
        const Engine::FEscapeCellIndex Above{OutIndex.mX, OutIndex.mY, OutIndex.mZ + 1};
        const FCellData* AboveData{GetCellData(Above)};

        if (AboveData != nullptr && AboveData->mWalkable && GetFloorHeight(Above, X, Y) - Z <= mLayerHeight * 0.5f) {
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

            // 넓은 곳의 벽: 양옆으로 벽이 이어지고, 양옆 칸의 뒤쪽도 열린 바닥이면 통로 모퉁이나 T자 길이 아니라 광장입니다.
            // 이때는 꺾지 않고 벽 앞에 멈춥니다. 뒤에서 오는 사람은 Avoidance의 옆걸음으로 비켜서 부채꼴로 쌓입니다.
            if (RightGoesOn && LeftGoesOn && IsOpenBehind(Cell, CrowdHeading::Right(Heading), Heading) && IsOpenBehind(Cell, CrowdHeading::Left(Heading), Heading)) {
                return Info;
            }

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

    bool FCrowdEscapeGround::IsOpenBehind(const Engine::FCrowdCell& Cell, Engine::ECrowdHeading Side, Engine::ECrowdHeading Heading) const {
        // 옆 칸의 뒤 변이 벽이 아니고, 그 뒤 칸(옆-뒤 대각선 칸)이 걸을 수 있으면 열린 바닥입니다.
        const Int32 SideX{Cell.mX + static_cast<Int32>(CrowdHeading::DirX(Side))};
        const Int32 SideY{Cell.mY + static_cast<Int32>(CrowdHeading::DirY(Side))};
        const Engine::ECrowdHeading Back{CrowdHeading::Back(Heading)};
        std::size_t Slot{};

        if (!ToIndex(SideX, SideY, Cell.mZ, Slot) || (mBlocked[Slot] & CrowdHeading::Edge(Back)) != 0) {
            return false;
        }

        const FCellData* Behind{GetCellData({SideX + static_cast<Int32>(CrowdHeading::DirX(Back)), SideY + static_cast<Int32>(CrowdHeading::DirY(Back)), Cell.mZ})};
        return Behind != nullptr && Behind->mWalkable;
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
        return GetSpawnCellsAt(mSpawnLocation, mSpawnRadius);
    }

    Core::TArray<Engine::FCrowdCell> FCrowdEscapeGround::GetSpawnCellsAt(const FVector& Location, float Radius) const {
        Core::TArray<Engine::FCrowdCell> Result{};
        const float SpawnRadius{std::max(Radius, 0.0f)};

        if (!IsReady()) {
            return Result;
        }

        // 스포너가 선 칸은 반경과 상관없이 넣습니다.
        // 스포너가 바닥보다 떠 있으면(에디터에서 놓을 때 흔함) 같은 X·Y 칸 줄을 아래로 내려가며 처음 만나는 걸을 수 있는 칸에 세웁니다.
        // 막힌(Solid) 칸을 만나면 그 아래는 다른 층이므로 멈춥니다. 반경 안 칸의 높이 비교도 이렇게 찾은 바닥 높이로 합니다.
        Engine::FEscapeCellIndex Home{};
        float SpawnZ{Location.z};
        mGrid->WorldToCell(Location, Home);
        Home.mZ = std::clamp(Home.mZ, 0, std::max(mDepth - 1, 0));

        for (; Home.mZ >= 0; --Home.mZ) {
            const Engine::FEscapeGridCell* Data{mGrid->GetCell(Home)};

            if (Data == nullptr || Data->mSolid) {
                break;
            }

            if (Data->mWalkable) {
                const Engine::FCrowdCell Cell{MakeCell(Home, true)};
                Result.push_back(Cell);
                SpawnZ = Cell.mCenterZ;
                break;
            }
        }

        if (SpawnRadius <= 0.0f) {
            return Result;
        }

        // 반경 안에서 스포너와 높이가 비슷한(한 걸음 안) 칸을 더합니다. 다른 층의 칸은 넣지 않습니다.
        const float RadiusSquared{SpawnRadius * SpawnRadius};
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
                    const float DX{Floor.x - Location.x};
                    const float DY{Floor.y - Location.y};

                    if (DX * DX + DY * DY <= RadiusSquared && std::abs(Floor.z - SpawnZ) <= MaxStep) {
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
