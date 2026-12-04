/**
 * @file FCrowdNeighborGrid.cpp
 * @brief 이웃 찾기용 격자를 매 프레임 다시 만듭니다.
 * @ingroup Engine
 */

#include "Crowd/FCrowdNeighborGrid.h"

#include <algorithm>
#include <bit>

namespace Engine {

    void FCrowdNeighborGrid::Build(const Engine::FCrowdAgents& Agents, float CellSize) {
        const Uint32 Count{Agents.Num()};
        mInverseCellSize = 1.0f / std::max(CellSize, 0.05f);

        // 표 크기는 사람 수의 두 배 이상인 2의 거듭제곱입니다. 해시 충돌을 줄입니다.
        const Uint32 TableSize{std::bit_ceil(std::max<Uint32>(1024u, Count * 2u))};
        mMask = TableSize - 1;
        mStart.assign(TableSize + 1, 0u);
        mBucketOf.resize(Count);

        // 1) 표 번호마다 몇 명인지 셉니다.
        for (Uint32 Index{}; Index < Count; ++Index) {
            if (Agents.mState[Index] == Engine::ECrowdAgentState::Fall || Agents.mState[Index] == Engine::ECrowdAgentState::Jump) {
                mBucketOf[Index] = TableSize;
                continue;
            }

            const Int32 CellX{static_cast<Int32>(std::floor(Agents.mPosX[Index] * mInverseCellSize))};
            const Int32 CellY{static_cast<Int32>(std::floor(Agents.mPosY[Index] * mInverseCellSize))};
            const Uint32 Bucket{Hash(CellX, CellY)};
            mBucketOf[Index] = Bucket;
            ++mStart[Bucket + 1];
        }

        // 2) 누적 합으로 표 번호마다 시작 자리를 정합니다.
        for (Uint32 Bucket{}; Bucket < TableSize; ++Bucket) {
            mStart[Bucket + 1] += mStart[Bucket];
        }

        // 3) 사람 번호를 자리에 채웁니다.
        mItems.resize(mStart[TableSize]);
        Core::TArray<Uint32> Cursor(mStart.begin(), mStart.end() - 1);

        for (Uint32 Index{}; Index < Count; ++Index) {
            const Uint32 Bucket{mBucketOf[Index]};

            if (Bucket < TableSize) {
                mItems[Cursor[Bucket]++] = Index;
            }
        }
    }

}
