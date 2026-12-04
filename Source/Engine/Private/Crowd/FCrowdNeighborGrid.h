/**
 * @file FCrowdNeighborGrid.h
 * @brief 이웃 찾기용 격자입니다. 맵 칸(5m)과 따로 몸 너비 정도의 칸으로 사람을 나눠 담습니다.
 * @ingroup Engine
 */

#pragma once

#include "Crowd/FCrowdAgents.h"

#include <cmath>

namespace Engine {

    /**
     * @brief 매 프레임 사람을 작은 칸에 나눠 담고, 주변 9칸의 사람만 돌려줍니다.
     * @details 칸 번호를 해시해서 고정 크기 표에 담습니다(계수 정렬). 맵 크기와 상관없이 메모리가 일정합니다.
     *          낙하 중인 사람은 담지 않습니다.
     */
    class FCrowdNeighborGrid {
    public:
        /**
         * @brief 사람들을 칸에 나눠 담습니다.
         * @param[in] Agents 군중 데이터입니다.
         * @param[in] CellSize 칸 한 변(m)입니다.
         */
        void Build(const Engine::FCrowdAgents& Agents, float CellSize);

        /**
         * @brief 위치 주변 9칸에 담긴 사람 번호를 차례로 함수에 넘깁니다.
         * @param[in] X 월드 X입니다.
         * @param[in] Y 월드 Y입니다.
         * @param[in] Visitor 사람 번호를 받는 함수입니다. false를 돌려주면 멈춥니다.
         */
        template <typename FVisitor>
        void ForEachNear(float X, float Y, FVisitor&& Visitor) const {
            if (mStart.empty()) {
                return;
            }

            const Int32 CellX{static_cast<Int32>(std::floor(X * mInverseCellSize))};
            const Int32 CellY{static_cast<Int32>(std::floor(Y * mInverseCellSize))};
            Uint32 Visited[9]{};
            Uint32 VisitedCount{};

            for (Int32 OffsetY{-1}; OffsetY <= 1; ++OffsetY) {
                for (Int32 OffsetX{-1}; OffsetX <= 1; ++OffsetX) {
                    const Uint32 Bucket{Hash(CellX + OffsetX, CellY + OffsetY)};
                    bool Seen{false};

                    // 서로 다른 칸이 같은 칸 번호로 해시되면 같은 사람을 두 번 보게 되므로 건너뜁니다.
                    for (Uint32 Index{}; Index < VisitedCount; ++Index) {
                        Seen = Seen || Visited[Index] == Bucket;
                    }

                    if (Seen) {
                        continue;
                    }

                    Visited[VisitedCount++] = Bucket;

                    for (Uint32 Slot{mStart[Bucket]}; Slot < mStart[Bucket + 1]; ++Slot) {
                        if (!Visitor(mItems[Slot])) {
                            return;
                        }
                    }
                }
            }
        }

    private:
        /** @brief 칸 번호를 표 번호로 바꿉니다. */
        Uint32 Hash(Int32 X, Int32 Y) const {
            const Uint32 Value{static_cast<Uint32>(X) * 73856093u ^ static_cast<Uint32>(Y) * 19349663u};
            return Value & mMask;
        }

    private:
        float mInverseCellSize{1.0f};        ///< 1 / 칸 크기
        Uint32 mMask{};                      ///< 표 크기 - 1 (표 크기는 2의 거듭제곱)
        Core::TArray<Uint32> mStart{};       ///< 표 번호마다 mItems에서 시작하는 자리 (크기 = 표 크기 + 1)
        Core::TArray<Uint32> mItems{};       ///< 표 번호 순으로 정렬한 사람 번호
        Core::TArray<Uint32> mBucketOf{};    ///< 사람마다 들어간 표 번호 (담지 않았으면 표 크기)
    };

}
